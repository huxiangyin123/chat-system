#include <gflags/gflags.h>
#include<thread>
#include "../common/etcd.hpp"
#include"../common/channel.hpp"
#include"./main.pb.h"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(base_service,"/service","服务监控根目录");
DEFINE_string(call_service,"/service/echo","服务监控目录");

using func = std::function<void(std::string,std::string)>;


int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);
    
    //1. 先构造rpc信道管理对象
    auto sm = std::make_shared<ServiceManager>();
    sm->delard(FLAGS_call_service);
    auto put_ch = std::bind(&ServiceManager::OnServiceOnline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&ServiceManager::OnServiceOffline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    //2. 构造服务发现对象
    Discovery::ptr dclient = std::make_shared<Discovery>(FLAGS_etcd_host,FLAGS_base_service,put_ch,del_ch);
    //3. 通过rpc信道管理对象，获得提供echo服务的信道
    while(1)
    {
        ServiceChannel::ChannelPtr channel = sm->choose(FLAGS_call_service);
        if(!channel){
            std::this_thread::sleep_for(std::chrono::seconds(1));
            //return -1;
            continue;
        }
        //4. 发起echorpc调用
        example::EchoService_Stub stub(channel.get());
        //3. 进行rpc调用
        example::EchoRequest req;
        req.set_message("你好~世界~");
    
        brpc::Controller* cntl = new brpc::Controller();
        example::EchoResponse* resp = new example::EchoResponse();
        stub.Echo(cntl,&req,resp,nullptr);
        if(cntl->Failed() == true)
        {
            std::cout<<"rpc调用失败："<<cntl->ErrorText()<<std::endl;
            delete cntl;
            delete resp;
            continue;
        }
        std::cout<<"收到一条响应："<<resp->message()<<std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return 0;
}
