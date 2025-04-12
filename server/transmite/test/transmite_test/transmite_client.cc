#include "etcd.hpp"
#include "channel.hpp"
#include "util.hpp"
#include <gflags/gflags.h>
#include <gtest/gtest.h>
#include <thread>
#include "transmite.pb.h"



/*
    用户管理子服务：
        1. 测试用户注册 -- 用户名密码注册和手机号注册
        2. 测试用户用户名密码登录和手机号登录
        3. 测试获取单用户信息和批量获取多用户信息
        4. 测试修改用户个性签名，头像和手机号
*/


DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定,默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(base_service,"/service","服务监控根目录");
DEFINE_string(transmite_service,"/service/transmite_service","服务监控目录");

std::shared_ptr<hxy_im::ServiceManager> sm;

void string_message(const std::string& uid,const std::string& ssid,const std::string& content)
{
    auto channel = sm->choose(FLAGS_transmite_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::MsgTransmitService_Stub stub(channel.get());
    hxy_im::NewMessageReq req;
    hxy_im::GetTransmitTargetRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);
    req.set_chat_session_id(ssid);
    req.mutable_message()->set_message_type(hxy_im::MessageType::STRING);
    req.mutable_message()->mutable_string_message()->set_content(content);
    brpc::Controller cntl;
    stub.GetTransmitTarget(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}
void image_message(const std::string& uid,const std::string& ssid,const std::string& content)
{
    auto channel = sm->choose(FLAGS_transmite_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::MsgTransmitService_Stub stub(channel.get());
    hxy_im::NewMessageReq req;
    hxy_im::GetTransmitTargetRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);
    req.set_chat_session_id(ssid);
    req.mutable_message()->set_message_type(hxy_im::MessageType::IMAGE);
    req.mutable_message()->mutable_image_message()->set_image_content(content);
    brpc::Controller cntl;
    stub.GetTransmitTarget(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}

void file_message(const std::string& uid,const std::string& ssid,
        const std::string& file_name ,const std::string& content)
{
    auto channel = sm->choose(FLAGS_transmite_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::MsgTransmitService_Stub stub(channel.get());
    hxy_im::NewMessageReq req;
    hxy_im::GetTransmitTargetRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);
    req.set_chat_session_id(ssid);
    req.mutable_message()->set_message_type(hxy_im::MessageType::FILE);
    req.mutable_message()->mutable_file_message()->set_file_name(file_name);
    req.mutable_message()->mutable_file_message()->set_file_size(content.size());
    req.mutable_message()->mutable_file_message()->set_file_contents(content);
    brpc::Controller cntl;
    stub.GetTransmitTarget(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}
void speech_message(const std::string& uid,const std::string& ssid,const std::string& content)
{
    auto channel = sm->choose(FLAGS_transmite_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::MsgTransmitService_Stub stub(channel.get());
    hxy_im::NewMessageReq req;
    hxy_im::GetTransmitTargetRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);
    req.set_chat_session_id(ssid);
    req.mutable_message()->set_message_type(hxy_im::MessageType::SPEECH);
    req.mutable_message()->mutable_speech_message()->set_file_contents(content);
    brpc::Controller cntl;
    stub.GetTransmitTarget(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //1. 先构造rpc信道管理对象
    sm = std::make_shared<hxy_im::ServiceManager>();
    sm->delard(FLAGS_transmite_service);
    auto put_ch = std::bind(&hxy_im::ServiceManager::OnServiceOnline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&hxy_im::ServiceManager::OnServiceOffline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    //2. 构造服务发现对象
    hxy_im::Discovery::ptr dclient = std::make_shared<hxy_im::Discovery>(FLAGS_etcd_host,FLAGS_base_service,put_ch,del_ch);
    
    
    // string_message("7bf1-0bd31e62-0001","会话ID2","乔治,你今天吃饭了吗？");
    // string_message("0dd7-c3facec0-0002","会话ID3","佩奇,我今天吃了盖浇饭！");
    // image_message("0dd7-c3facec0-0002","会话ID3","乔治发了一个盖浇饭照片");
    // speech_message("7bf1-0bd31e62-0001","会话ID2","佩奇发了猪叫语音");
    file_message("f4be-39269ce1-0003","2102-e7681db7-0000","幼稚园活动文件.word","明天动物幼稚园会举行活动~~~");

    // std::cout<<"message.message_id:"<<rsp.message().message_id()<<std::endl;
    // std::cout<<"message.chat_session_id:"<<rsp.message().chat_session_id()<<std::endl;
    // std::cout<<"message.timestamp:"<<rsp.message().timestamp()<<std::endl;
    // std::cout<<"message.sender.user_id:"<<rsp.message().sender().user_id()<<std::endl;
    // std::cout<<"message.sender.nickname:"<<rsp.message().sender().nickname()<<std::endl;
    // std::cout<<"message.sender.description:"<<rsp.message().sender().description()<<std::endl;
    // std::cout<<"message.sender.phone:"<<rsp.message().sender().phone()<<std::endl;
    // std::cout<<"message.sender.avatar:"<<rsp.message().sender().avatar()<<std::endl;
    // std::cout<<"message.message:"<<rsp.message().message().string_message().content()<<std::endl;

    // for(int i = 0;i<rsp.target_id_list_size();i++)
    // {
    //     std::cout<<"message.target_id_list:"<<rsp.target_id_list(i)<<std::endl;
    // }
    

    return 0;
}