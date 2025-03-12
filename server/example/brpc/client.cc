

#include<brpc/channel.h>
#include<thread>
#include"./main.pb.h"

void callback(brpc::Controller* cntl,::example::EchoResponse* resp)
{
    //使用智能指针管理
    std::unique_ptr<brpc::Controller> cntl_ptr(cntl);
    std::unique_ptr<example::EchoResponse> resp_ptr(resp);
    if(cntl->Failed() == true)
    {
        std::cout<<"函数回调失败："<<cntl->ErrorText()<<std::endl;
        return;
    }
    std::cout<<"收到一条响应："<<resp->message()<<std::endl;
}

int main(int argc,char*argv[])
{
    //1. 构造channel信道，连接服务器
    brpc::ChannelOptions options;
    options.connect_timeout_ms = -1; // 连接等待超时时间，-1表示一直等待
    options.timeout_ms = -1; //rpc请求等待超时时间
    options.max_retry = 3; //最大重试次数
    options.protocol = "baidu_std"; // 设置信道协议 默认为baidu_std
    brpc::Channel channel;
    int ret = channel.Init("127.0.0.1:8080",&options);
    if(ret == -1)
    {
        std::cout<<"信道初始化失败!\n";
        return -1;
    }
    //2. 构造echoserver_stub对象，用于进行rpc调用
    example::EchoService_Stub stub(&channel);
    //3. 进行rpc调用
    example::EchoRequest req;
    req.set_message("客户端给你发了一条信息");

    brpc::Controller* cntl = new brpc::Controller();
    example::EchoResponse* resp = new example::EchoResponse();
    //stub.Echo(cntl,&req,resp,nullptr);
    // if(cntl->Failed() == true)
    // {
    //     std::cout<<"rpc调用失败："<<cntl->ErrorText()<<std::endl;
    //     return -1;
    // }
    // delete cntl;
    // delete resp;
    // std::cout<<"收到一条响应："<<resp->message()<<std::endl;
    auto clusure = google::protobuf::NewCallback(callback,cntl,resp);
    stub.Echo(cntl,&req,resp,clusure);  //异步调用
    std::cout<<"----异步调用结束-----"<<std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(3));
    return 0;
}