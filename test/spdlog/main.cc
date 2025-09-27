#include <iostream>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
int main()
{
    //设置全局刷新策略
    //每秒刷新
    spdlog::flush_every(std::chrono::seconds(1));
    //遇到debug以上等级的日志立即刷新
    spdlog::flush_on(spdlog::level::level_enum::debug);
    //设置全局日志输出等级
    spdlog::set_level(spdlog::level::level_enum::debug);

    //创建同步日志
    auto logger = spdlog::stdout_color_mt("default-logger");
    
    return 0;
}