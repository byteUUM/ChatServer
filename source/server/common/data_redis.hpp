#include <sw/redis++/redis.h>
#include <thread>
#include <iostream>

namespace bite_im
{
    // Redis客户端工厂类，用于创建Redis连接
    class RedisClientFactory
    {
    public:
        // 创建Redis客户端连接
        static std::shared_ptr<sw::redis::Redis> create(
            const std::string host,
            int port,
            int db,
            bool keep_alive)
        {
            sw::redis::ConnectionOptions opts;
            opts.host = host;
            opts.port = port;
            opts.db = db;
            opts.keep_alive = keep_alive;
            return std::make_shared<sw::redis::Redis>(opts);
        }
    };
        
    // 会话管理类，用于管理用户会话信息
    class Session
    {
    public:
        using ptr = std::shared_ptr<Session>;
        // 构造函数，接收Redis客户端
        Session(const std::shared_ptr<sw::redis::Redis>& redis_client)
        :_redis_client(redis_client)
        {}
            
        // 添加会话，将会话ID和用户ID的映射关系存储到Redis中
        void append(const std::string& ssid,const std::string& uid)
        {
            _redis_client->set(ssid,uid);
        }
            
        // 移除会话，根据会话ID删除对应的会话信息
        void remove(const std::string& ssid)
        {
            _redis_client->del(ssid);
        }
            
        // 根据会话ID获取用户ID
        sw::redis::OptionalString uid(const std::string& ssid)
        {
            return _redis_client->get(ssid);
        }
    private:
        std::shared_ptr<sw::redis::Redis> _redis_client;  // Redis客户端
    };
        
    // 状态管理类，用于管理用户在线状态
    class Status
    {
    public:
        using ptr = std::shared_ptr<Status>;
        Status(const std::shared_ptr<sw::redis::Redis>& redis_client)
        :_redis_client(redis_client)
        {}
            
        // 添加用户状态，将用户ID标记为在线状态
        void addend(const std::string& uid)
        {
            _redis_client->set(uid,"");
        }
            
        // 移除用户状态，将用户ID从在线状态中删除
        void remove(const std::string& uid)
        {
            _redis_client->del(uid);
        }
            
        // 检查用户是否在线
        bool exists(const std::string& uid)
        {
            auto ret = _redis_client->get(uid);
            if(ret) return true;
            return false;
        }
    private:
        std::shared_ptr<sw::redis::Redis> _redis_client;  // Redis客户端
    };
        
    // 验证码管理类，用于管理验证码信息
    class Codes
    {
    public:
        using ptr = std::shared_ptr<Codes>;
        Codes(const std::shared_ptr<sw::redis::Redis>& redis_client)
        :_redis_client(redis_client)
        {}
            
        // 添加验证码，将验证码ID和验证码内容存储到Redis中，默认有效期为60秒
        void addend(const std::string& cid,const std::string& code,
            std::chrono::milliseconds t = std::chrono::milliseconds(60000))
        {
            _redis_client->set(cid,code,t);
        }
            
        // 移除验证码，根据验证码ID删除对应的验证码
        void remove(const std::string& cid)
        {
            _redis_client->del(cid);
        }
            
        // 根据验证码ID获取验证码内容
        sw::redis::OptionalString code(const std::string& cid)
        {
            return _redis_client->get(cid);
        }
    private:
        std::shared_ptr<sw::redis::Redis> _redis_client;
    };
}