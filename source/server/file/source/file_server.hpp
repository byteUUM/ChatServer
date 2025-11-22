#pragma once
#include <brpc/server.h>
#include <iostream>
#include "logger.hpp"
#include "file.pb.h"
#include "base.pb.h"
#include "etcd.hpp"
#include "util.hpp"
namespace bite_im
{
    class FileServiceImpl : public FileService
    {
    public:
        FileServiceImpl(const std::string& storage_path)
        :_storage_path(storage_path)
        {
            umask(0);
            mkdir(_storage_path.c_str(),0777);
            if(_storage_path.back()!='/') _storage_path.push_back('/');
        }
        void GetSingleFile(google::protobuf::RpcController *controller,
                           const ::bite_im::GetSingleFileReq *request,
                           ::bite_im::GetSingleFileRsp *response,
                           ::google::protobuf::Closure *done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            response->set_request_id(request->request_id());
            std::string fid =request->file_id();
            std::string filename= _storage_path+ fid;
            std::string body;
            bool ret = readFile(filename,body);
            if(ret == false)
            {
                response->set_errmsg("读取文件数据失败");
                response->set_success(false);
                LOG_ERR("读取文件{}失败",filename);
                return;
            }
            response->set_success(true);
            response->mutable_file_data()->set_file_id(fid);
            response->mutable_file_data()->set_file_content(body);
        }
        void GetMultiFile(google::protobuf::RpcController *controller,
                          const ::bite_im::GetMultiFileReq *request,
                          ::bite_im::GetMultiFileRsp *response,
                          ::google::protobuf::Closure *done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            response->set_request_id(request->request_id());
            for(int i=0;i<request->file_id_list_size();i++)
            {
                std::string fid = request->file_id_list(i);
                std::string filename = _storage_path + fid;
                std::string body;
                bool ret = readFile(filename, body);
                if(ret = false)
                {
                    response->set_success(false);
                    response->set_errmsg("文件读取失败");
                    LOG_ERR("{} 文件读取失败", filename);
                    return;
                }
                FileDownloadData data;
                data.set_file_id(fid);
                data.set_file_content(body);
                response->mutable_file_data()->insert({fid,data});
            }
            response->set_success(true);
        }
        void PutSingleFile(google::protobuf::RpcController *controller,
                           const ::bite_im::PutSingleFileReq *request,
                           ::bite_im::PutSingleFileRsp *response,
                           ::google::protobuf::Closure *done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            response->set_request_id(request->request_id());
            std::string fid = uuid();
            std::string filename = _storage_path+fid;
            bool ret = writeFile(filename,request->file_data().file_content());
            if(ret == false)
            {
                response->set_success(false);
                response->set_errmsg("上传文件失败");
                LOG_ERR("{}文件上传失败",filename);
                return;
            }
            response->set_success(true);
            response->mutable_file_info()->set_file_id(fid);
            response->mutable_file_info()->set_file_size(request->file_data().file_size());
            response->mutable_file_info()->set_file_name(request->file_data().file_name());
        }
        void PutMultiFile(google::protobuf::RpcController *controller,
                          const ::bite_im::PutMultiFileReq *request,
                          ::bite_im::PutMultiFileRsp *response,
                          ::google::protobuf::Closure *done) override final
        {
            brpc::ClosureGuard rpc_guard(done);
            response->set_request_id(request->request_id());
            for(int i = 0;i<request->file_data_size();i++)
            {
                std::string fid = uuid();
                std::string filename = _storage_path+fid;
                bool ret = writeFile(filename,request->file_data(i).file_content());
                if(ret == false)
                {
                    response->set_success(true);
                    response->set_errmsg("上传文件失败");
                    LOG_ERR("{} 文件上传失败");
                    return;
                }
                bite_im::FileMessageInfo* info = response->add_file_info();
                info->set_file_id(fid);
                info->set_file_size(request->file_data(i).file_size());
                info->set_file_name(request->file_data(i).file_name());
            }
            response->set_success(true);
        }

    private:
        std::string _storage_path;
    };
    class FileServer
    {
    public:
        using ptr = std::shared_ptr<FileServer>;
        FileServer(Registry::ptr reg_client, std::shared_ptr<brpc::Server> rpc_server)
            : _reg_client(reg_client),
              _rpc_server(rpc_server)
        {
        }
        void start()
        {
            _rpc_server->RunUntilAskedToQuit();
        }

    private:
        Registry::ptr _reg_client; //
        std::shared_ptr<brpc::Server> _rpc_server;
    };
    class FileServerBuild
    {
    public:
        void make_rpc_server(uint16_t port, int32_t timeout, uint8_t num_threads,const std::string& path)
        {
            _rpc_server = std::make_shared<brpc::Server>();
            FileServiceImpl *file_server = new FileServiceImpl(path);
            int ret = _rpc_server->AddService(file_server, brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
            if (ret == -1)
            {
                LOG_ERR("添加文件传输服务失败");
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
        FileServer::ptr build()
        {
            if (!_reg_client)
            {
                LOG_ERR("未注册语言服务");
                abort();
            }
            if (!_rpc_server)
            {
                LOG_ERR("未添加语言rpc服务");
            }
            FileServer::ptr server = std::make_shared<FileServer>(
                                                                  _reg_client,
                                                                  _rpc_server);
            return server;
        }

    private:
        Registry::ptr _reg_client; //
        std::shared_ptr<brpc::Server> _rpc_server;
    };
}