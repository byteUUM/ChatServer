// #include <ev.h>
// #include <amqpcpp.h>
// #include <amqpcpp/libev.h>
// #include <openssl/ssl.h>
// #include <openssl/opensslv.h>
// #include <memory.h>
// #include "logger.hpp"

// class MQClient
// {
// public:
//     using ptr=std::shared_ptr<MQClient>;
//     MQClient(std::string user,
//              std::string password,
//              std::string host)
//     {
//         _loop = EV_DEFAULT;
//         _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
//         std::string address = "amqp://" + user + ":" + password + "@" + host + "/";
//         _connection = std::make_unique<AMQP::TcpConnection>(_handler, address);
//         _channel = std::make_unique<AMQP::TcpChannel>(0);
//     }
//     void declareComponent(std::string exchange,
//                           std::string queue,
//                           std::string routing_key,
//                           AMQP::ExchangeType exchange_type)
//     {
//         // 4. 声明交换机
//         _channel->declareExchange(exchange,exchange_type)
//             .onError([](const char *message)
//                      {
//             std::cout << "声明交换机失败：" << message << std::endl;
//             exit(0); })
//             .onSuccess([]()
//                        { std::cout << "test-exchange 交换机创建成功！" << std::endl; });
//         // 5. 声明队列
//         _channel->declareQueue("test-queue")
//             .onError([](const char *message)
//                      {
//             std::cout << "声明队列失败：" << message << std::endl;
//             exit(0); })
//             .onSuccess([]()
//                        { std::cout << "test-queue 队列创建成功！" << std::endl; });
//         // 6. 针对交换机和队列进行绑定
//         _channel->bindQueue(exchange, "test-queue", "test-queue-key")
//             .onError([](const char *message)
//                      {
//             std::cout << "test-exchange - test-queue 绑定失败：" << message << std::endl;
//             exit(0); })
//             .onSuccess([]()
//                        { std::cout << "test-exchange - test-queue 绑定成功！" << std::endl; });
//     }
//     void publish()
//     {
//     }
//     void consume()
//     {
//     }
//     ~MQClient()
//     {
//     }

// private:
//     struct ev_loop *_loop;                            // 网络通信I/O事件监控句柄
//     std::unique_ptr<AMQP::LibEvHandler> _handler;     // AMQP与I/O关联的句柄
//     std::unique_ptr<AMQP::TcpConnection> _connection; // 连接对象
//     std::unique_ptr<AMQP::TcpChannel> _channel;       // 信道对象
// };
#pragma once
#include <ev.h>
#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <openssl/ssl.h>
#include <openssl/opensslv.h>
#include <iostream>
#include <functional>
#include "logger.hpp"

namespace bite_im{
class MQClient {
    public:
        using MessageCallback = std::function<void(const char*, size_t)>;
        using ptr = std::shared_ptr<MQClient>;
        MQClient(const std::string &user, 
            const std::string passwd,
            const std::string host) {
            _loop = EV_DEFAULT;
            _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
            //amqp://root:123456@127.0.0.1:5672/
            std::string url = "amqp://" + user + ":" + passwd + "@" + host + "/";
            AMQP::Address address(url);
            _connection = std::make_unique<AMQP::TcpConnection>(_handler.get(), address);
            _channel = std::make_unique<AMQP::TcpChannel>(_connection.get());

            _loop_thread = std::thread([this]() {
                ev_run(_loop, 0);
            });
        }
        ~MQClient() {
             ev_async_init(&_async_watcher, watcher_callback);
             ev_async_start(_loop, &_async_watcher);
             ev_async_send(_loop, &_async_watcher);
             _loop_thread.join();
             _loop = nullptr;
        }
        void declareComponents(const std::string &exchange,
            const std::string &queue,
            const std::string &routing_key = "routing_key",
            AMQP::ExchangeType echange_type = AMQP::ExchangeType::direct) {
            _channel->declareExchange(exchange, echange_type)
                .onError([](const char *message) {
                    LOG_ERR("声明交换机失败：{}", message);
                    exit(0);
                })
                .onSuccess([exchange](){
                    LOG_ERR("{} 交换机创建成功！", exchange);
                });
            _channel->declareQueue(queue)
                .onError([](const char *message) {
                    LOG_ERR("声明队列失败：{}", message);
                    exit(0);
                })
                .onSuccess([queue](){
                    LOG_ERR("{} 队列创建成功！", queue);
                });
            //6. 针对交换机和队列进行绑定
            _channel->bindQueue(exchange, queue, routing_key)
                .onError([exchange, queue](const char *message) {
                    LOG_ERR("{} - {} 绑定失败：", exchange, queue);
                    exit(0);
                })
                .onSuccess([exchange, queue, routing_key](){
                    LOG_ERR("{} - {} - {} 绑定成功！", exchange, queue, routing_key);
                });
        }
        bool publish(const std::string &exchange, 
            const std::string &msg, 
            const std::string &routing_key = "routing_key") {
            LOG_DEBUG("向交换机 {}-{} 发布消息！", exchange, routing_key);
            bool ret = _channel->publish(exchange, routing_key, msg);
            if (ret == false) {
                LOG_ERR("{} 发布消息失败：", exchange);
                return false;
            }
            return true;
        }
        void consume(const std::string &queue, const MessageCallback &cb) {
            LOG_DEBUG("开始订阅 {} 队列消息！", queue);
            _channel->consume(queue, "consume-tag")  //返回值 DeferredConsumer
                .onReceived([this, cb](const AMQP::Message &message, 
                    uint64_t deliveryTag, 
                    bool redelivered) {
                    cb(message.body(), message.bodySize());
                    _channel->ack(deliveryTag);
                })
                .onError([queue](const char *message){
                    LOG_ERR("订阅 {} 队列消息失败: {}", queue, message);
                    exit(0);
                });
        }
    private:
        static void watcher_callback(struct ev_loop *loop, ev_async *watcher, int32_t revents) {
            ev_break(loop, EVBREAK_ALL);
        }
    private:
        struct ev_async _async_watcher;
        struct ev_loop *_loop;
        std::unique_ptr<AMQP::LibEvHandler> _handler;
        std::unique_ptr<AMQP::TcpConnection> _connection;
        std::unique_ptr<AMQP::TcpChannel> _channel;
        std::thread _loop_thread;
};
}