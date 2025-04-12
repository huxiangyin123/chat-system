#include "etcd.hpp"
#include "channel.hpp"
#include "util.hpp"
#include <gflags/gflags.h>
#include <gtest/gtest.h>
#include <thread>
#include "friend.pb.h"

/*
    测试循序：
        申请添加好友-》查看好友申请列表-》同意或者拒绝好友-》给好友发信息
*/

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定,默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(base_service,"/service","服务监控根目录");
DEFINE_string(friend_service,"/service/friend_service","服务监控目录");

std::shared_ptr<hxy_im::ServiceManager> sm;
void add_friend(const std::string& uid,const std::string& pid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::FriendAddReq req;
    hxy_im::FriendAddRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);
    req.set_respondent_id(pid);
    brpc::Controller cntl;
    stub.FriendAdd(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}

void get_apply_list(const std::string& uid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::GetPendingFriendEventListReq req;
    hxy_im::GetPendingFriendEventListRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);
    brpc::Controller cntl;
    stub.GetPendingFriendEventList(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for(int i = 0;i<rsp.event_size();i++)
    {
        std::cout<<"-----------------------"<<std::endl;
        std::cout<<rsp.mutable_event(i)->sender().user_id()<<std::endl;
        std::cout<<rsp.mutable_event(i)->sender().nickname()<<std::endl;
        std::cout<<rsp.mutable_event(i)->sender().avatar()<<std::endl;
    }
}

void process_friend_add(const std::string& uid,const std::string& pid,bool agree,const std::string& eid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::FriendAddProcessReq req;
    hxy_im::FriendAddProcessRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_apply_user_id(uid); //申请人
    req.set_user_id(pid);   //被申请人
    req.set_notify_event_id(eid);
    req.set_agree(agree);
    brpc::Controller cntl;
    stub.FriendAddProcess(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());

}


void get_friend_list(const std::string& uid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::GetFriendListReq req;
    hxy_im::GetFriendListRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);   //被申请人
    brpc::Controller cntl;
    stub.GetFriendList(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for(int i = 0;i<rsp.friend_list_size();i++)
    {
        std::cout<<"-----------------------"<<std::endl;
        std::cout<<rsp.friend_list(i).user_id()<<std::endl;
        std::cout<<rsp.friend_list(i).nickname()<<std::endl;
        std::cout<<rsp.friend_list(i).avatar()<<std::endl;
    }
}

void friend_search(const std::string& uid,const std::string& key)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::FriendSearchReq req;
    hxy_im::FriendSearchRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid); 
    req.set_search_key(key);
    brpc::Controller cntl;
    stub.FriendSearch(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for(int i = 0;i<rsp.user_info_size();i++)
    {
        std::cout<<"-----------------------"<<std::endl;
        std::cout<<rsp.user_info(i).user_id()<<std::endl;
        std::cout<<rsp.user_info(i).nickname()<<std::endl;
        std::cout<<rsp.user_info(i).avatar()<<std::endl;
    }
}

void remove(const std::string& uid,const std::string& pid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::FriendRemoveReq req;
    hxy_im::FriendRemoveRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid); 
    req.set_peer_id(pid);
    brpc::Controller cntl;
    stub.FriendRemove(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}


void create_session(const std::string& uid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::ChatSessionCreateReq req;
    hxy_im::ChatSessionCreateRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid); 
    req.set_chat_session_name("猪家一家人");
    std::vector<std::string> arr = {
        "7bf1-0bd31e62-0001",
        "0dd7-c3facec0-0002",
        "f4be-39269ce1-0003",
        "1c28-0c0d1792-0004",
    };
    for(int i = 0;i<arr.size();i++)
    {
        req.add_member_id_list(arr[i]);
    }
    brpc::Controller cntl;
    stub.ChatSessionCreate(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}


void get_session_member(const std::string& uid,const std::string& sid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::GetChatSessionMemberReq req;
    hxy_im::GetChatSessionMemberRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid); 
    req.set_chat_session_id(sid);
    brpc::Controller cntl;
    stub.GetChatSessionMember(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for(int i = 0;i<rsp.member_info_list_size();i++)
    {
        std::cout<<rsp.member_info_list(i).user_id()<<std::endl;
        std::cout<<rsp.member_info_list(i).nickname()<<std::endl;
        std::cout<<rsp.member_info_list(i).avatar()<<std::endl;
    }
}


void session_list(const std::string& uid)
{
    auto channel = sm->choose(FLAGS_friend_service);
    if (!channel) {
        std::cout << "获取通信信道失败！" << std::endl;
        return;
    }
    hxy_im::FriendService_Stub stub(channel.get());
    hxy_im::GetChatSessionListReq req;
    hxy_im::GetChatSessionListRsp rsp;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid); 
    brpc::Controller cntl;
    stub.GetChatSessionList(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
    for (int i = 0; i < rsp.chat_session_info_list_size(); i++) {
        std::cout << "-------------------------------------------\n";
        std::cout << rsp.chat_session_info_list(i).single_chat_friend_id() << std::endl;
        std::cout << rsp.chat_session_info_list(i).chat_session_id() << std::endl;
        std::cout << rsp.chat_session_info_list(i).chat_session_name() << std::endl;
        std::cout << rsp.chat_session_info_list(i).avatar() << std::endl;
        std::cout << "消息内容：\n";
        std::cout << rsp.chat_session_info_list(i).prev_message().message_id() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().chat_session_id() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().timestamp() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().sender().user_id() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().sender().nickname() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().sender().avatar() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().message().string_message().content() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().message().file_message().file_name() << std::endl;
        std::cout << rsp.chat_session_info_list(i).prev_message().message().file_message().file_contents() << std::endl;
        std::cout << "###############################################\n";
    }
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //1. 先构造rpc信道管理对象
    sm = std::make_shared<hxy_im::ServiceManager>();
    sm->delard(FLAGS_friend_service);
    auto put_ch = std::bind(&hxy_im::ServiceManager::OnServiceOnline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&hxy_im::ServiceManager::OnServiceOffline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    //2. 构造服务发现对象
    hxy_im::Discovery::ptr dclient = std::make_shared<hxy_im::Discovery>(FLAGS_etcd_host,FLAGS_base_service,put_ch,del_ch);
  
    // add_friend("0dd7-c3facec0-0002","7bf1-0bd31e62-0001");
    // add_friend("f4be-39269ce1-0003","7bf1-0bd31e62-0001");
    // add_friend("1c28-0c0d1792-0004","7bf1-0bd31e62-0001");
    // get_apply_list("7bf1-0bd31e62-0001");

    // process_friend_add("0dd7-c3facec0-0002","7bf1-0bd31e62-0001",true,"8285-6ef8fe8a-0000");
    // process_friend_add("f4be-39269ce1-0003","7bf1-0bd31e62-0001",false,"83b7-f31128e8-0001");
    // process_friend_add("1c28-0c0d1792-0004","7bf1-0bd31e62-0001",true,"d26b-3e2aab0e-0002");
    // get_friend_list("7bf1-0bd31e62-0001");

    // friend_search("7bf1-0bd31e62-0001","爸爸");
    // std::cout<<"-###############################\n";
    // friend_search("f4be-39269ce1-0003","乔治");
    // remove("7bf1-0bd31e62-0001","1c28-0c0d1792-0004");

    // // create_session("7bf1-0bd31e62-0001");
    // get_session_member("7bf1-0bd31e62-0001","2102-e7681db7-0000");

    session_list("7bf1-0bd31e62-0001");

    return 0;
}