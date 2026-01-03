#include "logger.hpp"
// #include "../../common/brpc.hpp"
#include "asr.hpp"
#include "etcd.hpp"
#include <brpc/server.h>
#include "speech.pb.h"
#include "util.hpp"

namespace bite_im
{
    class UserServiceImpl : public UserService
    {
    public:
        UserServiceImpl(ASRClient::ptr asr_client)
            : _asr_client(asr_client)
        {}
        bool nickname_check(const std::string& nickname)
        {
            return nickname.size() <= 10;
        }
        bool password_check(const std::string& password)
        {
            if(password.size() < 6 || password.size() > 16)
                return false;
            for(auto c : password)
            {
                if(!((c>='0'&&c<='9')
                    ||(c>='a'&&c<='z')
                    ||(c>='A'&&c<='Z')
                    ||c=='-'||c=='_'))
                return false;
            }
            return true;
        }
        virtual void UserRegister(::google::protobuf::RpcController* controller,
                       const ::bite_im::UserRegisterReq* request,
                       ::bite_im::UserRegisterRsp* response,
                       ::google::protobuf::Closure* done) override final
        {
            auto err_response = [this, response](const std::string &rid, 
                const std::string &errmsg) -> void {
                response->set_request_id(rid);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            brpc::ClosureGuard rpc_guard(done);
            //昵称检查
            bool ret = nickname_check(request->nickname());
            if(!ret)
            {
                LOG_ERR("昵称过长");
                return err_response(request->request_id(), "昵称过长");
            }
            //密码检查
            ret = password_check(request->password());
            if(!ret)
            {
                LOG_ERR("密码格式错误");
                return err_response(request->request_id(), "密码格式错误");
            }
            //检查昵称是否被占用
            auto user = _mysql_client->select_by_nickname(request->nickname());
            if(!user)
            {
                LOG_ERR("用户名已经存在");
                return err_response(request->request_id(), "用户名称已经存在");
            }
            //保存到数据库
                //组织用户信息
            std::string uid = uuid();
            ret = _mysql_client->insert(std::make_shared<User>(uid, request->nickname(), request->password()));
            if(!ret)
            {
                LOG_ERR("数据保存失败");
                return err_response(request->request_id(), "数据保存失败");
            }
            //保存到es
            ret  = _es_client->appendData(uid, "", request->nickname(), "", "");
            if(!ret)
            {
                LOG_ERR("数据推送失败");
                return err_response(request->request_id(), "数据推送失败");
            }
            //组织响应并返回
            response->set_request_id(request->request_id());
            response->set_success(true);
        }
        virtual void UserLogin(::google::protobuf::RpcController* controller,
                            const ::bite_im::UserLoginReq* request,
                            ::bite_im::UserLoginRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            auto err_response = [this, response](const std::string &rid, 
                const std::string &errmsg) -> void {
                response->set_request_id(rid);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            auto user = _mysql_client->select_by_nickname(request->nickname());
            if(!user||user->password()!=request->password())
            {
                LOG_ERR("用户名或密码错误");
                return err_response(request->request_id(), "用户名或密码错误");
            }
            //检查是否已经在线
            bool ret = _redis_client->exists(user->user_id());
            if(!ret)
            {
                LOG_ERR("用户已经在线");
                return err_response(request->request_id(), "用户已经在线");
            }
            //创建会话，并保存到redis
            std::string ssid = uuid();
            ret = _redis_client->set(ssid, user->user_id());
            _redis_status->append(user->user_id());
            //5. 组织响应，返回生成的会话 ID
            response->set_request_id(request->request_id());
            response->set_login_session_id(ssid);
            response->set_success(true);
        }
        bool phone_check(const std::string& phone)
        {
            if(phone.size()!=11) return false;
            if(phone[0]!='1') return false;
            if(phone[1]<'3'|phone[1]>'9') return false;
            for(auto c:phone)
                if(c<'0'||c>'9') return false;
            return true;
        }
        virtual void GetPhoneVerifyCode(::google::protobuf::RpcController* controller,
                            const ::bite_im::PhoneVerifyCodeReq* request,
                            ::bite_im::PhoneVerifyCodeRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            std::string phone = request->phone();
            auto err_response = [this, response](const std::string &rid, 
                const std::string &errmsg) -> void {
                    response->set_request_id(rid);
                    response->set_success(false);
                    response->set_errmsg(errmsg);
                    return;
            };
            //检查手机号是否正确
            bool ret = phone_check(phone);
            if(!ret)
            {
                LOG_ERR("{}-手机号格式错误",phone);
                return err_response(request->request_id(),"手机号格式错误");
            }
            //生成验证码
            std::string code = vcode();
            std::string code_id = uuid();
            //保存验证码到redis
            _redis_client->set(code_id, code);
            //发送给客户端
            ret = _dms_client->send_phone_verify_code(phone, code);
            if(!ret)
            {
                LOG_ERR("{}-验证码发送失败",phone);
                return err_response(request->request_id(),"验证码发送失败");
            }
            response->set_request_id(request->request_id());
            response->set_success(true);
            response->set_verify_code_id(code_id);
        }
        virtual void PhoneRegister(::google::protobuf::RpcController* controller,
                            const ::bite_im::PhoneRegisterReq* request,
                            ::bite_im::PhoneRegisterRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            std::string phone = request->phone();
            std::string code = request->verify_code();
            std::string code_id = request->verify_code_id();
            auto err_response = [this, response](const std::string &rid, 
                const std::string &errmsg) -> void {
                    response->set_request_id(rid);
                    response->set_success(false);
                    response->set_errmsg(errmsg);
                    return;
            };
            //检查手机号是否正确
            bool ret = phone_check(phone);
            if(!ret)
            {
                LOG_ERR("{}-手机号格式错误",phone);
                return err_response(request->request_id(),"手机号格式错误");
            }
            //检查验证码是否正确
            auto vcode = _redis_codes(code_id);
            if(vcode!=code)
            {
                LOG_ERR("{}-{}验证码错误",vcode,code);
                return err_response(request->request_id(),"验证码错误");
            }
            //手机是否注册过
            auto user = _mysql_client->select_by_phone(phone);
            if(user)
            {
                LOG_ERR("{}-手机号已经注册",phone);
                return err_response(request->request_id(),"手机号已经注册，请勿重复注册");
            }
            //数据库新增用户数据
            std::string uid = uuid();
            ret = _mysql_client->insert(std::make_shared<User>(uid,phone));
            if(!ret)
            {
                LOG_ERR("数据保存失败");
                return err_response(request->request_id(), "数据保存失败");
            }
            //将信息推送到es
            ret = _es_client->appendData(uid,phone,uid,"","");
            if(!ret)
            {
                LOG_ERR("es推送失败",phone);
                return err_response(request->request_id(),"索引创建失败");
            }
            response->set_request_id(rid);
            response->set_success(true);
        }
        virtual void PhoneLogin(::google::protobuf::RpcController* controller,
                            const ::bite_im::PhoneLoginReq* request,
                            ::bite_im::PhoneLoginRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
                        const ::bite_im::PhoneLoginReq* request,
            ::bite_im::PhoneLoginRsp* response,
            ::google::protobuf::Closure* done){
            LOG_DEBUG("收到手机号登录请求！");
            brpc::ClosureGuard rpc_guard(done);
            auto err_response = [this, response](const std::string &rid, 
                const std::string &errmsg) -> void {
                response->set_request_id(rid);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出手机号码和验证码 ID，以及验证码。
            std::string phone = request->phone_number();
            std::string code_id = request->verify_code_id();
            std::string code = request->verify_code();
            // 2. 检查注册手机号码是否合法
            bool ret = phone_check(phone);
            if (ret == false) {
                LOG_ERROR("{} - 手机号码格式错误 - {}！", request->request_id(), phone);
                return err_response(request->request_id(), "手机号码格式错误!");
            }
            // 3. 根据手机号从数据数据进行用户信息查询，判断用用户是否存在
            auto user = _mysql_user->select_by_phone(phone);
            if (!user) {
                LOG_ERROR("{} - 该手机号未注册用户 - {}！", request->request_id(), phone);
                return err_response(request->request_id(), "该手机号未注册用户!");
            }
            // 4. 从 redis 数据库中进行验证码 ID-验证码一致性匹配
            auto vcode = _redis_codes->code(code_id);
            if (vcode != code) {
                LOG_ERROR("{} - 验证码错误 - {}-{}！", request->request_id(), code_id, code);
                return err_response(request->request_id(), "验证码错误!");
            }
            _redis_codes->remove(code_id);
            // 5. 根据 redis 中的登录标记信息是否存在判断用户是否已经登录。
            ret = _redis_status->exists(user->user_id());
            if (ret == true) {
                LOG_ERROR("{} - 用户已在其他地方登录 - {}！", request->request_id(), phone);
                return err_response(request->request_id(), "用户已在其他地方登录!");
            }
            //4. 构造会话 ID，生成会话键值对，向 redis 中添加会话信息以及登录标记信息
            std::string ssid = uuid();
            _redis_session->append(ssid, user->user_id());
            //5. 添加用户登录信息
            _redis_status->append(user->user_id());
            // 7. 组织响应，返回生成的会话 ID
            response->set_request_id(request->request_id());
            response->set_login_session_id(ssid);
            response->set_success(true);
        }
        virtual void GetUserInfo(::google::protobuf::RpcController* controller,
                            const ::bite_im::GetUserInfoReq* request,
                            ::bite_im::GetUserInfoRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
        }
        // virtual void GetMultiUserInfo(::google::protobuf::RpcController* controller,
        //                     const ::bite_im::GetMultiUserInfoReq* request,
        //                     ::bite_im::GetMultiUserInfoRsp* response,
        //                     ::google::protobuf::Closure* done) override final
        // {
        //     brpc::ClosureGuard rpc_guard(done);
        // }
               virtual void GetMultiUserInfo(::google::protobuf::RpcController* controller,
            const ::bite_im::GetMultiUserInfoReq* request,
            ::bite_im::GetMultiUserInfoRsp* response,
            ::google::protobuf::Closure* done){
            LOG_DEBUG("收到批量用户信息获取请求！");
            brpc::ClosureGuard rpc_guard(done);
            //1. 定义错误回调
            auto err_response = [this, response](const std::string &rid, 
                const std::string &errmsg) -> void {
                response->set_request_id(rid);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            //2. 从请求中取出用户ID --- 列表
            std::vector<std::string> uid_lists;
            for (int i = 0; i < request->users_id_size(); i++) {
                uid_lists.push_back(request->users_id(i));
            }
            //3. 从数据库进行批量用户信息查询
            auto users = _mysql_user->select_multi_users(uid_lists);
            if (users.size() != request->users_id_size()) {
                LOG_ERROR("{} - 从数据库查找的用户信息数量不一致 {}-{}！", 
                    request->request_id(), request->users_id_size(), users.size());
                return err_response(request->request_id(), "从数据库查找的用户信息数量不一致!");
            }
            //4. 批量从文件管理子服务进行文件下载
            auto channel = _mm_channels->choose(_file_service_name);
            if (!channel) {
                LOG_ERROR("{} - 未找到文件管理子服务节点 - {}！", request->request_id(), _file_service_name);
                return err_response(request->request_id(), "未找到文件管理子服务节点!");
            }
            bite_im::FileService_Stub stub(channel.get());
            bite_im::GetMultiFileReq req;
            bite_im::GetMultiFileRsp rsp;
            req.set_request_id(request->request_id());
            for (auto &user : users) {
                if (user.avatar_id().empty()) continue;
                req.add_file_id_list(user.avatar_id());
            }
            brpc::Controller cntl;
            stub.GetMultiFile(&cntl, &req, &rsp, nullptr);
            if (cntl.Failed() == true || rsp.success() == false) {
                LOG_ERROR("{} - 文件子服务调用失败：{} - {}！", request->request_id(), 
                    _file_service_name, cntl.ErrorText());
                return err_response(request->request_id(), "文件子服务调用失败!");
            }
            //5. 组织响应（）
            for (auto &user : users) {
                auto user_map = response->mutable_users_info();//本次请求要响应的用户信息map
                auto file_map = rsp.mutable_file_data(); //这是批量文件请求响应中的map 
                UserInfo user_info;
                user_info.set_user_id(user.user_id());
                user_info.set_nickname(user.nickname());
                user_info.set_description(user.description());
                user_info.set_phone(user.phone());
                user_info.set_avatar((*file_map)[user.avatar_id()].file_content());
                (*user_map)[user_info.user_id()] = user_info;
            }
            response->set_request_id(request->request_id());
            response->set_success(true);
        }
        virtual void SetUserAvatar(::google::protobuf::RpcController* controller,
                            const ::bite_im::SetUserAvatarReq* request,
                            ::bite_im::SetUserAvatarRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
        }
        virtual void SetUserNickname(::google::protobuf::RpcController* controller,
                            const ::bite_im::SetUserNicknameReq* request,
                            ::bite_im::SetUserNicknameRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
        }
        virtual void SetUserDescription(::google::protobuf::RpcController* controller,
                            const ::bite_im::SetUserDescriptionReq* request,
                            ::bite_im::SetUserDescriptionRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
        }
        virtual void SetUserPhoneNumber(::google::protobuf::RpcController* controller,
                            const ::bite_im::SetUserPhoneNumberReq* request,
                            ::bite_im::SetUserPhoneNumberRsp* response,
                            ::google::protobuf::Closure* done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
        }
    private:
        ESUser::ptr _es_user;
        UserTable::ptr _mysql_user;
        Session::ptr _redis_session;
        Status::ptr _redis_status;
        Codes::ptr _redis_codes;
        //这边是rpc调用客户端相关对象
        std::string _filename;
        ServiceManager::ptr _service_manager;
        DMSClient::ptr _dms_client;
    };
    class UserServer
    {
    public:
        UserServer(
            const std::string &service_discoverer,
            const std::string& registry_client,
            const std::string& es_client,
            const std::string& mysql_client,
            const std::string& redis_client,
            const std::string& rpc_server)
        :_mysql_client(mysql_client),
        _es_client(es_client),
        _redis_client(redis_client),
        _registry_client(registry_client),
        _service_discovery(service_discoverer),
        _rpc_server(rpc_server){}
    private:
        std::shared_ptr<odb::core::database> _mysql_client;
        std::shared_ptr<elasticlient::Client> _es_client;
        std::shared_ptr<sw::redis::Redis> _redis_client;

        Registry::ptr _registry_client;
        Discovery::ptr _service_discovery;
        std::shared_ptr<brpc::Server> _rpc_server;
    };
    class UserServerBuild
    {
    public:
        void make_mysql_object(const std::string &user,
            const std::string &user,
            const std::string &pswd,
            const std::string &host,
            const std::string &db,
            const std::string &cset,
            int port,
            int conn_pool_count) {
            _mysql_client = ODBFactory::create(user, pswd, host, db, cset, port, conn_pool_count);
        }
        void make_redis_object(
            const std::string host,
            int port,
            int db,
            bool keep_alive)
        {
            RedisClientFactory rcf;
            _redis_client = _rcf.create(host, port, db, keep_alive);
        }
        void make_es_object(const std::vector<std::string> host_list)
        {
            _es_client = ESClientFactory::create(host_list);
        }
        void make_registry_object(const std::string &reg_host,
            const std::string &service_name,
            const std::string &access_host) 
        {
            _registry_client = Registry::ptr(new Registry(host));
            _registry_client->registry(service_name, access_host);
        }
        void make_dms_object(const std::string &access_key_id,
            const std::string &access_key_secret)
        {
            _dms_client = DMSClient::ptr(new DMSClient(access_key_id, access_key_secret));
        }
        void make_discovery_object(const std::string &reg_host,
            const std::string &base_service_name,
            const std::string &filename) 
        {
            _filename = filename;
            _service_manager = std::make_shared<ServiceManager>();
            _service_manager->declared(file_service_name);
            LOG_DEBUG("设置文件子服务为需添加管理的子服务：{}", file_service_name);
            auto put_cb = std::bind(&ServiceManager::onServiceOnline, _service_manager.get(), std::placeholders::_1, std::placeholders::_2);
            auto del_cb = std::bind(&ServiceManager::onServiceOffline, _service_manager.get(), std::placeholders::_1, std::placeholders::_2);
            _service_discoverer = std::make_shared<Discovery>(reg_host, base_service_name, put_cb, del_cb);
        }
        void make_rpc_server(uint16_t port, int32_t timeout, uint8_t num_threads) {
            if (!_es_client) {
                LOG_ERROR("还未初始化ES搜索引擎模块！");
                abort();
            }
            if (!_mysql_client) {
                LOG_ERROR("还未初始化Mysql数据库模块！");
                abort();
            }
            if (!_redis_client) {
                LOG_ERROR("还未初始化Redis数据库模块！");
                abort();
            }
            if (!_service_manager) {
                LOG_ERROR("还未初始化信道管理模块！");
                abort();
            }
            if (!_dms_client) {
                LOG_ERROR("还未初始化短信平台模块！");
                abort();
            }
            _rpc_server = std::make_shared<brpc::Server>();

            UserServiceImpl *user_service = new UserServiceImpl(_dms_client, _es_client,
                _mysql_client, _redis_client, _service_manager, _file_service_name);
            int ret = _rpc_server->AddService(user_service, 
                brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
            if (ret == -1) {
                LOG_ERROR("添加Rpc服务失败！");
                abort();
            }
            brpc::ServerOptions options;
            options.idle_timeout_sec = timeout;
            options.num_threads = num_threads;
            ret = _rpc_server->Start(port, &options);
            if (ret == -1) {
                LOG_ERROR("服务启动失败！");
                abort();
            }
        }
        UserServer::ptr build() {
            if (!_service_discoverer) {
                LOG_ERROR("还未初始化服务发现模块！");
                abort();
            }
            if (!_registry_client) {
                LOG_ERROR("还未初始化服务注册模块！");
                abort();
            }
            if (!_rpc_server) {
                LOG_ERROR("还未初始化RPC服务器模块！");
                abort();
            }
            UserServer::ptr server = std::make_shared<UserServer>(
                _service_discoverer, _registry_client,
                _es_client, _mysql_client, _redis_client, _rpc_server);
            return server;
        }
    private:
        Registry::ptr _registry_client;

        std::shared_ptr<odb::core::database> _mysql_client;
        std::shared_ptr<elasticlient::Client> _es_client;
        std::shared_ptr<sw::redis::Redis> _redis_client;

        std::string _filename;
        ServiceManager::ptr _service_manager;
        Discovery::ptr _service_discovery;

        DMSClient::ptr _dms_client;
        
        std::shared_ptr<brpc::Server> _rpc_server;
    };
}