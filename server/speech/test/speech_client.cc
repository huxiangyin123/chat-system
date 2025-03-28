
#include "../../third/include/aip-cpp-sdk/speech.h"
#include "etcd.hpp"
#include "channel.hpp"
#include "speech.pb.h"


#include <gflags/gflags.h>
#include<thread>

//speech_server的测试客户端实现
//1. 进行服务发现--发现speech_server的服务器节点地址信息并实例化的通信信道
//2. 读取语音文件数据
//3. 发起语音识别RPC调用


DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定,默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(base_service,"/service","服务监控根目录");
DEFINE_string(speech_service,"/service/speech_service","服务监控目录");

using func = std::function<void(std::string,std::string)>;


int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);
    
    //1. 先构造rpc信道管理对象
    auto sm = std::make_shared<hxy_im::ServiceManager>();
    sm->delard(FLAGS_speech_service);
    auto put_ch = std::bind(&hxy_im::ServiceManager::OnServiceOnline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&hxy_im::ServiceManager::OnServiceOffline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    //2. 构造服务发现对象
    hxy_im::Discovery::ptr dclient = std::make_shared<hxy_im::Discovery>(FLAGS_etcd_host,FLAGS_base_service,put_ch,del_ch);
    //3. 通过rpc信道管理对象，获得提供echo服务的信道
    hxy_im::ServiceChannel::ChannelPtr channel = sm->choose(FLAGS_speech_service);
    if(!channel){
        std::this_thread::sleep_for(std::chrono::seconds(1));
        return -1;
    }
    //读取语音文件数据
    std::string file_content;
    aip::get_file_content("16k.pcm", &file_content);
    //std::cout << file_content.size() << std::endl;

    //4. 发起echorpc调用
    hxy_im::SpeechService_Stub stub(channel.get());
    //3. 进行rpc调用
    hxy_im::SpeechRecognitionReq req;
    req.set_speech_content(file_content);
    req.set_request_id("11111");

    brpc::Controller* cntl = new brpc::Controller();
    hxy_im::SpeechRecognitionRsp* resp = new hxy_im::SpeechRecognitionRsp();
    stub.SpeechRecognition(cntl,&req,resp,nullptr);
    if(cntl->Failed() == true)
    {
        std::cout<<"rpc调用失败："<<cntl->ErrorText()<<std::endl;
        delete cntl;
        delete resp;
        std::this_thread::sleep_for(std::chrono::seconds(1));
        return -1;
    }
    if(resp->success() == false)
    {
        std::cout<<resp->errmsg()<<std::endl;
        return -1;
    }
    std::cout<<"收到一条响应："<<resp->request_id()<<std::endl;
    std::cout<<"收到一条响应："<<resp->recognition_result()<<std::endl;
    return 0;
}