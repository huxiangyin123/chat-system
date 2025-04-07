#include "etcd.hpp"
#include "channel.hpp"
#include "util.hpp"
#include <gflags/gflags.h>
#include <gtest/gtest.h>
#include <thread>
#include "base.pb.h"
#include "user.pb.h"
#include "message.pb.h"
#include <boost/date_time/posix_time/posix_time.hpp>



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
DEFINE_string(message_service,"/service/message_service","服务监控目录");

std::shared_ptr<hxy_im::ServiceManager> sm;


void get_range_message(const std::string& ssid,
                const boost::posix_time::ptime stime,
                const boost::posix_time::ptime etime)
{
    auto channel = sm->choose(FLAGS_message_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::MsgStorageService_Stub stub(channel.get());
    hxy_im::GetHistoryMsgReq req;
    hxy_im::GetHistoryMsgRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_chat_session_id(ssid);
    req.set_start_time(boost::posix_time::to_time_t(stime));
    req.set_over_time(boost::posix_time::to_time_t(etime));

    brpc::Controller cntl;
    stub.GetHistoryMsg(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for (int i = 0; i < rsp.msg_list_size(); i++) {
        std::cout << "-----------------------获取区间消息--------------------------\n";
        auto msg = rsp.msg_list(i);
        std::cout << msg.message_id() << std::endl;
        std::cout << msg.chat_session_id() << std::endl;
        std::cout << boost::posix_time::to_simple_string(boost::posix_time::from_time_t(msg.timestamp())) << std::endl;
        std::cout << msg.sender().user_id() << std::endl;
        std::cout << msg.sender().nickname() << std::endl;
        std::cout << msg.sender().avatar() << std::endl;
        if (msg.message().message_type() == hxy_im::MessageType::STRING) {
            std::cout << "文本消息：" << msg.message().string_message().content() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::IMAGE) {
            std::cout << "图片消息：" << msg.message().image_message().image_content() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::FILE) {
            std::cout << "文件消息：" << msg.message().file_message().file_contents() << std::endl;
            std::cout << "文件名称：" << msg.message().file_message().file_name() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::SPEECH) {
            std::cout << "语音消息：" << msg.message().speech_message().file_contents() << std::endl;
        }else {
            std::cout << "类型错误！！\n";
        }
    }
}


void get_recent_message(const std::string& ssid,int count)
{
    auto channel = sm->choose(FLAGS_message_service);
    if (!channel) {
    std::cout << "获取通信信道失败！" << std::endl;
    return;
    }
    hxy_im::MsgStorageService_Stub stub(channel.get());
    hxy_im::GetRecentMsgReq req;
    hxy_im::GetRecentMsgRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_chat_session_id(ssid);
    req.set_msg_count(count);

    brpc::Controller cntl;
    stub.GetRecentMsg(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for (int i = 0; i < rsp.msg_list_size(); i++) {
        std::cout << "-----------------------获得最近消息--------------------------\n";
        auto msg = rsp.msg_list(i);
        std::cout << msg.message_id() << std::endl;
        std::cout << msg.chat_session_id() << std::endl;
        std::cout << boost::posix_time::to_simple_string(boost::posix_time::from_time_t(msg.timestamp())) << std::endl;
        std::cout << msg.sender().user_id() << std::endl;
        std::cout << msg.sender().nickname() << std::endl;
        std::cout << msg.sender().avatar() << std::endl;
        if (msg.message().message_type() == hxy_im::MessageType::STRING) {
        std::cout << "文本消息：" << msg.message().string_message().content() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::IMAGE) {
        std::cout << "图片消息：" << msg.message().image_message().image_content() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::FILE) {
        std::cout << "文件消息：" << msg.message().file_message().file_contents() << std::endl;
        std::cout << "文件名称：" << msg.message().file_message().file_name() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::SPEECH) {
        std::cout << "语音消息：" << msg.message().speech_message().file_contents() << std::endl;
        }else {
        std::cout << "类型错误！！\n";
        }
    }
}

void get_search_message(const std::string& ssid,const std::string& key)
{
    auto channel = sm->choose(FLAGS_message_service);
    if (!channel) {
    std::cout << "获取通信信道失败！" << std::endl;
    return;
    }
    hxy_im::MsgStorageService_Stub stub(channel.get());
    hxy_im::MsgSearchReq req;
    hxy_im::MsgSearchRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_chat_session_id(ssid);
    req.set_search_key(key);

    brpc::Controller cntl;
    stub.MsgSearch(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for (int i = 0; i < rsp.msg_list_size(); i++) {
        std::cout << "-----------------------关键字搜索--------------------------\n";
        auto msg = rsp.msg_list(i);
        std::cout << msg.message_id() << std::endl;
        std::cout << msg.chat_session_id() << std::endl;
        std::cout << boost::posix_time::to_simple_string(boost::posix_time::from_time_t(msg.timestamp())) << std::endl;
        std::cout << msg.sender().user_id() << std::endl;
        std::cout << msg.sender().nickname() << std::endl;
        std::cout << msg.sender().avatar() << std::endl;
        if (msg.message().message_type() == hxy_im::MessageType::STRING) {
        std::cout << "文本消息：" << msg.message().string_message().content() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::IMAGE) {
        std::cout << "图片消息：" << msg.message().image_message().image_content() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::FILE) {
        std::cout << "文件消息：" << msg.message().file_message().file_contents() << std::endl;
        std::cout << "文件名称：" << msg.message().file_message().file_name() << std::endl;
        }else if (msg.message().message_type() == hxy_im::MessageType::SPEECH) {
        std::cout << "语音消息：" << msg.message().speech_message().file_contents() << std::endl;
        }else {
        std::cout << "类型错误！！\n";
        }
    }
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //1. 先构造rpc信道管理对象
    sm = std::make_shared<hxy_im::ServiceManager>();
    sm->delard(FLAGS_message_service);
    auto put_ch = std::bind(&hxy_im::ServiceManager::OnServiceOnline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&hxy_im::ServiceManager::OnServiceOffline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    //2. 构造服务发现对象
    hxy_im::Discovery::ptr dclient = std::make_shared<hxy_im::Discovery>(FLAGS_etcd_host,FLAGS_base_service,put_ch,del_ch);
    
    // boost::posix_time::ptime stime(boost::posix_time::time_from_string("2025-04-03 00:00:00"));
    // boost::posix_time::ptime etime(boost::posix_time::time_from_string("2025-04-05 00:00:00"));
    // get_range_message("会话ID2",stime,etime);
    get_recent_message("a2cb-e818b12c-0003",2);
    get_recent_message("2102-e7681db7-0000",1);
    // get_search_message("会话ID2","盖浇饭");
    return 0;
}