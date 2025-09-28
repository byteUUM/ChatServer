#include <iostream>
#include <spdlog/spdlog.h>
#include <spdlog/async.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <memory>

int main()
{
    //设置全局刷新策略
    //每秒刷新
    spdlog::flush_every(std::chrono::seconds(1));
    
    //遇到debug以上等级的日志立即刷新
    //spdlog::flush_on(spdlog::level::level_enum::debug);
    
    //设置全局日志输出等级
    spdlog::set_level(spdlog::level::level_enum::trace);
    
    //创建同步日志
    auto log1 = spdlog::stdout_color_mt("default-logger");//参数为日志器的名称
    //创建异步日志
    auto log2 = spdlog::stdout_color_mt<spdlog::async_factory>("sync-logger");
    //创建同步日志输出到文件
    auto log3 = spdlog::basic_logger_mt("file-logger","test.log");
    
    //设置日志输出格式
    log1->set_pattern("[%H:%M:%S][%t][%-8l - %v] "); 
    log2->set_pattern("[%H:%M:%S][%t][%-8l - %v] "); 
    log3->set_pattern("[%H:%M:%S][%t][%-8l - %v] "); 

    //日志输出
    log2->trace("我是异步日志");
    log2->debug("hellp {}","log");
    log2->info("hello {}",2+3);

    log1->trace("我是同步日志");
    log1->debug("hellp {}","log");
    log1->info("hello {}",2+3);
    
    log3->trace("我是同步日志输出到文件");
    log3->debug("hellp {}","log");
    log3->info("hello {}",2+3);
    return 0;
}
