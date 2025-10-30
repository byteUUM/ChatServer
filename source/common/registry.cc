#include "etcd.hpp"
#include <gflags/gflags.h>
#include <thread>
#include <logger.hpp>
#include "main.pb.h"
#include <brpc/server.h>

DEFINE_bool(run_mode, false, "程序的运行模式，false-调试；true-发布；");
DEFINE_string(log_file, "", "发布模式下，用于指定日志的输出文件");
DEFINE_int32(log_level, 0, "发布模式下，用于指定日志输出等级");

DEFINE_string(etcd_host, "http://127.0.0.1:2379", "服务注册中心地址");
DEFINE_string(base_service, "/service", "服务监控根目录");
DEFINE_string(instance_name, "/echo/instance", "当前实例名称");
DEFINE_string(access_host, "127.0.0.1:7070", "当前实例的外部访问地址");
DEFINE_int32(listen_port, 7070, "Rpc服务监听端口");

class EchoServiceImpl : public example::EchoService
{
public:
    void Echo(google::protobuf::RpcController *controller,
              const ::example::EchoRequest *request,
              ::example::EchoResponse *response,
              ::google::protobuf::Closure *done) override final
    {
        brpc::ClosureGuard rpc_guard(done); // 智能指针管理消息发送
        std::cout << "收到消息" << request->message() << std::endl;
        std::string str = request->message() + "---响应";
        response->set_message(str);
    }

private:
};
int main(int argc, char *argv[])
{
    google::ParseCommandLineFlags(&argc, &argv, true);
    init_logger(FLAGS_run_mode, FLAGS_log_file, FLAGS_log_level);

    // 关闭brpc的默认日志输出
    logging::LoggingSettings settings;
    settings.logging_dest = logging::LoggingDestination::LOG_TO_NONE;
    logging::InitLogging(settings);
    // 1.构建服务器
    brpc::Server server;
    // 2.向服务器对象中新增EchoService服务
    EchoServiceImpl echo_service;
    int ret = server.AddService(&echo_service, brpc::ServiceOwnership::SERVER_DOESNT_OWN_SERVICE);
    if (ret == -1)
    {
        std::cout << "服务添加失败" << std::endl;
        return -1;
    }
    // 3.启动服务
    brpc::ServerOptions options;   // 服务器配置类
    options.idle_timeout_sec = -1; // 连接空闲超时时间，超时后关闭
    options.num_threads = 1;       // io线程数
    ret = server.Start(7070, &options);
    if (ret == -1)
    {
        std::cout << "服务启动失败" << std::endl;
        return -2;
    }

    Registry::ptr rclient = std::make_shared<Registry>(FLAGS_etcd_host);
    rclient->registry(FLAGS_base_service + FLAGS_instance_name, FLAGS_access_host);
    LOG_DEBUG("服务启动: {}", FLAGS_base_service + FLAGS_instance_name);

    server.RunUntilAskedToQuit(); // 等待运行结束
    return 0;
}
