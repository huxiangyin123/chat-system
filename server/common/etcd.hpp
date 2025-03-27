#pragma once
#include <etcd/Client.hpp>
#include <etcd/KeepAlive.hpp>
#include <etcd/Response.hpp>
#include <etcd/Value.hpp>
#include <etcd/Watcher.hpp>
#include "./logger.hpp"

namespace hxy_im
{

    class Registry
    {
    public:
        using ptr = std::shared_ptr<Registry>;
        // 成员变量构造循序需要和接口顺序保持一致
        Registry(const std::string &host)
            : _client(std::make_shared<etcd::Client>(host)),
              _keep_alive(_client->leasekeepalive(3).get()),
              _lease_id(_keep_alive->Lease())
        {
        }
        bool registry(const std::string &key, const std::string &val)
        {
            // 创建客户端 进行注册服务
            auto resp = _client->put(key, val, _lease_id).get();
            if (resp.is_ok() == false)
            {
                LOG_ERROR("服务注册失败：{}", resp.error_message());
                return false;
            }
            return true;
        }
        ~Registry() { _keep_alive->Cancel(); }

    private:
        std::shared_ptr<etcd::Client> _client;        // etcd类实例
        std::shared_ptr<etcd::KeepAlive> _keep_alive; // 保活对象实例
        int64_t _lease_id;                            // 保活对象id
    };

    class Discovery
    {
    public:
        using notifycallback = std::function<void(std::string, std::string)>;
        using ptr = std::shared_ptr<Discovery>;
        Discovery(const std::string &host,
                  const std::string &basedir,
                  const notifycallback &up_cb,
                  const notifycallback &down_cb)
            : _client(std::make_shared<etcd::Client>(host)),
              _put_cb(up_cb), _del_cb(down_cb)
        {
            etcd::Response resp = _client->ls(basedir).get();
            if (resp.is_ok() == false)
            {
                // 发现失败打印失败原因
                LOG_ERROR("服务注册失败：{}", resp.error_message());
            }
            // 发现成功输出发现数据 -- 获取到的数据不止一个
            for (int i = 0; i < resp.keys().size(); ++i)
            {
                if (_put_cb)
                    _put_cb(resp.key(i), resp.value(i).as_string());
            }
            _watcher = std::make_shared<etcd::Watcher>(*_client.get(), basedir,
                                                       std::bind(&Discovery::_callback, this, std::placeholders::_1),
                                                       true);
        }
        ~Discovery() {}

    private:
        void _callback(const etcd::Response &resp)
        {
            if (resp.is_ok() == false)
            {
                LOG_ERROR("收到到一个错误的事件通知:{}", resp.error_message());
                return;
            }
            for (auto &ev : resp.events())
            {
                if (ev.event_type() == etcd::Event::EventType::PUT)
                {
                    if (_put_cb)
                        _put_cb(ev.kv().key(), ev.kv().as_string());
                    LOG_DEBUG("新增服务:{}-{}", ev.kv().key(), ev.kv().as_string());
                }
                else if (ev.event_type() == etcd::Event::EventType::DELETE_)
                {
                    if (_del_cb)
                        _del_cb(ev.prev_kv().key(), ev.prev_kv().as_string());
                    LOG_DEBUG("下线服务:{}-{}", ev.prev_kv().key(), ev.prev_kv().as_string());
                }
            }
        }

    private:
        notifycallback _put_cb;
        notifycallback _del_cb;
        std::shared_ptr<etcd::Client> _client;   // etcd类实例
        std::shared_ptr<etcd::Watcher> _watcher; // 监听
    };

}