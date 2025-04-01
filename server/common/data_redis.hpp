/*
    服务端redis模块 -- 存储用户在服务端登录的验证，主要有：1.客户端首次登录时在redis上注册信息（uid）
            2.用户在登录时需要进行session验证
            3.保存登录/注册验证码的保活时间
*/
#include<sw/redis++/redis.h>
#include<iostream>

namespace hxy_im
{
    class redisFactory
    {
        public:
            static std::shared_ptr<sw::redis::Redis> create(
                const std::string& host,
                int port,
                int db,
                bool keep_alive
            ){
                sw::redis::ConnectionOptions option;
                option.host = host;
                option.port= port;
                option.db= db;
                option.keep_alive= keep_alive;
                return std::make_shared<sw::redis::Redis>(option);
            }
    };

    class Session
    {
        public:
        using ptr = std::shared_ptr<Session>;
        Session(const std::shared_ptr<sw::redis::Redis>& redis):_redis(redis){}
        void append(const std::string& ssid,const std::string& uid){
            _redis->set(ssid,uid);
        }
        void remove(const std::string& ssid){
            _redis->del(ssid);
        }
        sw::redis::OptionalString uid(const std::string& ssid){
            return _redis->get(ssid);
        }
        private:
            std::shared_ptr<sw::redis::Redis> _redis;
    };
    class Status
    {
        public:
        using ptr = std::shared_ptr<Status>;
        Status(const std::shared_ptr<sw::redis::Redis>& redis):_redis(redis){}
        void append(const std::string& uid){
            _redis->set(uid,"");
        }
        void remove(const std::string& uid){
            _redis->del(uid);
        }
        bool exists(const std::string& uid){
            auto ret = _redis->get(uid);
            if(ret) return true;
            return false;
        }
        private:
            std::shared_ptr<sw::redis::Redis> _redis;
    };
    class Codes
    {
        public:
        using ptr = std::shared_ptr<Codes>;
        Codes(const std::shared_ptr<sw::redis::Redis>& redis):_redis(redis){}
        void append(const std::string& cid,const std::string& code,
            const std::chrono::milliseconds &t = std::chrono::milliseconds(300000)){
                _redis->set(cid,code,t);
        }
        void remove(const std::string& cid){
            _redis->del(cid);
        }
        sw::redis::OptionalString code(const std::string& cid){
            return _redis->get(cid);
        }
        private:
            std::shared_ptr<sw::redis::Redis> _redis;
    };

}