#include <gflags/gflags.h>
#include <iostream>
DEFINE_string(ip,"127.0.0.1","ip地址，格式：127.0.0.1");
DEFINE_int32(port,7272,"端口号，格式：7272");
DEFINE_bool(debug_enable,true,"是否开启调试模式，格式：true/false");

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);

    //在gflags内部会把传入的name定义为FLAGS_name格式的全局变量
    std::cout<<FLAGS_ip<<std::endl;
    std::cout<<FLAGS_port<<std::endl;
    std::cout<<FLAGS_debug_enable<<std::endl;
    return 0;
}