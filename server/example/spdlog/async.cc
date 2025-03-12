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

    //设置异步线程数量
    spdlog::init_thread_pool(3333,2);
    //构建异步日志器
    //auto logger = spdlog::shout_color_mt<spdlog::async_factory>("async-logger"); //工厂默认接口是同步输入 异步需要声明是asyn工厂
    auto logger = spdlog::basic_logger_mt<spdlog::async_factory>("async-logger","./async.log");
    logger->set_pattern("[%n][%Y %m %d][%-8l][%t] %v");
    logger->trace("这是一条测试日志{}","你好");
    logger->debug("这是一条测试日志{}","你好");
    logger->warn("这是一条测试日志{}","你好");
    logger->error("这是一条测试日志{}","你好");
    logger->critical("这是一条测试日志{}","你好");
    std::cout<<"---日志测试完毕---";
    return 0;
}