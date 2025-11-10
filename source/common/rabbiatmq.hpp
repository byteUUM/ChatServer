#include <ev.h>
#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <openssl/ssl.h>
#include <openssl/opensslv.h>
#include <memory.h>
#include <../../../source/common/logger.hpp>

class MQClient
{
public:
    MQClient(std::string user,
             std::string password,
             std::string host)
    {
        _loop = EV_DEFAULT;
        _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
        std::string address = "amqp://" + user + ":" + password + "@" + host + "/";
        _connection = std::make_unique<AMQP::TcpConnection>(_handler, address);
        _channel = std::make_unique<AMQP::TcpChannel>(0);
    }
    void declareComponent(std::string exchange,
                          std::string queue,
                          std::string routing_key,
                          AMQP::ExchangeType exchange_type)
    {
        // 4. 声明交换机
        _channel->declareExchange(exchange,exchange_type)
            .onError([](const char *message)
                     {
            std::cout << "声明交换机失败：" << message << std::endl;
            exit(0); })
            .onSuccess([]()
                       { std::cout << "test-exchange 交换机创建成功！" << std::endl; });
        // 5. 声明队列
        _channel->declareQueue("test-queue")
            .onError([](const char *message)
                     {
            std::cout << "声明队列失败：" << message << std::endl;
            exit(0); })
            .onSuccess([]()
                       { std::cout << "test-queue 队列创建成功！" << std::endl; });
        // 6. 针对交换机和队列进行绑定
        _channel->bindQueue(exchange, "test-queue", "test-queue-key")
            .onError([](const char *message)
                     {
            std::cout << "test-exchange - test-queue 绑定失败：" << message << std::endl;
            exit(0); })
            .onSuccess([]()
                       { std::cout << "test-exchange - test-queue 绑定成功！" << std::endl; });
    }
    void publish()
    {
    }
    void consume()
    {
    }
    ~MQClient()
    {
    }

private:
    struct ev_loop *_loop;                            // 网络通信I/O事件监控句柄
    std::unique_ptr<AMQP::LibEvHandler> _handler;     // AMQP与I/O关联的句柄
    std::unique_ptr<AMQP::TcpConnection> _connection; // 连接对象
    std::unique_ptr<AMQP::TcpChannel> _channel;       // 信道对象
};