#include <websocketpp/config/asio.hpp>
#include <websocketpp/server.hpp>
#include <iostream>
typedef websocketpp::server<websocketpp::config::asio> server_t;
void open_handler(websocketpp::connection_hdl hdl)
{
    std::cout<<"连接成功"<<std::endl;
    return;
}
void close_handler(websocketpp::connection_hdl hdl)
{
    std::cout<<"连接断开"<<std::endl;
    return;
}
void message_handler(server_t* sv, websocketpp::connection_hdl hdl,server_t::message_ptr mp)
{
    std::string body = mp->get_payload();
    std::cout<<"收到消息："<<body<<std::endl;
    std::string message = body+" hello";
    //获取信道
    auto conn = sv->get_con_from_hdl(hdl);
    conn->send(message,websocketpp::frame::opcode::value::text);
    return;
}

int main()
{
    //创建服务器
    server_t server;
    //初始化日志
    server.set_access_channels(websocketpp::log::alevel::none);
    //初始化asio框架
    server.init_asio();
    //设置回调函数
    server.set_open_handler(open_handler);
    server.set_close_handler(close_handler);
    auto mess = std::bind(message_handler,&server,std::placeholders::_1,std::placeholders::_2);
    server.set_message_handler(mess);
    //设置监听
    server.listen(8181);
    //启动监听
    server.start_accept();
    //启动服务器
    server.run();
    return 0;
}