#include "etcd.hpp"
#include "channel.hpp"
#include "util.hpp"
#include <gflags/gflags.h>
#include <gtest/gtest.h>
#include <thread>
#include "user.pb.h"
#include "base.pb.h"

DEFINE_bool(run_mode, false, "程序的运行模式，false-调试； true-发布；");
DEFINE_string(log_file, "", "发布模式下，用于指定日志的输出文件");
DEFINE_int32(log_level, 0, "发布模式下，用于指定日志输出等级");

DEFINE_string(etcd_host, "http://127.0.0.1:2379", "服务注册中心地址");
DEFINE_string(base_service, "/service", "服务监控根目录");
DEFINE_string(user_service, "/service/user_service", "服务监控根目录");

hxy_im::ServiceManager::ptr user_channels;
void reg_user(const std::string &nickname, const std::string &pswd) {
    auto channel = user_channels->choose(FLAGS_user_service);//获取通信信道
    ASSERT_TRUE(channel);

    hxy_im::UserRegisterReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_nickname(nickname);
    req.set_password(pswd);

    hxy_im::UserRegisterRsp rsp;
    brpc::Controller cntl;
    hxy_im::UserService_Stub stub(channel.get());
    stub.UserRegister(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}

void set_user_avatar(const std::string &uid, const std::string &avatar) {
    auto channel = user_channels->choose(FLAGS_user_service);//获取通信信道
    ASSERT_TRUE(channel);
    hxy_im::SetUserAvatarReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(uid);
    req.set_session_id("测试登录会话ID");
    req.set_avatar(avatar);
    hxy_im::SetUserAvatarRsp rsp;
    brpc::Controller cntl;
    hxy_im::UserService_Stub stub(channel.get());
    stub.SetUserAvatar(&cntl, &req, &rsp, nullptr);
    ASSERT_FALSE(cntl.Failed());
    ASSERT_TRUE(rsp.success());
}

int main(int argc, char *argv[])
{
    google::ParseCommandLineFlags(&argc, &argv, true);
    hxy_im::Init_logger(FLAGS_run_mode, FLAGS_log_file, FLAGS_log_level);

    user_channels = std::make_shared<hxy_im::ServiceManager>();

    user_channels->delard(FLAGS_user_service);
    auto put_ch = std::bind(&hxy_im::ServiceManager::OnServiceOnline,user_channels.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&hxy_im::ServiceManager::OnServiceOffline,user_channels.get(),std::placeholders::_1,std::placeholders::_2);
    
    //2. 构造服务发现对象
    hxy_im::Discovery::ptr dclient = std::make_shared<hxy_im::Discovery>(FLAGS_etcd_host, FLAGS_base_service, put_ch, del_ch);
    
    // reg_user("小猪佩奇", "123456");
    // reg_user("小猪乔治", "123456");
    // std::string uid1, uid2;
    // std::cout << "输入佩奇用户ID：";
    // std::fflush(stdout);
    // std::cin >> uid1;
    // std::cout << "输入乔治用户ID：";
    // std::fflush(stdout);
    // std::cin >> uid2;
    set_user_avatar("f4be-39269ce1-0003", "猪爸爸头像数据");
    set_user_avatar("1c28-0c0d1792-0004", "猪妈妈头像数据");
    return 0;
}