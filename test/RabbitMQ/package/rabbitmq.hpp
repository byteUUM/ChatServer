#include <ev.h>
#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <openssl/ssl.h>
#include <openssl/opensslv.h>
#include <memory.h>
#include "../../../source/common/logger.hpp"

class MQClient
{
public:
    using MessageCallback = std::function<void(const char *, size_t)>;
    MQClient(std::string user,
             std::string password,
             std::string host)
    {
        _loop = EV_DEFAULT;
        _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
        std::string address = "amqp://" + user + ":" + password + "@" + host + "/";
        _connection = std::make_unique<AMQP::TcpConnection>(_handler.get(), address);
        _channel = std::make_unique<AMQP::TcpChannel>(_connection.get());
        _loop_thread = std::thread([this]()
                                   { ev_run(_loop, 0); });
    }
    void declareComponents(const std::string &exchange,
                           const std::string &queue,
                           const std::string routing_key = "routing_key",
                           const AMQP::ExchangeType exchange_type = AMQP::ExchangeType::direct)
    {
        // 4. 声明交换机
        _channel->declareExchange(exchange, exchange_type)
            .onError([](const char *message)
                     {
            LOG_ERR("声明交换机失败：{}",message);
            exit(0); })
            .onSuccess([exchange]()
                       { LOG_INFO("{} 交换机创建成功！", exchange); });
        // 5. 声明队列
        _channel->declareQueue(queue)
            .onError([](const char *message)
                     {
            LOG_ERR( "声明队列失败：{}", message);
            exit(0); })
            .onSuccess([queue]()
                       { LOG_INFO("{} 队列创建成功！", queue); });
        // 6. 针对交换机和队列进行绑定
        _channel->bindQueue(exchange, queue, routing_key)
            .onError([&](const char *message)
                     {
            LOG_ERR( "{} - {} 绑定失败：{}" , exchange,queue,message);
            exit(0); })
            .onSuccess([&]()
                       { LOG_INFO("{} - {} 绑定成功！", exchange, queue); });
    }
    bool publish(std::string exchange, std::string msg, std::string routing_key = "routing_key")
    {
        // 7. 向交换机发布消息
        bool ret = _channel->publish(exchange, routing_key, msg);
        if (ret == false)
        {
            LOG_ERR("publish 失败");
            return false;
        }
        return true;
    }
    void consume(const std::string &queue, MessageCallback cb)
    {
        // AMQP::TcpChannel *channel, const AMQP::Message &message, uint64_t deliveryTag, bool redelivered
        _channel->consume(queue, "consume-tag") // 返回值 DeferredConsumer
            .onReceived([&](const AMQP::Message &message, uint64_t deliveryTag, bool redelivered)
                        {
                cb(message.body(),message.bodySize());
                _channel->ack(deliveryTag); })
            .onError([&](const char *message)
                     {
            LOG_ERR("订阅 {} 队列消息失败: {}",queue,message);
            exit(0); }); // 返回值是 AMQP::Deferred
    }
    ~MQClient()
    {
        ev_async_init(&_async_watcher, watcher_callback);
        ev_async_start(_loop, &_async_watcher);
        ev_async_send(_loop, &_async_watcher);
        _loop_thread.join();
        _loop = nullptr;
    }

private:
    static void watcher_callback(struct ev_loop *loop, ev_async *watcher, int32_t revents)
    {
        ev_break(loop, EVBREAK_ALL);
    }

private:
    struct ev_async _async_watcher;
    struct ev_loop *_loop;                            // 网络通信I/O事件监控句柄
    std::unique_ptr<AMQP::LibEvHandler> _handler;     // AMQP与I/O关联的句柄
    std::unique_ptr<AMQP::TcpConnection> _connection; // 连接对象
    std::unique_ptr<AMQP::TcpChannel> _channel;       // 信道对象
    std::thread _loop_thread;
};