# bite_im — 即时通讯系统

基于 **C++** 构建的高性能分布式即时通讯后端，采用微服务架构，支持实时消息收发、好友管理、文件/图片/语音传输及语音识别，通过 Docker Compose 一键部署。

---

## 目录

- [架构概览](#架构概览)
- [微服务说明](#微服务说明)
- [中间件详解](#中间件详解)
- [技术栈](#技术栈)
- [数据库表结构](#数据库表结构)
- [API 接口列表](#api-接口列表)
- [消息投递完整链路](#消息投递完整链路)
- [项目目录结构](#项目目录结构)
- [快速开始](#快速开始)
- [配置说明](#配置说明)
- [源码编译](#源码编译)

---

## 架构概览

```
┌─────────────────────────────────────────────────┐
│                    客户端                         │
│           移动端 / 桌面端 / Web 浏览器             │
└──────────────┬──────────────────────────────────┘
               │  HTTP REST  /  WebSocket
┌──────────────▼──────────────────────────────────┐
│         gateway_server  :9000 / :9001            │
│  ● HTTP 路由（cpp-httplib）                       │
│  ● WebSocket 长连接（websocketpp）                │
│  ● 身份鉴权：Redis Session 查询                   │
│  ● 服务发现：Etcd Watch + brpc 连接池             │
└──────┬───────────────────────────────────────────┘
       │  gRPC / brpc + Protobuf
┌──────▼──────────────────────────────────────────────────────────────┐
│                           业务服务层                                   │
│                                                                       │
│  user_server :10003   friend_server :10006   message_server :10005   │
│  transmite_server :10004   file_server :10002   speech_server :10001  │
└──────┬────────────────────────────────────────────────────────────────┘
       │
┌──────▼───────────────────────────────────────────────────────────────┐
│                           中间件层                                      │
│                                                                        │
│  MySQL 8.0 :3306    Redis 6.0 :6379    Elasticsearch 7.17 :9200       │
│  RabbitMQ 3.9 :5672                   Etcd v3 :2379                   │
└────────────────────────────────────────────────────────────────────────┘
```

所有服务间通信使用 **brpc**（百度 RPC）+ Protobuf 序列化。Gateway 通过 Etcd 动态发现后端节点，采用**轮询负载均衡**分发请求。

---

## 微服务说明

### gateway_server — API 网关
**端口：** HTTP `:9000`，WebSocket `:9001`

所有客户端的统一入口，负责：

- **HTTP REST** 路由，覆盖全部业务 API（22 个接口，均为 `POST`）
- **WebSocket** 长连接管理，实现实时消息推送
- **身份鉴权**：从每个请求中提取 `session_id`，查询 Redis 解析出 `uid`
- **在线状态判断**：推送前查询 Redis `Status`，判断目标用户是否在线
- **服务发现**：监听 Etcd 节点变更，通过 brpc channel 池路由到下游服务

**依赖：** Redis（Session + Status）、Etcd（服务发现）、brpc 连接所有下游服务

---

### user_server — 用户服务
**端口：** `:10003`  **协议：** gRPC / brpc

负责用户全生命周期管理。

| RPC 方法 | 说明 |
|---|---|
| `UserRegister` | 用户名注册：格式校验、唯一性检查，写入 MySQL + ES |
| `UserLogin` | 密码登录：通过 Redis Status 防重复登录，签发 session_id |
| `GetPhoneVerifyCode` | 生成 6 位验证码，通过阿里云 DMS 下发短信，存入 Redis（TTL 5分钟） |
| `PhoneRegister` | 短信验证码注册：Redis 验证码核对 → 写入 MySQL + ES |
| `PhoneLogin` | 短信验证码登录：核对验证码 → 签发 session → Redis 标记上线 |
| `GetUserInfo` | 从 MySQL 查用户基础信息，gRPC 调 file_server 拉取头像二进制数据 |
| `GetMultiUserInfo` | SQL `IN` 批量查询用户 + 批量拉取头像 |
| `SetUserAvatar` | 上传头像至 file_server，将 `file_id` 存入 MySQL，同步更新 ES |
| `SetUserNickname` | 校验格式 → 更新 MySQL → 同步 ES |
| `SetUserDescription` | 更新 MySQL → 同步 ES |
| `SetUserPhoneNumber` | 短信验证码核对 → 更新 MySQL → 同步 ES |

**依赖：** MySQL（UserTable）、Redis（Session/Status/Codes）、Elasticsearch（user 索引）、file_server（gRPC）、阿里云 DMS

---

### friend_server — 好友与会话服务
**端口：** `:10006`  **协议：** gRPC / brpc

管理好友关系、好友申请及聊天会话。

**核心逻辑：**
- 好友申请/通过/拒绝：写 `friend_apply` 表；通过时同时插入双向记录 `{A,B}` 和 `{B,A}` 至 `relation` 表
- 好友列表：按 `user_id` 查询 `relation` 表
- 搜索好友：ES `should_match` 匹配 nickname/phone/user_id，并用 `must_not_terms` 排除已是好友的用户
- 会话创建/列表/成员查询：操作 `chat_session` 和 `chat_session_member` 表

**依赖：** MySQL（relation、friend_apply、chat_session、chat_session_member）、Elasticsearch（user 索引——只读）

---

### message_server — 消息存储服务
**端口：** `:10005`  **协议：** gRPC / brpc

负责消息的持久化存储与历史查询。

**核心逻辑：**
- 消费 RabbitMQ 消息；对每条消息：写入 MySQL `message` 表 + 写入 ES `message` 索引（双写）
- `GetHistoryMsg`：按 `session_id + 时间区间` 从 MySQL 范围查询，关联用户信息和文件数据
- `GetRecentMsg`：`ORDER BY create_time DESC LIMIT N` 查最近 N 条
- `SearchHistory`：ES `must_term(session_id) + must_match(content)` 全文检索

消息类型处理：文字消息（直接写 MySQL+ES）；图片/文件/语音（先调 file_server 存文件取 `file_id` → 写 MySQL+ES）

**依赖：** MySQL（message）、Elasticsearch（message 索引）、RabbitMQ（消费者）、file_server（gRPC）、user_server（gRPC）

---

### transmite_server — 消息转发服务
**端口：** `:10004`  **协议：** gRPC / brpc

客户端发送消息时的第一个落点服务。

**处理流程：**
1. 接收 Gateway 转发的 `NewMessageReq`
2. gRPC 调用 user_server 获取发送者 `UserInfo`
3. 生成 `message_id`（UUID）和时间戳
4. 查询 MySQL `chat_session_member` 获取全部收件人 `uid` 列表
5. 将序列化后的 `MessageInfo` 发布至 RabbitMQ Exchange
6. 立即返回成功响应给客户端（后续存储与推送异步进行）

**依赖：** MySQL（chat_session_member）、RabbitMQ（生产者）、user_server（gRPC）、Etcd

---

### file_server — 文件存储服务
**端口：** `:10002`  **协议：** gRPC / brpc

存储和读取二进制文件（头像、图片、附件、语音）。

**RPC 方法：** `PutSingleFile`、`PutMultiFile`、`GetSingleFile`、`GetMultiFile`

文件以 UUID 作为 `file_id`，存储在容器本地文件系统中，无外部对象存储依赖。

**依赖：** 仅 Etcd（无数据库依赖）

---

### speech_server — 语音识别服务
**端口：** `:10001`  **协议：** gRPC / brpc

封装百度 AI 语音识别 API。

**RPC 方法：** `SpeechRecognition`——接收原始 PCM 音频数据，调用百度 ASR SDK，返回转录文字。

**依赖：** 百度 AI 云 API（外部）、仅 Etcd

---

## 中间件详解

### MySQL 8.0
- ORM：**ODB**（C++ 对象关系映射），支持连接池
- 所有操作包裹在 `odb::transaction` 事务中

| 数据表 | 归属服务 | 核心操作 |
|---|---|---|
| `user` | user_server | CRUD；唯一索引：`user_id`、`nickname`、`phone` |
| `relation` | friend_server | 双向好友记录；按 `user_id` 查询 |
| `friend_apply` | friend_server | 待处理申请；exists/insert/delete/list |
| `chat_session` | friend_server | 会话元数据；单聊/群聊类型 |
| `chat_session_member` | transmite_server | 会话成员；批量插入；按 `session_id` 列表查询 |
| `message` | message_server | 消息持久化；时间区间查询 + 最近 N 条查询 |

---

### Redis 6.0
- 客户端：**redis-plus-plus**；全部 key 使用 String 类型

| 封装类 | Key 模式 | Value | 用途 |
|---|---|---|---|
| `Session` | `{ssid}` | `{uid}` | 无状态鉴权——Gateway 通过 ssid 解析 uid |
| `Status` | `{uid}` | `""` | 在线状态；登录时 set，断开时 del |
| `Codes` | `{code_id}` | `{6位验证码}` | 短信验证码，TTL = 5 分钟 |

---

### Elasticsearch 7.17
- 客户端：**elasticlient**；中文分词器：**ik_max_word**
- 自封装辅助类：`ESIndex`、`ESInsert`、`ESSearch`、`ESRemove`

| 索引 | 字段 | 搜索策略 |
|---|---|---|
| `user` | user_id、nickname、phone、description、avatar_id | `should_match` 多字段 OR + `must_not_terms` 排除已有好友 |
| `message` | content、chat_session_id、user_id、create_time | `must_term` 锁定会话 + `must_match` 内容全文检索 |

**写入策略：** 每次数据变更时先写 MySQL 再写 ES（双写），无事务保证，采用最终一致性。

---

### RabbitMQ 3.9
- 客户端：**amqp-cpp** + libev 事件循环（独立线程驱动）
- 模式：**Direct Exchange** + 显式队列绑定

| 角色 | 服务 | 操作 |
|---|---|---|
| 生产者 | transmite_server | `publish(exchange, MessageInfo.Serialize(), routing_key)` |
| 消费者 | message_server | `consume(queue, cb)` → 处理 → `ack(deliveryTag)` |

仅在 MySQL 和 ES 均写入成功后才执行 `ack`，防止消息丢失。

---

### Etcd v3
- 客户端：**etcd-cpp-apiv3**

| 封装类 | 用途 |
|---|---|
| `Registry` | 服务启动时注册 `key → host:port`，携带 3 秒租约自动续期 |
| `Discovery` | 启动时 `ls()` 拉取全量节点，随后 `Watch` PUT/DELETE 事件实时更新 |
| `ServiceChannel` | 内存中的 channel 池，`choose()` 执行轮询负载均衡 |

---

## 技术栈

| 类别 | 技术 |
|---|---|
| 开发语言 | C++17 |
| RPC 框架 | brpc（百度 RPC） |
| 序列化 | Protobuf 3 |
| HTTP 服务器 | cpp-httplib |
| WebSocket | websocketpp |
| ORM | ODB（MySQL 后端） |
| Redis 客户端 | redis-plus-plus |
| ES 客户端 | elasticlient + cpr |
| MQ 客户端 | amqp-cpp + libev |
| 服务发现 | etcd-cpp-apiv3 |
| 日志 | spdlog + fmt |
| 配置 | gflags |
| 构建工具 | CMake 3.1+ |
| 容器化 | Docker + Docker Compose |
| 短信服务 | 阿里云 DMS SDK |
| 语音识别 | 百度 AI aip-cpp-sdk |

---

## 数据库表结构

### user 表
```sql
CREATE TABLE `user` (
  `id`          BIGINT UNSIGNED NOT NULL PRIMARY KEY AUTO_INCREMENT,
  `user_id`     VARCHAR(64) NOT NULL,       -- UUID 用户唯一标识
  `nickname`    VARCHAR(64) NULL,            -- 昵称，唯一
  `description` TEXT NULL,                  -- 个性签名
  `password`    VARCHAR(64) NULL,            -- 登录密码
  `phone`       VARCHAR(64) NULL,            -- 绑定手机号，唯一
  `avatar_id`   VARCHAR(64) NULL             -- 头像文件 ID（存于 file_server）
) ENGINE=InnoDB;
-- 唯一索引：user_id, nickname, phone
```

### message 表
```sql
CREATE TABLE `message` (
  `id`           BIGINT UNSIGNED NOT NULL PRIMARY KEY AUTO_INCREMENT,
  `message_id`   VARCHAR(64) NOT NULL,       -- UUID 消息唯一标识
  `session_id`   VARCHAR(64) NOT NULL,       -- 所属会话 ID
  `user_id`      VARCHAR(64) NOT NULL,       -- 发送者 user_id
  `message_type` TINYINT UNSIGNED NOT NULL,  -- 0=文字 1=图片 2=文件 3=语音
  `create_time`  TIMESTAMP NULL,             -- 消息时间
  `content`      TEXT NULL,                  -- 文字内容
  `file_id`      VARCHAR(64) NULL,           -- 文件 ID（非文字消息）
  `file_name`    VARCHAR(128) NULL,          -- 文件名
  `file_size`    INT UNSIGNED NULL           -- 文件大小（字节）
) ENGINE=InnoDB;
```

---

## API 接口列表

所有 Gateway 接口均为 `POST`，请求体和响应体使用 **Protobuf** 二进制序列化，通过 HTTP 或 WebSocket 帧传输。

### 用户接口

| 接口路径 | 请求参数 | 响应 |
|---|---|---|
| `/service/user/get_phone_verify_code` | `phone_number` | `verify_code_id` |
| `/service/user/username_register` | `nickname`、`password` | `success` |
| `/service/user/username_login` | `nickname`、`password` | `login_session_id` |
| `/service/user/phone_register` | `phone_number`、`verify_code_id`、`verify_code` | `success` |
| `/service/user/phone_login` | `phone_number`、`verify_code_id`、`verify_code` | `login_session_id` |
| `/service/user/get_user_info` | `session_id` | `UserInfo` |
| `/service/user/set_avatar` | `session_id`、`avatar`（二进制） | `success` |
| `/service/user/set_nickname` | `session_id`、`nickname` | `success` |
| `/service/user/set_description` | `session_id`、`description` | `success` |
| `/service/user/set_phone` | `session_id`、`phone_number`、`verify_code_id`、`verify_code` | `success` |

### 好友与会话接口

| 接口路径 | 说明 |
|---|---|
| `/service/friend/get_friend_list` | 获取当前用户好友列表 |
| `/service/friend/add_friend_apply` | 发送好友申请 |
| `/service/friend/add_friend_process` | 处理好友申请（同意/拒绝） |
| `/service/friend/remove_friend` | 删除好友（同时删除对应单聊会话） |
| `/service/friend/search_friend` | 通过 ES 全文搜索用户 |
| `/service/friend/get_pending_friend_events` | 获取待处理好友申请列表 |
| `/service/friend/get_chat_session_list` | 获取当前用户所有会话列表 |
| `/service/friend/create_chat_session` | 创建群聊会话 |
| `/service/friend/get_chat_session_member` | 获取会话成员列表 |

### 消息接口

| 接口路径 | 说明 |
|---|---|
| `/service/message_storage/get_history` | 按时间区间拉取历史消息 |
| `/service/message_storage/get_recent` | 获取最近 N 条消息 |
| `/service/message_storage/search_history` | 在指定会话内全文检索消息 |
| `/service/message_transmit/new_message` | 发送新消息 |

### 文件与语音接口

| 接口路径 | 说明 |
|---|---|
| `/service/file/get_single_file` | 按 `file_id` 下载单个文件 |
| `/service/file/get_multi_file` | 批量下载文件 |
| `/service/file/put_single_file` | 上传单个文件 |
| `/service/file/put_multi_file` | 批量上传文件 |
| `/service/speech/recognition` | PCM 音频转文字 |

---

## 消息投递完整链路

```
客户端 A
  │
  │  POST /service/message_transmit/new_message
  ▼
gateway_server
  │  Redis GET(ssid) → uid           [身份鉴权]
  │  brpc → transmite_server
  ▼
transmite_server
  │  gRPC → user_server: GetUserInfo(发送者 uid)
  │  MySQL: members(session_id) → [uid_B, uid_C, ...]  [查收件人]
  │  组装 MessageInfo {message_id=uuid, timestamp, sender_info, content}
  │  RabbitMQ publish(exchange, MessageInfo.Serialize())
  │  立即返回成功给客户端 A   ← 从此处开始异步处理
  ▼
RabbitMQ（Direct Exchange）
  ▼
message_server（消费者）
  │  MySQL: INSERT message           [持久化]
  │  ES:    INSERT message 索引      [双写]
  │  ack(deliveryTag)                [确认消费]
  ▼
gateway_server（推送循环）
  │  Redis EXISTS(uid_B) → 是否在线？
  │    在线 → Connection::connection(uid_B) → ws_conn_ptr
  │           WebSocket send(MessageInfo)       [实时推送]
  │    离线 → 跳过；客户端 B 下次登录时调用
  │           GetRecentMsg 从 MySQL 补拉消息
  ▼
客户端 B（实时收到消息）
```

---

## 项目目录结构

```
server/
├── common/                    # 公共头文件库
│   ├── mysql.hpp              # ODBFactory — 连接池工厂
│   ├── mysql_user.hpp         # UserTable CRUD 封装
│   ├── mysql_message.hpp      # MessageTable — 区间/最近查询
│   ├── mysql_relation.hpp     # RelationTable — 双向好友记录
│   ├── mysql_chat_session.hpp # ChatSessionTable — 单聊/群聊会话
│   ├── mysql_chat_session_member.hpp  # 会话成员表
│   ├── mysql_apply.hpp        # FriendApplyTable — 好友申请
│   ├── data_redis.hpp         # Session / Status / Codes 封装
│   ├── data_es.hpp            # ESUser / ESMessage 封装
│   ├── icsearch.hpp           # ESIndex / ESInsert / ESSearch / ESRemove
│   ├── rabbitmq.hpp           # MQClient — publish/consume
│   ├── etcd.hpp               # Registry / Discovery
│   ├── channel.hpp            # ServiceChannel / ServiceManager（轮询）
│   ├── dms.hpp                # 阿里云短信客户端
│   ├── asr.hpp                # 百度 ASR 封装
│   ├── logger.hpp             # spdlog 封装
│   └── utils.hpp              # UUID 生成、随机验证码
│
├── gateway/                   # API 网关服务
├── user/                      # 用户服务
├── friend/                    # 好友与会话服务
├── message/                   # 消息存储服务
├── transmite/                 # 消息转发服务
├── file/                      # 文件存储服务
├── speech/                    # 语音识别服务
│
├── proto/                     # Protobuf 接口定义
│   ├── base.proto             # UserInfo、MessageInfo、MessageType
│   ├── user.proto             # UserService RPC 定义
│   ├── friend.proto           # FriendService RPC 定义
│   ├── message.proto          # MsgStorageService RPC 定义
│   ├── transmite.proto        # MsgTransmitService RPC 定义
│   ├── file.proto             # FileService RPC 定义
│   ├── speech.proto           # SpeechService RPC 定义
│   └── notify.proto           # 推送通知类型
│
├── odb/                       # ODB 模型定义（.hxx）
│   ├── user.hxx
│   ├── message.hxx
│   ├── relation.hxx
│   ├── chat_session.hxx
│   ├── chat_session_member.hxx
│   └── friend_apply.hxx
│
├── sql/                       # ODB 自动生成的 DDL 建表语句
├── conf/                      # 各服务 gflags 配置文件
├── third/                     # 第三方头文件（百度 AI SDK）
├── example/                   # 各组件使用示例
├── docker-compose.yml         # 完整部署描述文件
├── entrypoint.sh              # 容器启动健康检查脚本（端口探测）
└── depends.sh                 # Docker 镜像运行时依赖收集脚本
```

---

## 快速开始

### 前置条件

- Docker >= 20.x
- Docker Compose >= 2.x
- （本地编译）Ubuntu 22.04、CMake 3.1+、支持 C++17 的 GCC/G++

### 使用 Docker Compose 部署

**第一步：配置服务器 IP**

将 `conf/` 目录下所有配置文件中的 `10.0.0.235` 替换为实际服务器 IP：

```bash
sed -i 's/10.0.0.235/<你的IP>/g' conf/*.conf
sed -i 's/10.0.0.235/<你的IP>/g' docker-compose.yml
```

**第二步：配置阿里云 DMS 短信密钥**（手机号注册/登录功能必须）

编辑 `conf/user_server.conf`：
```
-dms_key_id=<你的 AccessKeyId>
-dms_key_secret=<你的 AccessKeySecret>
```

**第三步：编译各服务并收集依赖**

```bash
# 编译每个服务
for svc in gateway file friend message speech transmite user; do
  cd $svc && mkdir -p build && cd build && cmake .. && make -j4
  cd ../..
done

# 收集运行时共享库依赖
bash depends.sh
```

**第四步：启动所有服务**

```bash
docker-compose up -d
```

**第五步：验证**

```bash
docker-compose ps    # 所有服务应显示 "Up"
```

### 服务端口速查

| 服务 | 端口 | 协议 |
|---|---|---|
| gateway_server | 9000 | HTTP |
| gateway_server | 9001 | WebSocket |
| user_server | 10003 | gRPC/brpc |
| friend_server | 10006 | gRPC/brpc |
| message_server | 10005 | gRPC/brpc |
| transmite_server | 10004 | gRPC/brpc |
| file_server | 10002 | gRPC/brpc |
| speech_server | 10001 | gRPC/brpc |
| MySQL | 3306 | TCP |
| Redis | 6379 | TCP |
| Elasticsearch | 9200 | HTTP |
| RabbitMQ | 5672 | AMQP |
| Etcd | 2379 | HTTP |

---

## 配置说明

所有服务通过 **gflags** 标志文件进行配置，启动时传入 `-flagfile=<路径>` 参数。

### 通用配置项（所有服务）

| 配置项 | 说明 | 示例值 |
|---|---|---|
| `-run_mode` | 生产模式开关 | `true` |
| `-log_file` | 日志输出路径 | `/im/logs/user.log` |
| `-log_level` | 日志级别（0=DEBUG） | `0` |
| `-registry_host` | Etcd 地址 | `http://10.0.0.235:2379` |
| `-instance_name` | Etcd 注册 Key | `/user_service/instance` |
| `-access_host` | 注册到 Etcd 的访问地址 | `10.0.0.235:10003` |
| `-listen_port` | brpc 监听端口 | `10003` |
| `-rpc_timeout` | RPC 超时（ms，-1 表示不限） | `-1` |
| `-rpc_threads` | brpc IO 线程数 | `1` |

### MySQL 配置项

| 配置项 | 说明 |
|---|---|
| `-mysql_host` | MySQL 主机地址 |
| `-mysql_user` | 数据库用户名 |
| `-mysql_pswd` | 数据库密码 |
| `-mysql_db` | 数据库名（`bite_im`） |
| `-mysql_cset` | 字符集（`utf8`） |
| `-mysql_pool_count` | 连接池大小 |

### Redis 配置项

| 配置项 | 说明 |
|---|---|
| `-redis_host` | Redis 主机地址 |
| `-redis_port` | Redis 端口（默认 6379） |
| `-redis_db` | 数据库编号（默认 0） |
| `-redis_keep_alive` | 是否开启 TCP keepalive |

### RabbitMQ 配置项（message_server、transmite_server）

| 配置项 | 说明 |
|---|---|
| `-mq_user` | RabbitMQ 用户名 |
| `-mq_pswd` | RabbitMQ 密码 |
| `-mq_host` | RabbitMQ 地址（`host:port`） |
| `-mq_msg_exchange` | Exchange 名称 |
| `-mq_msg_queue` | Queue 名称 |
| `-mq_msg_binding_key` | 路由/绑定 Key |

---

## 源码编译

每个服务均采用相同的 CMake 构建模式：

```bash
cd <服务目录>
mkdir build && cd build
cmake ..
make -j$(nproc)
```

CMake 在构建前会自动检测并生成 Protobuf 绑定代码（`.pb.cc`/`.pb.h`）及 ODB ORM 映射代码（`-odb.cxx`/`-odb.hxx`），若文件已存在则跳过。

### 系统依赖安装（Ubuntu 22.04）

```bash
# 基础库
apt-get install -y libssl-dev libcurl4-openssl-dev

# 以下库需通过 vcpkg、apt 或源码编译安装：
# brpc、protobuf、gflags、spdlog、ODB、redis-plus-plus、
# elasticlient、amqp-cpp、etcd-cpp-apiv3、websocketpp、cpp-httplib
```

运行时所需共享库的完整列表，请参考 `depends.sh` 脚本。

---

## 许可证

本项目仅供学习和参考使用。
