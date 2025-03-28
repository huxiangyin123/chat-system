#pragma once

#include <brpc/channel.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include "./logger.hpp"

namespace hxy_im
{
    // 单个信道的管理类
    class ServiceChannel
    {
    public:
        using ChannelPtr = std::shared_ptr<brpc::Channel>;
        using ptr = std::shared_ptr<ServiceChannel>;
        ServiceChannel(const std::string &name)
            : _server_name(name), _index(0)
        {
        }
        ~ServiceChannel() {}
        // 增加信道
        void append(const std::string &host)
        {
            auto channel = std::make_shared<brpc::Channel>();
            brpc::ChannelOptions options;
            options.connect_timeout_ms = -1; // 连接等待超时时间，-1表示一直等待
            options.timeout_ms = -1;         // rpc请求等待超时时间
            options.max_retry = 3;           // 最大重试次数
            options.protocol = "baidu_std";  // 设置信道协议 默认为baidu_std
            int ret = channel->Init(host.c_str(), &options);
            if (ret == -1)
            {
                LOG_ERROR("初始话{}-{}失败", _server_name, host);
                return;
            }
            std::unique_lock<std::mutex> mtx(_mutex);
            _channels.push_back(channel);                 // 插入对应信道
            _hosts.insert(std::make_pair(host, channel)); // 建立节点与信道的映射关系
        }
        void remove(const std::string &host)
        {
            std::unique_lock<std::mutex> mtx(_mutex);
            auto it = _hosts.find(host);
            if (it == _hosts.end())
            {
                LOG_WARN("{}-{}节点删除信道时,没有找到信道信息", _server_name, host);
                return;
            }
            for (auto vit = _channels.begin(); vit != _channels.end(); ++vit)
            {
                if ((*vit) == it->second)
                {
                    _channels.erase(vit);
                    break;
                }
            }
            _hosts.erase(host);
        }
        // 采用RR轮询进行负载均衡返回信道
        ChannelPtr choose()
        {
            std::unique_lock<std::mutex> mtx(_mutex);
            if (_channels.size() == 0)
            {
                LOG_ERROR("当前不存在信道");
                return ChannelPtr();
            }
            uint32_t idx = _index++ % _channels.size();
            return _channels[idx];
        }

    private:
        std::mutex _mutex;
        uint32_t _index;                                    // 服务集合的下标
        std::string _server_name;                           // 服务名称
        std::vector<ChannelPtr> _channels;                  // 对于服务信道的集合
        std::unordered_map<std::string, ChannelPtr> _hosts; // 主机地址与信道的映射关系
    };

    // 总体服务信道管理类
    class ServiceManager
    {
    public:
        using ptr = std::shared_ptr<ServiceManager>;
        ServiceManager() {}
        // 获取指定服务的节点值
        ServiceChannel::ChannelPtr choose(const std::string &Service_name)
        {
            std::unique_lock<std::mutex> mtx(_mutex);
            auto it = _services.find(Service_name);
            if (it == _services.end())
            {
                LOG_ERROR("当前{}不存在服务信道", Service_name);
                return ServiceChannel::ChannelPtr();
            }
            // 找到信道调用单信道管理的RR轮询
            return it->second->choose();
        }
        // 声明需要关心服务的上下线，不关心就不管理
        void delard(const std::string &Service_name)
        {
            std::unique_lock<std::mutex> mtx(_mutex);
            _follow_services.insert(Service_name);
        }
        // 服务上线的回调函数，从服务信道中，添加指定节点
        void OnServiceOnline(const std::string &instance_name, const std::string &host)
        {
            std::string Service_name = GetServerName(instance_name);
            ServiceChannel::ptr service;
            { // 限定互斥锁的生命周期
                std::unique_lock<std::mutex> mtx(_mutex);
                auto it = _follow_services.find(Service_name); // 先查找是否有我要关注的主机
                if (it == _follow_services.end())
                {
                    LOG_DEBUG("当前{}-{}不是需要关心的服务", Service_name, host);
                    return;
                }
                // 先获取管理对象，有则添加，没有则创建
                auto sit = _services.find(Service_name);
                if (sit == _services.end())
                {
                    service = std::make_shared<ServiceChannel>(Service_name);
                    _services.insert(std::make_pair(Service_name, service));
                }
                else
                {
                    service = sit->second;
                }
            }
            if (!service)
            {
                LOG_ERROR("新增{}服务管理节点失败", Service_name);
                return;
            }
            service->append(host);
            LOG_DEBUG("{}-{}服务节点上线,新增节点管理", Service_name, host);
        }
        // 服务下线的回调函数,从服务信道中，删除指定节点
        void OnServiceOffline(const std::string &instance_name, const std::string &host)
        {
            std::string Service_name = GetServerName(instance_name);
            ServiceChannel::ptr service;
            { // 限定互斥锁的生命周期
                std::unique_lock<std::mutex> mtx(_mutex);
                auto it = _follow_services.find(Service_name); // 先查找是否有我要关注的主机
                if (it == _follow_services.end())
                {
                    LOG_DEBUG("当前{}-{}不是需要关心的服务", Service_name, host);
                    return;
                }
                // 查找当前服务管理中有没有对应的服务，有则调用对应服务的remove删除
                auto sit = _services.find(Service_name);
                if (sit == _services.end())
                {
                    LOG_ERROR("需要删除的{}-{}不存在", Service_name, host);
                    return;
                }
                else
                {
                    service = sit->second;
                }
            }
            service->remove(host);
            LOG_DEBUG("{}-{}服务节点下线,删除节点管理", Service_name, host);
        }

    private:
        std::string GetServerName(const std::string &name)
        {
            auto pos = name.find_last_of('/');
            if (pos == std::string::npos)
            {
                return name;
            }
            return name.substr(0, pos);
        }

    private:
        std::mutex _mutex;
        std::unordered_set<std::string> _follow_services;
        std::unordered_map<std::string, ServiceChannel::ptr> _services;
    };
}