#include <gflags/gflags.h>
#include<thread>
#include "etcd.hpp"
#include "channel.hpp"
#include "file.pb.h"
#include "base.pb.h"
#include "gtest/gtest.h"
#include "util.hpp"
#include "logger.hpp"


//file_server的测试客户端实现
//1. 进行服务发现--发现file_server的服务器节点地址信息并实例化的通信信道
//2. 读取语音文件数据
//3. 发起语音识别RPC调用


DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定,默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(base_service,"/service","服务监控根目录");
DEFINE_string(file_service,"/service/file_service","服务监控目录");

hxy_im::ServiceChannel::ChannelPtr channel;
std::string single_file_id;

TEST(put_test,single_file)
{
    //读取指定文件数据
    std::string body;
    ASSERT_TRUE(hxy_im::readFile("./Makefile",body));
    //构建rpc对象，发起rpc调用
    hxy_im::FileService_Stub stub(channel.get());
    hxy_im::PutSingleFileReq req;
    req.set_request_id("11111");
    req.mutable_file_data()->set_file_name("Makefile");
    req.mutable_file_data()->set_file_size(body.size());
    req.mutable_file_data()->set_file_content(body);

    brpc::Controller* cntl = new brpc::Controller();
    hxy_im::PutSingleFileRsp* resp = new hxy_im::PutSingleFileRsp();
    stub.PutSingleFile(cntl,&req,resp,nullptr);
    ASSERT_FALSE(cntl->Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp->success());
    ASSERT_EQ(resp->file_info().file_size(),body.size());
    ASSERT_EQ(resp->file_info().file_name(),"Makefile");
    single_file_id = resp->file_info().file_id();
    LOG_DEBUG("文件ID: {}", resp->file_info().file_id());
}

TEST(get_test,single_file)
{
    //先发起rpc调用下载文件
    hxy_im::FileService_Stub stub(channel.get());
    hxy_im::GetSingleFileReq req;
    req.set_request_id("22222");
    req.set_file_id(single_file_id);

    brpc::Controller* cntl = new brpc::Controller();
    hxy_im::GetSingleFileRsp* resp = new hxy_im::GetSingleFileRsp();
    stub.GetSingleFile(cntl,&req,resp,nullptr);
    ASSERT_FALSE(cntl->Failed());
    //将文件存储在下载路径中
    ASSERT_TRUE(resp->success());
    ASSERT_EQ(single_file_id,resp->file_data().file_id());
    hxy_im::writeFile("make_down_download",resp->file_data().file_content());
}

std::vector<std::string> multi_file_id;

TEST(put_test,mutil_file)
{
    //读取指定文件数据
    std::string body1;
    ASSERT_TRUE(hxy_im::readFile("./base.pb.h",body1));
    std::string body2;
    ASSERT_TRUE(hxy_im::readFile("./file.pb.h",body2));
    //构建rpc对象，发起rpc调用
    hxy_im::FileService_Stub stub(channel.get());
    hxy_im::PutMultiFileReq req;
    req.set_request_id("33333");
    
    auto file_data1 = req.add_file_data();
    file_data1->set_file_name("base.pb.h");
    file_data1->set_file_size(body1.size());
    file_data1->set_file_content(body1);

    auto file_data2 = req.add_file_data();
    file_data2->set_file_name("file.pb.h");
    file_data2->set_file_size(body2.size());
    file_data2->set_file_content(body2);

    brpc::Controller* cntl = new brpc::Controller();
    hxy_im::PutMultiFileRsp* resp = new hxy_im::PutMultiFileRsp();
    stub.PutMultiFile(cntl,&req,resp,nullptr);
    ASSERT_FALSE(cntl->Failed());
    //检测返回值上传是否成功
    ASSERT_TRUE(resp->success());
    for (int i = 0; i < resp->file_info_size(); i++){
        multi_file_id.push_back(resp->file_info(i).file_id());
        LOG_DEBUG("文件ID:{}", multi_file_id[i]);
    }
}

TEST(get_test,mutil_file)
{
    //先发起rpc调用下载文件
    hxy_im::FileService_Stub stub(channel.get());
    hxy_im::GetMultiFileReq req;
    hxy_im::GetMultiFileRsp* resp;
    req.set_request_id("44444");
    req.add_file_id_list(multi_file_id[0]);
    req.add_file_id_list(multi_file_id[1]);

    brpc::Controller* cntl = new brpc::Controller();
    resp = new hxy_im::GetMultiFileRsp();
    stub.GetMultiFile(cntl,&req,resp,nullptr);
    ASSERT_FALSE(cntl->Failed());
    //将文件存储在下载路径中
    ASSERT_TRUE(resp->success());
    ASSERT_TRUE(resp->file_data().find(multi_file_id[0]) != resp->file_data().end());
    ASSERT_TRUE(resp->file_data().find(multi_file_id[1]) != resp->file_data().end());
    auto map = resp->file_data();
    auto file_data1 = map[multi_file_id[0]];
    hxy_im::writeFile("base_download_file1",file_data1.file_content());
    auto file_data2 = map[multi_file_id[1]];
    hxy_im::writeFile("file_download_file2",file_data2.file_content());
}

using func = std::function<void(std::string,std::string)>;


int main(int argc,char*argv[])
{
    testing::InitGoogleTest(&argc,argv);
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);
    
    //1. 先构造rpc信道管理对象
    auto sm = std::make_shared<hxy_im::ServiceManager>();
    sm->delard(FLAGS_file_service);
    auto put_ch = std::bind(&hxy_im::ServiceManager::OnServiceOnline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    auto del_ch = std::bind(&hxy_im::ServiceManager::OnServiceOffline,sm.get(),std::placeholders::_1,std::placeholders::_2);
    //2. 构造服务发现对象
    hxy_im::Discovery::ptr dclient = std::make_shared<hxy_im::Discovery>(FLAGS_etcd_host,FLAGS_base_service,put_ch,del_ch);
    //3. 通过rpc信道管理对象，获得提供echo服务的信道
    channel = sm->choose(FLAGS_file_service);
    if(!channel){
        std::this_thread::sleep_for(std::chrono::seconds(1));
        return -1;
    }
    return RUN_ALL_TESTS();
}