#include <sw/redis++/redis.h>
#include <gflags/gflags.h>
#include <thread>
#include <iostream>
#include <vector>

DEFINE_string(ip, "127.0.0.1", "这是服务器的IP地址，格式：127.0.0.1");
DEFINE_int32(port, 6379, "这是服务器的端口, 格式: 8080");
DEFINE_int32(db, 0, "库的编号：默认0号");
DEFINE_bool(keep_alive, true, "是否进行长连接保活");

void print(sw::redis::Redis& client)
{
    if(client.get("会话1")) std::cout<<*client.get("会话1")<<std::endl;
    if(client.get("会话2")) std::cout<<*client.get("会话2")<<std::endl;
    if(client.get("会话3")) std::cout<<*client.get("会话3")<<std::endl;
    if(client.get("会话4")) std::cout<<*client.get("会话4")<<std::endl;
    if(client.get("会话5")) std::cout<<*client.get("会话5")<<std::endl;
}
void add_test(sw::redis::Redis& client)
{
    
    client.set("会话1", "用户1");
    client.set("会话2", "用户2");
    client.set("会话3", "用户3");
    client.set("会话4", "用户4");
    client.set("会话5", "用户5");

    client.del("会话3");
    print(client);
}
void expired_test(sw::redis::Redis& client)
{
    client.set("会话1","用户111",std::chrono::milliseconds(1000));
    print(client);
    std::this_thread::sleep_for(std::chrono::seconds(2));
    print(client);
}
void list_test(sw::redis::Redis& client)
{
    client.rpush("群聊1", "成员1");
    client.rpush("群聊1", "成员2");
    client.rpush("群聊1", "成员3");
    client.rpush("群聊1", "成员4");
    client.rpush("群聊1", "成员5");

    std::vector<std::string> user;
    client.lrange("群聊1",0,-1,std::back_inserter(user));
    for(auto x:user)
    {
        std::cout<<x<<std::endl;
    }
    client.del("群聊1");
}

int main(int argc, char *argv[])
{
    google::ParseCommandLineFlags(&argc, &argv, true);

    sw::redis::ConnectionOptions ops;
    ops.host = FLAGS_ip;
    ops.port = FLAGS_port;
    ops.db = FLAGS_db;
    ops.keep_alive = FLAGS_keep_alive;

    sw::redis::Redis client(ops);

    add_test(client);
    expired_test(client);
    list_test(client);

    return 0;
}