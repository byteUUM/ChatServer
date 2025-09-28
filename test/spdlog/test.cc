#include "logger.hpp"
#include <gflags/gflags.h>
DEFINE_bool(mode,false,"程序的运行模式：false--debug模式(默认模式，true--发布模式");
DEFINE_string(file,"","在发布模式下日志的输出文件");
DEFINE_int32(level,0,"在发布模式下的日志输出等级");
int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);
    LOG_TRACE("hello");
    LOG_DEBUG("hello {}","linux");
    LOG_INFO("hello info");
    LOG_WARN("hello warn");
    LOG_ERR("hello err");
    return 0;
}