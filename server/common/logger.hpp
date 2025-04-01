#pragma once
#include <iostream>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/async.h>

// mode -- 运行模式 ： true-是发布模式  false-是调试模式
namespace hxy_im
{
    std::shared_ptr<spdlog::logger> global_default_logger;

    void Init_logger(bool mode, const std::string &file, int32_t level)
    {

        if (mode == false)
        {
            // 如果是调试模式 则创建标准输出日志器 输出等级最低
            global_default_logger = spdlog::stdout_color_mt("default-logger");
            global_default_logger->set_level(spdlog::level::level_enum::trace);
            global_default_logger->flush_on(spdlog::level::level_enum::trace);
        }
        else
        {
            // 如果是发布模式 则创建文件输出日志器 输出等级自定
            global_default_logger = spdlog::basic_logger_mt("file-logger", file);
            global_default_logger->set_level((spdlog::level::level_enum)level);
            global_default_logger->flush_on((spdlog::level::level_enum)level);
        }
        global_default_logger->set_pattern("[%n][%H:%M:%S][%-8l][%t]%v");
    }

#define LOG_TRACE(format, ...) hxy_im::global_default_logger->trace(std::string(" {}:{} ") + format, __FILE__, __LINE__, ##__VA_ARGS__);
#define LOG_INFO(format, ...) hxy_im::global_default_logger->info(std::string(" {}:{} ") + format, __FILE__, __LINE__, ##__VA_ARGS__);
#define LOG_DEBUG(format, ...) hxy_im::global_default_logger->debug(std::string(" {}:{} ") + format, __FILE__, __LINE__, ##__VA_ARGS__);
#define LOG_WARN(format, ...) hxy_im::global_default_logger->warn(std::string(" {}:{} ") + format, __FILE__, __LINE__, ##__VA_ARGS__);
#define LOG_ERROR(format, ...) hxy_im::global_default_logger->error(std::string(" {}:{} ") + format, __FILE__, __LINE__, ##__VA_ARGS__);
#define LOG_FATAL(format, ...) hxy_im::global_default_logger->critical(std::string(" {}:{} ") + format, __FILE__, __LINE__, ##__VA_ARGS__);

}