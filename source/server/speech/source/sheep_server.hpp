#include "logger.hpp"
// #include "../../common/brpc.hpp"
#include "asr.hpp"
#include "etcd.hpp"
#include <brpc/server.h>
#include "speech.pb.h"

namespace bite_im
{
    class SpeechServiceImpl : public SpeechService
    {
    public:
        SpeechServiceImpl(ASRClient::ptr asr_client)
            : _asr_client(asr_client)
        {
        }
        void SpeechRecognition(google::protobuf::RpcController *controller,
                               const ::bite_im::SpeechRecognitionReq *request,
                               ::bite_im::SpeechRecognitionRsp *response,
                               ::google::protobuf::Closure *done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            std::string res, err;
            res = _asr_client->recognize(request->speech_content(), err);
            if (res.empty())
            {
                response->set_request_id(response->request_id());
                response->set_success(false);
            }
            response->set_request_id(response->request_id());
            response->set_success(true);
            response->set_recognition_result(res);
        }

    private:
        ASRClient::ptr _asr_client;
    };
    class SpeechServer
    {
    public:
        using ptr = std::shared_ptr<SpeechServer>;
        SpeechServer(ASRClient::ptr asr_client, Registry::ptr reg_client, std::shared_ptr<brpc::Server> rpc_server)
            : _asr_client(asr_client),
              _reg_client(reg_client),
              _rpc_server(rpc_server)
        {
        }
        void start()
        {
            _rpc_server->RunUntilAskedToQuit();
        }

    private:
        ASRClient::ptr _asr_client;
        Registry::ptr _reg_client; //
        std::shared_ptr<brpc::Server> _rpc_server;
    };
    class SpeechServerBuild
    {
    public:
        void make_asr_object(const std::string &app_id,
                             const std::string &api_key,
                             const std::string &secret_key)
        {
            _asr_client = std::make_shared<ASRClient>(app_id, api_key, secret_key);
        }
        void make_rpc_server(uint16_t port, int32_t timeout, uint8_t num_threads)
        {
            if (_asr_client.get() == nullptr)
            // if(!_asr_client)
            {
                if (_asr_client.get() == nullptr)
                    std::cout << "nullptr" << std::endl;
                LOG_ERR("未初始化语言识别");
                abort();
            }
            _rpc_server = std::make_shared<brpc::Server>();
            SpeechServiceImpl *speech_server = new SpeechServiceImpl(_asr_client);
            int ret = _rpc_server->AddService(speech_server, brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
            if (ret == -1)
            {
                LOG_ERR("添加语言服务失败");
                abort();
            }
            brpc::ServerOptions options;
            options.idle_timeout_sec = timeout;
            options.num_threads = num_threads;
            ret = _rpc_server->Start(port, &options);
            if (ret == -1)
            {
                LOG_ERR("服务器启动失败");
                abort();
            }
        }
        void make_reg_object(const std::string &reg_host,
                             const std::string &service_name,
                             const std::string &access_host)
        {
            _reg_client = std::make_shared<Registry>(reg_host);
            _reg_client->registry(service_name, access_host);
        }
        SpeechServer::ptr build()
        {
            if (!_asr_client)
            {
                LOG_ERR("未初始化语言识别");
                abort();
            }
            if (!_reg_client)
            {
                LOG_ERR("未注册语言服务");
                abort();
            }
            if (!_rpc_server)
            {
                LOG_ERR("未添加语言rpc服务");
            }
            SpeechServer::ptr server = std::make_shared<SpeechServer>(_asr_client,
                                                                      _reg_client,
                                                                      _rpc_server);
            return server;
        }

    private:
        ASRClient::ptr _asr_client;
        Registry::ptr _reg_client; //
        std::shared_ptr<brpc::Server> _rpc_server;
    };
}