#pragma once
#include <iostream>
#include <spdlog/spdlog.h>
#include <spdlog/async.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
std::shared_ptr<spdlog::logger> default_logger;
namespace bite_im
{
    void init_logger(bool mode, std::string file, int32_t level)
    {
        if (mode == false)
        {
            // 调试模式
            default_logger = spdlog::stdout_color_mt("default-logger");
            default_logger->set_level(spdlog::level::trace);
            default_logger->flush_on(spdlog::level::trace);
        }
        else
        {
            // 发布模式
            default_logger = spdlog::basic_logger_mt("default-logger", file);
            default_logger->set_level((spdlog::level::level_enum)level);
            default_logger->flush_on((spdlog::level::level_enum)level);
        }
    }
#define LOG_TRACE(format, ...) default_logger->trace(std::string("[{}:{}]") + format, __FILE__, __LINE__, ##__VA_ARGS__)
#define LOG_DEBUG(format, ...) default_logger->debug(std::string("[{}:{}]") + format, __FILE__, __LINE__, ##__VA_ARGS__)
#define LOG_INFO(format, ...) default_logger->info(std::string("[{}:{}]") + format, __FILE__, __LINE__, ##__VA_ARGS__)
#define LOG_WARN(format, ...) default_logger->warn(std::string("[{}:{}]") + format, __FILE__, __LINE__, ##__VA_ARGS__)
#define LOG_ERR(format, ...) default_logger->error(std::string("[{}:{}]") + format, __FILE__, __LINE__, ##__VA_ARGS__)
}