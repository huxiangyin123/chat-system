#include<iostream>
#include<spdlog/spdlog.h>
#include<spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/async.h>

int main()
{
    //设置日志全局配置
    //设置全局刷新等级
    spdlog::set_level(spdlog::level::level_enum::debug);
    //设置全局每隔几秒刷新
    spdlog::flush_every(std::chrono::seconds(1));
    //设置全局特定等级直接刷新
    spdlog::flush_on(spdlog::level::level_enum::debug);

    //构建同步日志器
    auto logger = spdlog::stdout_color_mt("default-logger",spdlog::color_mode::never);
    logger->set_pattern("[%n][%Y %m %d][%-8l][%t] %v");
    logger->trace("这是一条测试日志{}","你好");
    logger->debug("这是一条测试日志{}","你好");
    logger->warn("这是一条测试日志{}","你好");
    logger->error("这是一条测试日志{}","你好");
    logger->critical("这是一条测试日志{}","你好");
    std::cout<<"---日志测试完毕---";
    return 0;
}