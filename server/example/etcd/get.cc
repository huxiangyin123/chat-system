#include <iostream>
#include <etcd/Client.hpp>
#include <etcd/KeepAlive.hpp>
#include <etcd/Response.hpp>
#include <etcd/Value.hpp>
#include <etcd/Watcher.hpp>
#include <thread>

void watchercallback(const etcd::Response &resp)
{
    if (resp.is_ok() == false)
    {
        std::cout << "收到了一个错误的事件 ： " << resp.error_message() << std::endl;
        return;
    }
    for (auto &ev : resp.events())
    {
        if (ev.event_type() == etcd::Event::EventType::PUT)
        {
            std::cout << "服务 " << ev.kv().key() << "新增主机：" << ev.kv().as_string() << std::endl;
        }
        else if (ev.event_type() == etcd::Event::EventType::DELETE_)
        {
            std::cout << "服务 " << ev.kv().key() << "线下主机 ：" << ev.kv().as_string() << std::endl;
        }
    }
}

int main(int argc, char *argv[])
{
    // 设置服务发现地址
    std::string registery_host = "http://127.0.0.1:2379";
    // 设置服务发现目录
    std::string service_key = "/service/user/";
    // 实例化客户端对象
    etcd::Client etcd(registery_host);
    // 初次先用 ls 获取所有能够提供指定服务的实例信息
    etcd::Response resp = etcd.ls(service_key).get();
    if (resp.is_ok() == false)
    {
        // 发现失败打印失败原因
        std::cout << "service fail source : " << resp.error_code();
        std::cout << " - " << resp.error_message() << std::endl;
        return -1;
    }
    // 发现成功输出发现数据 -- 获取到的数据不止一个
    for (int i = 0; i < resp.keys().size(); ++i)
    {
        std::cout << resp.key(i) << " = " << resp.value(i).as_string() << std::endl;
    }
    // 发现成功后进行检测注册对象上下线情况
    etcd::Watcher watcher(etcd, service_key, watchercallback, true);
    watcher.Wait();
    return 0;
}