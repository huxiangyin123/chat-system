#include <gflags/gflags.h>
#include<thread>
#include "etcd.hpp"
#include "channel.hpp"
#include "base.pb.h"
#include "user.pb.h"
#include "gtest/gtest.h"
#include "util.hpp"
#include "logger.hpp"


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
DEFINE_string(user_service,"/service/user_service","服务监控目录");

std::shared_ptr<hxy_im::ServiceManager> sm;
hxy_im::Discovery::ptr dclient;


//hxy_im::UserInfo user_info;
std::string uid_pq = "7bf1-0bd31e62-0001";
std::string new_nickname = "小小猪佩奇";
std::string description = "这是一只全幼稚园最可爱的小猪";
std::string phone = "13178723413";
std::string avatar = "小猪佩奇的头像数据";
std::string user_id = "7bf1-0bd31e62-0001";

std::string session_id;


// TEST(register_test,user_passwd_test)
// {
//     auto channel = sm->choose(FLAGS_user_service);
//     ASSERT_TRUE(channel);
//     hxy_im::UserService_Stub stub(channel.get());
//     hxy_im::UserRegisterReq req;
//     req.set_request_id(hxy_im::uuid());
//     req.set_nickname("小猪佩奇");
//     req.set_password("111111");

//     brpc::Controller cntl;
//     hxy_im::UserRegisterRsp resp;
//     stub.UserRegister(&cntl,&req,&resp,nullptr);
//     ASSERT_FALSE(cntl.Failed());
//     //检测返回值上传是否成功
//     ASSERT_TRUE(resp.success());
// }

TEST(Login_test,user_login_test)
{
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::UserLoginReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_nickname(new_nickname);
    req.set_password("123456");

    brpc::Controller cntl;
    hxy_im::UserLoginRsp resp;
    stub.UserLogin(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
    session_id = resp.login_session_id();
}

TEST(update_test,update_avatat_test)
{
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::SetUserAvatarReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(user_id);
    req.set_session_id(session_id);
    req.set_avatar(avatar);

    brpc::Controller cntl;
    hxy_im::SetUserAvatarRsp resp;
    stub.SetUserAvatar(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
}

TEST(update_test,update_nickname_test)
{
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::SetUserNicknameReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(user_id);
    req.set_session_id(session_id);
    req.set_nickname(new_nickname);

    brpc::Controller cntl;
    hxy_im::SetUserNicknameRsp resp;
    stub.SetUserNickname(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
}

TEST(update_test,update_descrition_test)
{
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::SetUserDescriptionReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(user_id);
    req.set_session_id(session_id);
    req.set_description(description);

    brpc::Controller cntl;
    hxy_im::SetUserDescriptionRsp resp;
    stub.SetUserDescription(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
}

TEST(get_test,get_singleUser_test)
{
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::GetUserInfoReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(user_id);
    req.set_session_id(session_id);

    brpc::Controller cntl;
    hxy_im::GetUserInfoRsp resp;
    stub.GetUserInfo(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
    ASSERT_EQ(resp.user_info().user_id(),user_id);
    ASSERT_EQ(resp.user_info().nickname(),new_nickname);
    ASSERT_EQ(resp.user_info().description(),description);
    ASSERT_EQ(resp.user_info().phone(),"");
    ASSERT_EQ(resp.user_info().avatar(),avatar);
}



void update_avatar(const std::string& user_id,const std::string& avatar)
{
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::SetUserAvatarReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_user_id(user_id);
    req.set_session_id("");
    req.set_avatar(avatar);

    brpc::Controller cntl;
    hxy_im::SetUserAvatarRsp resp;
    stub.SetUserAvatar(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
}

TEST(get_test,get_mutilUser_test)
{
    update_avatar("0dd7-c3facec0-0002","这是乔治的头像数据");
    update_avatar("f4be-39269ce1-0003","这是猪爸爸的头像数据");
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::GetMultiUserInfoReq req;
    req.set_request_id(hxy_im::uuid());
    req.add_users_id("7bf1-0bd31e62-0001");
    req.add_users_id("0dd7-c3facec0-0002");
    req.add_users_id("f4be-39269ce1-0003");

    brpc::Controller cntl;
    hxy_im::GetMultiUserInfoRsp resp;
    stub.GetMultiUserInfo(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
    auto user_pq = resp.mutable_users_info();
    ASSERT_EQ((*user_pq)["7bf1-0bd31e62-0001"].user_id(),user_id);
    ASSERT_EQ((*user_pq)["7bf1-0bd31e62-0001"].nickname(),new_nickname);
    ASSERT_EQ((*user_pq)["7bf1-0bd31e62-0001"].description(),description);
    ASSERT_EQ((*user_pq)["7bf1-0bd31e62-0001"].phone(),"");
    ASSERT_EQ((*user_pq)["7bf1-0bd31e62-0001"].avatar(),avatar);

    auto user_qj = resp.mutable_users_info();
    ASSERT_EQ((*user_qj)["0dd7-c3facec0-0002"].user_id(),"0dd7-c3facec0-0002");
    ASSERT_EQ((*user_qj)["0dd7-c3facec0-0002"].nickname(),"小猪乔治");
    ASSERT_EQ((*user_qj)["0dd7-c3facec0-0002"].description(),"");
    ASSERT_EQ((*user_qj)["0dd7-c3facec0-0002"].phone(),"");
    ASSERT_EQ((*user_qj)["0dd7-c3facec0-0002"].avatar(),"这是乔治的头像数据");

    auto user_bb = resp.mutable_users_info();
    ASSERT_EQ((*user_bb)["f4be-39269ce1-0003"].user_id(),"f4be-39269ce1-0003");
    ASSERT_EQ((*user_bb)["f4be-39269ce1-0003"].nickname(),"猪爸爸");
    ASSERT_EQ((*user_bb)["f4be-39269ce1-0003"].description(),"");
    ASSERT_EQ((*user_bb)["f4be-39269ce1-0003"].phone(),"");
    ASSERT_EQ((*user_bb)["f4be-39269ce1-0003"].avatar(),"这是猪爸爸的头像数据");

}
std::string code_id;
void code()
{
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::PhoneVerifyCodeReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_phone_number(phone);

    brpc::Controller cntl;
    hxy_im::PhoneVerifyCodeRsp resp;
    stub.GetPhoneVerifyCode(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
    code_id = resp.verify_code_id();
}

TEST(phone1_test,reg_phone_test)
{
    code();
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::PhoneRegisterReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_verify_code_id(code_id);
    std::cout<<"请输入注册的手机号："<<std::endl;
    std::string phones;
    std::cin>>phones;
    req.set_phone_number(phones);
    std::cout<<"请输入手机验证码："<<std::endl;
    std::string code;
    std::cin>>code;
    req.set_verify_code(code);

    brpc::Controller cntl;
    hxy_im::PhoneRegisterRsp resp;
    stub.PhoneRegister(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
    std::cout<<"手机号注册成功"<<std::endl;
}
std::string login_session;
TEST(phone2_test,login_phone_test)
{
    code();
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::PhoneLoginReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_verify_code_id(code_id);
    std::cout<<"请输入登录的手机号："<<std::endl;
    std::string phones;
    std::cin>>phones;
    req.set_phone_number(phones);
    std::cout<<"请输入手机验证码："<<std::endl;
    std::string code;
    std::cin>>code;
    req.set_verify_code(code);

    brpc::Controller cntl;
    hxy_im::PhoneLoginRsp resp;
    stub.PhoneLogin(&cntl,&req,&resp,nullptr);
    ASSERT_FALSE(cntl.Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
    login_session = resp.login_session_id();
    std::cout<<"手机号登录成功"<<std::endl;
}

TEST(phone3_test,login_phone_test)
{
    code();
    auto channel = sm->choose(FLAGS_user_service);
    ASSERT_TRUE(channel);
    hxy_im::UserService_Stub stub(channel.get());
    hxy_im::SetUserPhoneNumberReq req;
    req.set_request_id(hxy_im::uuid());
    req.set_session_id(login_session);
    req.set_user_id("42c9-be48b632-0002");
    req.set_phone_verify_code_id(code_id);
    std::cout<<"请输入修改的手机号："<<std::endl;
    std::string phones;
    std::cin>>phones;
    req.set_phone_number(phones);
    std::cout<<"请输入手机验证码："<<std::endl;
    std::string code;
    std::cin>>code;
    req.set_phone_verify_code(code);

    brpc::Controller cntl;
    hxy_im::SetUserPhoneNumberRsp resp;
    stub.SetUserPhoneNumber(&cntl,&req,&resp,nullptr);
    LOG_DEBUG("调用rpc接口成功，获得响应的信息有：{}-{}-{}",resp.request_id(),resp.success(),resp.errmsg());
    ASSERT_FALSE(cntl.Failed());
    LOG_DEBUG("rpc调用返回成功");
    //检测返回值上传是否成功
    ASSERT_TRUE(resp.success());
    std::cout<<"手机号修改成功"<<std::endl;
}

int main(int argc,char* argv[])
{
    testing::InitGoogleTest(&argc,argv);
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //1. 先构造rpc信道管理对象
    sm = std::make_shared<hxy_im::ServiceManager>();
    sm->delard(FLAGS_user_service);
    auto put_ch = std::bind(&hxy_im::ServiceManager::OnServiceOnline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&hxy_im::ServiceManager::OnServiceOffline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    //2. 构造服务发现对象
    dclient = std::make_shared<hxy_im::Discovery>(FLAGS_etcd_host,FLAGS_base_service,put_ch,del_ch);



    return RUN_ALL_TESTS();
}