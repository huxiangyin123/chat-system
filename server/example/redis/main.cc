#include<sw/redis++/redis.h>
#include<gflags/gflags.h>
#include<iostream>
#include<thread>

DEFINE_string(host,"127.0.0.1","这是服务端的监听ip地址，格式为127.0.0.1");
DEFINE_uint32(port,6379,"这是服务端的端口，默认为8080");
DEFINE_uint32(db,0,"这是服务端的端口，默认为8080");
DEFINE_bool(keep_alive,true,"这是服务端的端口，默认为8080");

void add(sw::redis::Redis& redis)
{
    redis.set("用户ID1","会话ID1");
    redis.set("用户ID2","会话ID2");
    redis.set("用户ID3","会话ID3");
    redis.set("用户ID4","会话ID4");
    redis.set("用户ID5","会话ID5");
}
void get(sw::redis::Redis& redis)
{
    auto ret1 = redis.get("用户ID1");
    if(ret1) std::cout<<*ret1<<std::endl;
    auto ret2 = redis.get("用户ID2");
    if(ret2) std::cout<<*ret2<<std::endl;
    auto ret3 = redis.get("用户ID3");
    if(ret3) std::cout<<*ret3<<std::endl;
    auto ret4 = redis.get("用户ID4");
    if(ret4) std::cout<<*ret4<<std::endl;
    auto ret5 = redis.get("用户ID5");
    if(ret5) std::cout<<*ret5<<std::endl;

}
void del(sw::redis::Redis& redis)
{
    redis.del("用户ID5");
}
void expired_test(sw::redis::Redis& redis)
{
    redis.set("用户ID3","会话ID333333",std::chrono::seconds(3));
}
void push_test(sw::redis::Redis& redis)
{
    redis.rpush("群聊会话1","成员1");
    redis.rpush("群聊会话1","成员2");
    redis.rpush("群聊会话1","成员3");
    redis.rpush("群聊会话1","成员4");
    redis.rpush("群聊会话1","成员5");

    redis.rpush("群聊会话2","成员1");
    redis.rpush("群聊会话2","成员2");
    redis.rpush("群聊会话2","成员3");
    redis.rpush("群聊会话2","成员4");
    redis.rpush("群聊会话2","成员5");

    std::vector<std::string> ret;
    redis.lrange("群聊会话1",0,-1,std::back_inserter(ret));
    for(auto r : ret)
    {
        std::cout<<r<<std::endl;
    }
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);

    sw::redis::ConnectionOptions option;
    option.host = FLAGS_host;
    option.port= FLAGS_port;
    option.db= FLAGS_db;
    option.keep_alive= FLAGS_keep_alive;
    sw::redis::Redis redis(option);
    
    std::cout<<"-------set--------"<<std::endl;
    add(redis);
    get(redis);
    std::cout<<"-------set expired--------"<<std::endl;
    expired_test(redis);
    get(redis);
    std::this_thread::sleep_for(std::chrono::seconds(3));
    std::cout<<"-------del-------"<<std::endl;
    del(redis);
    get(redis);
    std::cout<<"-------push--------"<<std::endl;
    push_test(redis);

    return 0;
}