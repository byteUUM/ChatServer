# bite_im — Instant Messaging System

A high-performance, distributed instant messaging backend built in **C++**, following a microservices architecture. The system supports real-time messaging, friend management, file/image/voice transfers, and speech recognition, deployed via Docker Compose.

---

## Table of Contents

- [Architecture Overview](#architecture-overview)
- [Microservices](#microservices)
- [Middleware](#middleware)
- [Technology Stack](#technology-stack)
- [Database Schema](#database-schema)
- [API Reference](#api-reference)
- [Message Delivery Flow](#message-delivery-flow)
- [Project Structure](#project-structure)
- [Getting Started](#getting-started)
- [Configuration](#configuration)
- [Building from Source](#building-from-source)

---

## Architecture Overview

```
┌─────────────────────────────────────────────────┐
│                   Clients                        │
│         (Mobile / Desktop / Web)                 │
└──────────────┬──────────────────────────────────┘
               │  HTTP REST  /  WebSocket
┌──────────────▼──────────────────────────────────┐
│              gateway_server  :9000/:9001          │
│  - HTTP routing (httplib)                        │
│  - WebSocket (websocketpp)                       │
│  - Auth: Redis Session lookup                    │
│  - Service discovery: Etcd Watch + brpc pool     │
└──────┬───────────────────────────────────────────┘
       │  gRPC / brpc + Protobuf
┌──────▼──────────────────────────────────────────────────────────────┐
│                        Business Services                             │
│                                                                      │
│  user_server :10003   friend_server :10006   message_server :10005  │
│  transmite_server :10004   file_server :10002   speech_server :10001 │
└──────┬───────────────────────────────────────────────────────────────┘
       │
┌──────▼───────────────────────────────────────────────────────────┐
│                        Middleware Layer                            │
│                                                                    │
│  MySQL 8.0 :3306    Redis 6.0 :6379    Elasticsearch 7.17 :9200   │
│  RabbitMQ 3.9 :5672              Etcd v3 :2379                    │
└────────────────────────────────────────────────────────────────────┘
```

All inter-service communication uses **brpc** (Baidu RPC) with Protobuf serialization. The gateway uses **round-robin load balancing** over dynamically discovered backend nodes via Etcd.

---

## Microservices

### gateway_server — API Gateway
**Ports:** HTTP `:9000`, WebSocket `:9001`

The single entry point for all clients. It handles:

- **HTTP REST** routing for all business APIs (22 endpoints, all `POST`)
- **WebSocket** connections for real-time message push
- **Authentication**: extracts `session_id` from each request, queries Redis to resolve `uid`
- **Online status**: queries Redis `Status` before pushing to check if target is connected
- **Service discovery**: watches Etcd for backend node changes; routes via brpc channel pool

**Dependencies:** Redis (Session + Status), Etcd (Discovery), brpc channels to all downstream services

---

### user_server — User Service
**Port:** `:10003`  **Protocol:** gRPC / brpc

Manages all user lifecycle operations.

| RPC Method | Description |
|---|---|
| `UserRegister` | Register with nickname + password; validates format, checks uniqueness, writes MySQL + ES |
| `UserLogin` | Authenticate; checks duplicate login via Redis Status; issues session ID |
| `GetPhoneVerifyCode` | Generate 6-digit code; send via Alibaba Cloud DMS; store in Redis with 5-min TTL |
| `PhoneRegister` | Verify SMS code from Redis; write new user to MySQL + ES |
| `PhoneLogin` | Verify SMS code; issue session; mark online in Redis |
| `GetUserInfo` | Fetch user from MySQL; fetch avatar binary from file_server via gRPC |
| `GetMultiUserInfo` | Batch fetch users (SQL `IN` query) + batch fetch avatars |
| `SetUserAvatar` | Upload avatar to file_server; store `file_id` in MySQL; update ES |
| `SetUserNickname` | Validate + update MySQL; sync to ES |
| `SetUserDescription` | Update MySQL; sync to ES |
| `SetUserPhoneNumber` | Verify SMS code; update MySQL; sync to ES |

**Dependencies:** MySQL (UserTable), Redis (Session/Status/Codes), Elasticsearch (user index), file_server (gRPC), Alibaba DMS

---

### friend_server — Friend & Chat Session Service
**Port:** `:10006`  **Protocol:** gRPC / brpc

Manages friend relationships, friend applications, and chat sessions.

**Key operations:**
- Friend apply / approve / reject — writes `friend_apply` table; on approval, inserts **bidirectional** rows `{A,B}` and `{B,A}` into `relation`
- Friend list — queries `relation` by `user_id`
- Friend search — ES `should_match` across nickname/phone/user_id, with `must_not_terms` to exclude existing friends
- Chat session create / list / member query — operates on `chat_session` and `chat_session_member` tables

**Dependencies:** MySQL (relation, friend_apply, chat_session, chat_session_member), Elasticsearch (user index — read only)

---

### message_server — Message Storage Service
**Port:** `:10005`  **Protocol:** gRPC / brpc

Persists messages and provides history retrieval.

**Key operations:**
- Consumes from RabbitMQ; for each message: persists to MySQL `message` table and writes to ES `message` index (dual-write)
- `GetHistoryMsg` — range query by `session_id + time window` from MySQL; joins user info + file data
- `GetRecentMsg` — `ORDER BY create_time DESC LIMIT N` from MySQL
- `SearchHistory` — ES `must_term(session_id) + must_match(content)` full-text search

Message types: `STRING` (text to MySQL+ES), `IMAGE/FILE/SPEECH` (binary to file_server → get `file_id` → MySQL+ES)

**Dependencies:** MySQL (message), Elasticsearch (message index), RabbitMQ (consumer), file_server (gRPC), user_server (gRPC)

---

### transmite_server — Message Relay Service
**Port:** `:10004`  **Protocol:** gRPC / brpc

The first stop when a client sends a new message.

**Flow:**
1. Receive `NewMessageReq` from gateway
2. Call user_server via gRPC to get sender's `UserInfo`
3. Generate `message_id` (UUID) + timestamp
4. Query MySQL `chat_session_member` to get all recipient `uid`s
5. Publish serialized `MessageInfo` to RabbitMQ Exchange
6. Return success response to client immediately (async delivery)

**Dependencies:** MySQL (chat_session_member), RabbitMQ (publisher), user_server (gRPC), Etcd

---

### file_server — File Storage Service
**Port:** `:10002`  **Protocol:** gRPC / brpc

Stores and retrieves binary files (avatars, images, attachments, voice).

**RPC methods:** `PutSingleFile`, `PutMultiFile`, `GetSingleFile`, `GetMultiFile`

Files are stored on the local filesystem inside the container, with `file_id` (UUID) as the key. No external object storage dependency.

**Dependencies:** Etcd only (no database)

---

### speech_server — Speech Recognition Service
**Port:** `:10001`  **Protocol:** gRPC / brpc

Wraps Baidu AI speech recognition API.

**RPC method:** `SpeechRecognition` — accepts raw PCM audio bytes, calls Baidu ASR SDK, returns transcribed text.

**Dependencies:** Baidu AI Cloud API (external), Etcd only

---

## Middleware

### MySQL 8.0
- ORM: **ODB** (C++ object-relational mapper) with connection pool
- All operations wrapped in `odb::transaction`

| Table | Owner | Key Operations |
|---|---|---|
| `user` | user_server | CRUD; unique index on `user_id`, `nickname`, `phone` |
| `relation` | friend_server | Bidirectional friend pairs; query by `user_id` |
| `friend_apply` | friend_server | Pending applications; exists/insert/delete/list |
| `chat_session` | friend_server | Session metadata; single/group chat types |
| `chat_session_member` | transmite_server | Session membership; batch insert; list by `session_id` |
| `message` | message_server | Message persistence; range + recent queries |

---

### Redis 6.0
- Client: **redis-plus-plus**; all keys use String type

| Class | Key Pattern | Value | Purpose |
|---|---|---|---|
| `Session` | `{ssid}` | `{uid}` | Stateless auth — gateway resolves uid from session |
| `Status` | `{uid}` | `""` | Online presence; set on login, deleted on disconnect |
| `Codes` | `{code_id}` | `{6-digit code}` | SMS verification codes, TTL = 5 minutes |

---

### Elasticsearch 7.17
- Client: **elasticlient**; Chinese analyzer: **ik_max_word**
- Custom helper classes: `ESIndex`, `ESInsert`, `ESSearch`, `ESRemove`

| Index | Fields | Search Strategy |
|---|---|---|
| `user` | user_id, nickname, phone, description, avatar_id | `should_match` multi-field OR + `must_not_terms` to exclude friends |
| `message` | content, chat_session_id, user_id, create_time | `must_term` on session + `must_match` on content |

**Write policy:** dual-write on every mutation (MySQL first, then ES). No transactional guarantee — eventual consistency.

---

### RabbitMQ 3.9
- Client: **amqp-cpp** + libev event loop (dedicated thread)
- Pattern: **Direct Exchange** with explicit queue binding

| Role | Service | Operation |
|---|---|---|
| Producer | transmite_server | `publish(exchange, MessageInfo.SerializeAsString(), routing_key)` |
| Consumer | message_server | `consume(queue, cb)` → process → `ack(deliveryTag)` |

Messages are only `ack`'d after both MySQL and ES writes succeed, preventing message loss.

---

### Etcd v3
- Client: **etcd-cpp-apiv3**

| Class | Purpose |
|---|---|
| `Registry` | Each service registers `key → host:port` on startup with 3-second lease keepalive |
| `Discovery` | Gateway (and services) `ls()` all nodes under a prefix, then `Watch` for PUT/DELETE events |
| `ServiceChannel` | In-memory channel pool; round-robin `choose()` for load balancing |

---

## Technology Stack

| Category | Technology |
|---|---|
| Language | C++17 |
| RPC Framework | brpc (Baidu RPC) |
| Serialization | Protobuf 3 |
| HTTP Server | cpp-httplib |
| WebSocket | websocketpp |
| ORM | ODB (MySQL backend) |
| Redis Client | redis-plus-plus |
| ES Client | elasticlient + cpr |
| MQ Client | amqp-cpp + libev |
| Service Discovery | etcd-cpp-apiv3 |
| Logging | spdlog + fmt |
| Config | gflags |
| Build | CMake 3.1+ |
| Containerization | Docker + Docker Compose |
| SMS | Alibaba Cloud DMS SDK |
| ASR | Baidu AI aip-cpp-sdk |

---

## Database Schema

### user
```sql
CREATE TABLE `user` (
  `id`          BIGINT UNSIGNED NOT NULL PRIMARY KEY AUTO_INCREMENT,
  `user_id`     VARCHAR(64) NOT NULL,
  `nickname`    VARCHAR(64) NULL,
  `description` TEXT NULL,
  `password`    VARCHAR(64) NULL,
  `phone`       VARCHAR(64) NULL,
  `avatar_id`   VARCHAR(64) NULL
) ENGINE=InnoDB;
-- Unique indexes: user_id, nickname, phone
```

### message
```sql
CREATE TABLE `message` (
  `id`           BIGINT UNSIGNED NOT NULL PRIMARY KEY AUTO_INCREMENT,
  `message_id`   VARCHAR(64) NOT NULL,
  `session_id`   VARCHAR(64) NOT NULL,
  `user_id`      VARCHAR(64) NOT NULL,
  `message_type` TINYINT UNSIGNED NOT NULL,  -- 0=STRING 1=IMAGE 2=FILE 3=SPEECH
  `create_time`  TIMESTAMP NULL,
  `content`      TEXT NULL,
  `file_id`      VARCHAR(64) NULL,
  `file_name`    VARCHAR(128) NULL,
  `file_size`    INT UNSIGNED NULL
) ENGINE=InnoDB;
```

---

## API Reference

All gateway endpoints are `POST`. The request and response bodies are **Protobuf** serialized (binary), wrapped in HTTP or WebSocket frames.

### User APIs

| Endpoint | Request | Response |
|---|---|---|
| `/service/user/get_phone_verify_code` | `phone_number` | `verify_code_id` |
| `/service/user/username_register` | `nickname`, `password` | `success` |
| `/service/user/username_login` | `nickname`, `password` | `login_session_id` |
| `/service/user/phone_register` | `phone_number`, `verify_code_id`, `verify_code` | `success` |
| `/service/user/phone_login` | `phone_number`, `verify_code_id`, `verify_code` | `login_session_id` |
| `/service/user/get_user_info` | `session_id` | `UserInfo` |
| `/service/user/set_avatar` | `session_id`, `avatar` (bytes) | `success` |
| `/service/user/set_nickname` | `session_id`, `nickname` | `success` |
| `/service/user/set_description` | `session_id`, `description` | `success` |
| `/service/user/set_phone` | `session_id`, `phone_number`, `verify_code_id`, `verify_code` | `success` |

### Friend & Chat Session APIs

| Endpoint | Description |
|---|---|
| `/service/friend/get_friend_list` | Get all friends of the current user |
| `/service/friend/add_friend_apply` | Send a friend request |
| `/service/friend/add_friend_process` | Approve or reject a friend request |
| `/service/friend/remove_friend` | Remove a friend (also removes the chat session) |
| `/service/friend/search_friend` | Full-text search for users via ES |
| `/service/friend/get_pending_friend_events` | List pending incoming friend requests |
| `/service/friend/get_chat_session_list` | List all chat sessions for the current user |
| `/service/friend/create_chat_session` | Create a group chat session |
| `/service/friend/get_chat_session_member` | List members of a chat session |

### Message APIs

| Endpoint | Description |
|---|---|
| `/service/message_storage/get_history` | Fetch messages within a time range |
| `/service/message_storage/get_recent` | Fetch the N most recent messages |
| `/service/message_storage/search_history` | Full-text search within a session |
| `/service/message_transmit/new_message` | Send a new message |

### Other APIs

| Endpoint | Description |
|---|---|
| `/service/file/get_single_file` | Download a single file by `file_id` |
| `/service/file/get_multi_file` | Batch download files |
| `/service/file/put_single_file` | Upload a single file |
| `/service/file/put_multi_file` | Batch upload files |
| `/service/speech/recognition` | Convert PCM audio to text |

---

## Message Delivery Flow

```
Client A
  │
  │ POST /service/message_transmit/new_message
  ▼
gateway_server
  │ Redis GET(ssid) → uid  [auth]
  │ brpc → transmite_server
  ▼
transmite_server
  │ gRPC → user_server: GetUserInfo(sender_uid)
  │ MySQL: members(session_id) → [uid_B, uid_C, ...]
  │ Assemble MessageInfo {message_id=uuid, timestamp, sender, content}
  │ RabbitMQ publish(exchange, MessageInfo.Serialize())
  │ Return success to Client A  ← async from here
  ▼
RabbitMQ (Direct Exchange)
  ▼
message_server (consumer)
  │ MySQL: INSERT message
  │ ES:    INSERT message index  (dual-write)
  │ ack(deliveryTag)
  ▼
gateway_server (push loop)
  │ Redis EXISTS(uid_B) → online?
  │   YES → Connection::connection(uid_B) → ws_conn_ptr
  │         WebSocket send(MessageInfo)
  │   NO  → skip; Client B fetches on next login via GetRecentMsg
  ▼
Client B (real-time delivery)
```

---

## Project Structure

```
server/
├── common/              # Shared headers
│   ├── mysql.hpp                  # ODBFactory — connection pool
│   ├── mysql_user.hpp             # UserTable CRUD
│   ├── mysql_message.hpp          # MessageTable — range/recent queries
│   ├── mysql_relation.hpp         # RelationTable — bidirectional friend pairs
│   ├── mysql_chat_session.hpp     # ChatSessionTable — single/group sessions
│   ├── mysql_chat_session_member.hpp  # ChatSessionMemberTable
│   ├── mysql_apply.hpp            # FriendApplyTable
│   ├── data_redis.hpp             # Session / Status / Codes wrappers
│   ├── data_es.hpp                # ESUser / ESMessage wrappers
│   ├── icsearch.hpp               # ESIndex / ESInsert / ESSearch / ESRemove
│   ├── rabbitmq.hpp               # MQClient — publish/consume
│   ├── etcd.hpp                   # Registry / Discovery
│   ├── channel.hpp                # ServiceChannel / ServiceManager (round-robin)
│   ├── dms.hpp                    # Alibaba Cloud SMS client
│   ├── asr.hpp                    # Baidu ASR wrapper
│   ├── logger.hpp                 # spdlog wrapper
│   └── utils.hpp                  # UUID, random code generation
│
├── gateway/             # API Gateway service
├── user/                # User service
├── friend/              # Friend & session service
├── message/             # Message storage service
├── transmite/           # Message relay service
├── file/                # File storage service
├── speech/              # Speech recognition service
│
├── proto/               # Protobuf definitions
│   ├── base.proto                 # UserInfo, MessageInfo, MessageType
│   ├── user.proto                 # UserService RPC definitions
│   ├── friend.proto               # FriendService RPC definitions
│   ├── message.proto              # MsgStorageService RPC definitions
│   ├── transmite.proto            # MsgTransmitService RPC definitions
│   ├── file.proto                 # FileService RPC definitions
│   ├── speech.proto               # SpeechService RPC definitions
│   └── notify.proto               # Push notification types
│
├── odb/                 # ODB model definitions (.hxx)
│   ├── user.hxx
│   ├── message.hxx
│   ├── relation.hxx
│   ├── chat_session.hxx
│   ├── chat_session_member.hxx
│   └── friend_apply.hxx
│
├── sql/                 # Auto-generated DDL (from ODB)
├── conf/                # Per-service configuration files (gflags)
├── third/               # Third-party headers (Baidu AI SDK)
├── example/             # Component usage examples
├── docker-compose.yml   # Full deployment descriptor
├── entrypoint.sh        # Container startup health-check script
└── depends.sh           # Dependency collector for Docker images
```

---

## Getting Started

### Prerequisites

- Docker >= 20.x
- Docker Compose >= 2.x
- (For local build) Ubuntu 22.04, CMake 3.1+, GCC/G++ with C++17 support

### Deploy with Docker Compose

**1. Configure the host IP in all config files**

Replace `10.0.0.235` with your actual server IP in every file under `conf/`:

```bash
sed -i 's/10.0.0.235/<YOUR_IP>/g' conf/*.conf
sed -i 's/10.0.0.235/<YOUR_IP>/g' docker-compose.yml
```

**2. Set your Alibaba Cloud DMS credentials** (required for SMS verification)

Edit `conf/user_server.conf`:
```
-dms_key_id=<YOUR_ACCESS_KEY_ID>
-dms_key_secret=<YOUR_ACCESS_KEY_SECRET>
```

**3. Build images and collect dependencies**

```bash
# Build each service
for svc in gateway file friend message speech transmite user; do
  cd $svc && mkdir -p build && cd build && cmake .. && make -j4
  cd ../..
done

# Collect shared library dependencies into each service directory
bash depends.sh
```

**4. Start all services**

```bash
docker-compose up -d
```

**5. Verify**

```bash
docker-compose ps        # All services should be "Up"
curl http://<YOUR_IP>:9000/service/user/username_register  # Should return a Protobuf error (method exists)
```

### Service Port Reference

| Service | Port | Protocol |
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

## Configuration

All services are configured via **gflags** flag files. Pass the path with `-flagfile=<path>`.

### Common Flags (all services)

| Flag | Description | Example |
|---|---|---|
| `-run_mode` | Production mode toggle | `true` |
| `-log_file` | Log output path | `/im/logs/user.log` |
| `-log_level` | Log verbosity (0=DEBUG) | `0` |
| `-registry_host` | Etcd endpoint | `http://10.0.0.235:2379` |
| `-instance_name` | Etcd registration key | `/user_service/instance` |
| `-access_host` | Address registered in Etcd | `10.0.0.235:10003` |
| `-listen_port` | brpc listening port | `10003` |
| `-rpc_timeout` | RPC timeout in ms (-1=none) | `-1` |
| `-rpc_threads` | brpc IO thread count | `1` |

### MySQL Flags

| Flag | Description |
|---|---|
| `-mysql_host` | MySQL host |
| `-mysql_user` | MySQL username |
| `-mysql_pswd` | MySQL password |
| `-mysql_db` | Database name (`bite_im`) |
| `-mysql_cset` | Character set (`utf8`) |
| `-mysql_pool_count` | Connection pool size |

### Redis Flags

| Flag | Description |
|---|---|
| `-redis_host` | Redis host |
| `-redis_port` | Redis port (default 6379) |
| `-redis_db` | Database index (default 0) |
| `-redis_keep_alive` | Enable TCP keepalive |

### RabbitMQ Flags (message_server, transmite_server)

| Flag | Description |
|---|---|
| `-mq_user` | RabbitMQ username |
| `-mq_pswd` | RabbitMQ password |
| `-mq_host` | RabbitMQ host:port |
| `-mq_msg_exchange` | Exchange name |
| `-mq_msg_queue` | Queue name |
| `-mq_msg_binding_key` | Routing/binding key |

---

## Building from Source

Each service follows the same CMake pattern:

```bash
cd <service_name>
mkdir build && cd build
cmake ..
make -j$(nproc)
```

CMake automatically generates Protobuf and ODB binding code before compilation if the generated files do not already exist.

### Dependencies

Install system dependencies (Ubuntu 22.04):

```bash
# Core libraries
apt-get install -y libssl-dev libcurl4-openssl-dev

# Install brpc, protobuf, gflags, spdlog, ODB, redis++,
# elasticlient, amqp-cpp, etcd-cpp-apiv3, websocketpp,
# cpp-httplib via your preferred method (vcpkg / apt / source build)
```

Refer to `depends.sh` for the full list of shared libraries required at runtime.

---

## License

This project is for educational and reference purposes.
