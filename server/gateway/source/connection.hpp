#pragma once
#include<websocketpp/config/asio_no_tls.hpp>
#include<websocketpp/server.hpp>
#include"logger.hpp"


namespace hxy_im
{
typedef websocketpp::server<websocketpp::config::asio> server_t; 

using websocketpp::lib::placeholders::_1;

    class Connection
    {
    public:
        using ptr = std::shared_ptr<Connection>;
        struct Client
        {
            Client(const std::string u,const std::string s):uid(u),ssid(s){}
            std::string uid;
            std::string ssid;
        };
        Connection(){}
        void insert(const server_t::connection_ptr& conn_ptr,
            const std::string &uid,const std::string &ssid)
        {
            std::unique_lock<std::mutex> lock(_mtx);
            _user_connections.insert(std::make_pair(uid,conn_ptr));
            _conn_client.insert(std::make_pair(conn_ptr,Client(uid,ssid)));
            LOG_DEBUG("新增长连接用户信息：{} - {} - {}",(size_t)conn_ptr.get(),uid,ssid);
        }
        server_t::connection_ptr connection(const std::string& uid)
        {
            std::unique_lock<std::mutex> lock(_mtx);
            auto it = _user_connections.find(uid);
            if(it == _user_connections.end())
            {
                LOG_ERROR("未找到客户端 {} 的长连接",uid);
                return server_t::connection_ptr();
            }
            LOG_DEBUG("找到客户端 {} 的长连接",uid);
            return it->second;
        }
        bool client(const server_t::connection_ptr& conn_ptr,std::string& uid,std::string& ssid)
        {
            std::unique_lock<std::mutex> lock(_mtx);
            auto it = _conn_client.find(conn_ptr);
            if(it == _conn_client.end())
            {
                LOG_ERROR("未找到长连接 {} 对应的客户端",(size_t)conn_ptr.get());
                return false;
            }
            uid = it->second.uid;
            ssid = it->second.ssid;
            LOG_DEBUG("找到长连接 {} 对应的客户端",(size_t)conn_ptr.get());
            return true;
        }
        void remove(const server_t::connection_ptr& conn_ptr)
        {
            std::unique_lock<std::mutex> lock(_mtx);
            auto it = _conn_client.find(conn_ptr);
            if(it == _conn_client.end())
            {
                LOG_ERROR("未找到长连接 {} 对应的客户端",(size_t)conn_ptr.get());
                return;
            }
            _conn_client.erase(it);
            _user_connections.erase(it->second.uid);
            LOG_DEBUG("移除对应长连接客户端成功");
            return;
        }
    private:
        std::mutex _mtx;
        std::unordered_map<std::string,server_t::connection_ptr> _user_connections;   //user_id和长连接建立的映射对象
        std::unordered_map<server_t::connection_ptr,Client> _conn_client;  //长连接和客户端建立的映射关系
    };
}
