#include <gflags/gflags.h>
#include <thread>
#include <logger.hpp>
#include <brpc/server.h>
#include "main.pb.h"
#include "etcd.hpp"
#include "channel.hpp"
DEFINE_bool(run_mode, false, "程序的运行模式，false-调试；true-发布；");
DEFINE_string(log_file, "", "发布模式下，用于指定日志的输出文件");
DEFINE_int32(log_level, 0, "发布模式下，用于指定日志输出等级");

DEFINE_string(etcd_host, "http://127.0.0.1:2379", "服务注册中心地址");
DEFINE_string(base_service, "/service", "服务监控根目录");
DEFINE_string(call_service, "/service/echo", "当前实例名称");

int main(int argc, char *argv[])
{
    google::ParseCommandLineFlags(&argc, &argv, true);
    init_logger(FLAGS_run_mode, FLAGS_log_file, FLAGS_log_level);
    // 构造rpc管理对象
    ServiceManage::ptr sm(std::make_shared<ServiceManage>());
    sm->declard(FLAGS_call_service);
    auto put_cb = std::bind(&ServiceManage::onServiceOnline, sm.get(), std::placeholders::_1, std::placeholders::_2);
    auto del_cb = std::bind(&ServiceManage::onServiceOffline, sm.get(), std::placeholders::_1, std::placeholders::_2);
    // 构建服务发现对象
    std::cout<<"构建服务发现对象"<<std::endl;
    //Discovery::ptr dclient = std::make_shared<Discovery>(FLAGS_etcd_host, FLAGS_base_service, put_cb, del_cb);
    int i = 0;
    while (1)
    {
        i++;
        Discovery::ptr dclient = std::make_shared<Discovery>(FLAGS_etcd_host, FLAGS_base_service, put_cb, del_cb);
        // 通过rpc管理对象获取信道
        std::shared_ptr<brpc::Channel> channel = sm->choose(FLAGS_call_service);
        if (!channel)
        {
            std::this_thread::sleep_for(std::chrono::seconds(3));
            std::cout<<i<<std::endl;
            continue;
            //return -1;
        }
        std::cout<<"yy"<<std::endl;
        example::EchoService_Stub stub(channel.get());
        example::EchoRequest req;
        req.set_message("hello brpc");
        // 发起调用
        brpc::Controller *cntl = new brpc::Controller();
        example::EchoResponse *rsp = new example::EchoResponse();
        stub.Echo(cntl, &req, rsp, nullptr);
        if (cntl->Failed() == true)
        {
            delete cntl;
            delete rsp;
            LOG_ERR("调用失败");
            return -1;
        }
        std::cout << "收到响应 " << rsp->message() << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(3));
    }
    return 0;
}