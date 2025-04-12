#pragma once
#include <ev.h>
#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <openssl/ssl.h>
#include <openssl/opensslv.h>
#include <memory>
#include <iostream>
#include <functional>
#include "logger.hpp"

namespace hxy_im
{
    class MQClient
    {
    public:
        using ptr = std::shared_ptr<MQClient>;
        using MessageCallback = std::function<void(const char *, size_t)>;
        MQClient(const std::string &user,
                 const std::string &passwd,
                 const std::string &host_port)
        {
            // 1. 实例化底层网络通讯框架的I/O事件监控句柄
            _loop = EV_DEFAULT;
            // 2. 实例化libEvHandler句柄 -- 将AMQP框架跟事件绑定起来
            _handler = std::make_unique<AMQP::LibEvHandler>(_loop);
            LOG_DEBUG("_handler : {}",(size_t)_handler.get());
            // 3. 实例化连接对象
            std::string url = "amqp://" + user + ":" + passwd + "@" + host_port + '/';
            AMQP::Address address(url);
            _connection = std::make_unique<AMQP::TcpConnection>(_handler.get(), address);
            LOG_DEBUG("url : {}",url);
            LOG_DEBUG("_connection : {}",(size_t)_connection.get());
            // 4. 实例化信道对象
            _channel = std::make_unique<AMQP::TcpChannel>(_connection.get());
            LOG_DEBUG("_channel : {}",(size_t)_channel.get());

            // ev_run会阻塞线程进行循环等待信道，因此需要创建一个线程来单独等待处理
            _loop_thread = std::thread([this](){ ev_run(_loop, 0); });
        }
        ~MQClient()
        {
            // ev_run等待是一个异步等待，需要异步唤醒ev再进行回收线程
            ev_async_init(&_async_watcher, watcher_callback);
            ev_async_start(_loop, &_async_watcher);
            ev_async_send(_loop, &_async_watcher);
            _loop_thread.join();
            _loop = nullptr;
        }
        void declareComponents(const std::string &exchange_name,
                               const std::string &queue_name,
                               const std::string &routing_key = "routing-key",
                               AMQP::ExchangeType echange_type = AMQP::ExchangeType::direct)
        {
            // 5. 声明交换机
            _channel->declareExchange(exchange_name, echange_type)
                .onError([exchange_name](const char *message)
                         { LOG_ERROR("声明 {} 交换机失败:{}", exchange_name, message); exit(0);})
                .onSuccess([exchange_name]()
                           { LOG_DEBUG("声明交换机 {} 成功", exchange_name); });
            // 6. 声明队列
            _channel->declareQueue(queue_name)
                .onError([queue_name](const char *message)
                         { LOG_ERROR("声明 {} 队列失败:{}", queue_name, message);})
                .onSuccess([queue_name]()
                           { LOG_DEBUG("声明队列 {} 成功", queue_name); });
            // 7. 针对队列和交换机进行绑定
            _channel->bindQueue(exchange_name, queue_name, routing_key)
                .onError([exchange_name, queue_name](const char *message)
                         { LOG_ERROR("绑定{} - {} 失败:{}", exchange_name, queue_name, message);})
                .onSuccess([exchange_name, queue_name]()
                           { LOG_DEBUG("绑定{} - {}成功", exchange_name, queue_name); });
        }
        bool publish(const std::string &exchange_name,
                     const std::string &message,
                     const std::string &routing_key = "routing-key")
        {
            LOG_DEBUG("发布消息：{} ： {}",exchange_name,routing_key);
            _channel->onError([](const char* msg) {
                LOG_ERROR("发布失败: {}", msg);
            });
            auto ret = _channel->publish(exchange_name, routing_key, message);
            if (ret == false)
            {
                LOG_ERROR("exchage: {} - routing : {}发布消息失败", exchange_name, routing_key);
                return false;
            }
            return true;
        }
        void consume(const std::string &queue_name, const MessageCallback &cb)
        {
            // 7. 订阅队列消息
            _channel->consume(queue_name, "consume-tag")
            .onReceived([this, cb](const AMQP::Message &message, uint64_t deliveryTag, bool redelivered)
            {
                cb(message.body(),message.bodySize());
                _channel->ack(deliveryTag); 
            })
            .onError([queue_name](const char *message)
            {
                LOG_ERROR("queue: {} 订阅消息失败:{}",queue_name,message);
                exit(0); 
            });
        }

    private:
        static void watcher_callback(struct ev_loop *loop, ev_async *watcher, int32_t revents)
        {
            ev_break(loop, EVBREAK_ALL);
        }

    private:
        struct ev_async _async_watcher;
        struct ev_loop *_loop;
        std::unique_ptr<AMQP::LibEvHandler> _handler;
        std::unique_ptr<AMQP::TcpConnection> _connection;
        std::unique_ptr<AMQP::TcpChannel> _channel;
        std::thread _loop_thread;
    };
}