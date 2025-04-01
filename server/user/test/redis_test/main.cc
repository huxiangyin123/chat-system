#include"../../../common/data_redis.hpp"
#include<gflags/gflags.h>
#include<iostream>
#include<thread>

DEFINE_string(host,"127.0.0.1","这是服务端的监听ip地址，格式为127.0.0.1");
DEFINE_uint32(port,6379,"这是服务端的端口，默认为8080");
DEFINE_uint32(db,0,"这是服务端的端口，默认为8080");
DEFINE_bool(keep_alive,true,"这是服务端的端口，默认为8080");

void session_test(const std::shared_ptr<sw::redis::Redis>& redis)
{
    hxy_im::Session sse(redis);
    sse.append("会话ID1","用户ID1");
    sse.append("会话ID2","用户ID2");
    sse.append("会话ID3","用户ID3");
    sse.append("会话ID4","用户ID4");
    sse.append("会话ID5","用户ID5");

    sse.remove("会话ID3");

    auto ret1 = sse.uid("会话ID1");
    if(ret1) std::cout<<*ret1<<std::endl;

    auto ret2 = sse.uid("会话ID2");
    if(ret2) std::cout<<*ret2<<std::endl;

    auto ret3 = sse.uid("会话ID3");
    if(ret3) std::cout<<*ret3<<std::endl;

    auto ret4 = sse.uid("会话ID4");
    if(ret4) std::cout<<*ret4<<std::endl;

    auto ret5 = sse.uid("会话ID5");
    if(ret5) std::cout<<*ret5<<std::endl;
}

void status_test(const std::shared_ptr<sw::redis::Redis>& redis)
{
    hxy_im::Status st(redis);
    st.append("用户ID1");
    st.append("用户ID2");
    st.append("用户ID3");
    st.append("用户ID4");
    st.append("用户ID5");

    st.remove("用户ID3");

    if(st.exists("用户ID1")) std::cout<<"用户ID1存在"<<std::endl;
    if(st.exists("用户ID2")) std::cout<<"用户ID2存在"<<std::endl;
    if(st.exists("用户ID3")) std::cout<<"用户ID3存在"<<std::endl;
    if(st.exists("用户ID4")) std::cout<<"用户ID4存在"<<std::endl;
    if(st.exists("用户ID5")) std::cout<<"用户ID5存在"<<std::endl;
}

void codes_test(const std::shared_ptr<sw::redis::Redis>& redis)
{
    hxy_im::Codes cd(redis);
    cd.append("验证码ID1","验证码1");
    cd.append("验证码ID2","验证码2");
    cd.append("验证码ID3","验证码3");
    cd.append("验证码ID4","验证码4");
    cd.append("验证码ID5","验证码5");

    cd.remove("验证码ID3");

    std::this_thread::sleep_for(std::chrono::seconds(1));
    auto ret1 = cd.code("验证码ID1");
    if(ret1) std::cout<<*ret1<<std::endl;

    std::this_thread::sleep_for(std::chrono::seconds(1));
    auto ret2 = cd.code("验证码ID2");
    if(ret2) std::cout<<*ret2<<std::endl;

    std::this_thread::sleep_for(std::chrono::seconds(1));
    auto ret3 = cd.code("验证码ID3");
    if(ret3) std::cout<<*ret3<<std::endl;

    auto ret4 = cd.code("验证码ID4");
    if(ret4) std::cout<<*ret4<<std::endl;

    auto ret5 = cd.code("验证码ID5");
    if(ret5) std::cout<<*ret5<<std::endl;
}


int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::redisFactory factory;
    auto redis = factory.create(FLAGS_host,FLAGS_port,FLAGS_db,FLAGS_keep_alive);
    session_test(redis);
    //status_test(redis);
    //codes_test(redis);
    return 0;
}