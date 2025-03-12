#include <gflags/gflags.h>
#include<thread>
#include "../common/etcd.hpp"
#include<brpc/server.h>
#include<butil/logging.h>
#include"./main.pb.h"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(basedir,"/service","服务监控目录");
DEFINE_string(instance_name,"/echo/instance","实例名称");
DEFINE_string(access_host,"127.0.0.1:7070","当前实例的外部地址");
DEFINE_uint32(listen_port,7070,"rpc服务器监听端口");

//1.继承example::EchoService创建一个子类，实现rpc调用的业务逻辑
class EchoServeiceImpl : public example::EchoService
{
    public:
    EchoServeiceImpl(){}
    ~EchoServeiceImpl(){}
    virtual void Echo(google::protobuf::RpcController* controller,
        const ::example::EchoRequest* request,
        ::example::EchoResponse* response,
        ::google::protobuf::Closure* done){
            brpc::ClosureGuard rpc_guard(done);
            std::cout<<"收到一个信息"<<request->message()<<std::endl;

            std::string resp_str = request->message() + "这是一条响应信息";
            response->set_message(resp_str);
        }
};

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //关闭服务端日志输出
    logging::LoggingSettings setting;
    setting.logging_dest = logging::LoggingDestination::LOG_TO_NONE;
    logging::InitLogging(setting);
    //2.构建服务器对象
    brpc::Server server;
    //3.向服务器对象中，新增EchoService服务
    EchoServeiceImpl echo_server;
    int ret = server.AddService(&echo_server,brpc::ServiceOwnership::SERVER_DOESNT_OWN_SERVICE);
    if(ret == -1)
    {
        std::cout<<"新增服务失败！！\n";
        return -1;
    }
    //4.启动服务器
    brpc::ServerOptions options;
    options.idle_timeout_sec = -1;  //连接空闲超时时间 -- 超时后连接会被自动关闭
    options.num_threads = 1;    //设置io线程数量
    ret =server.Start(FLAGS_listen_port,&options);
    if(ret == -1)
    {
        std::cout<<"服务器启动失败！！\n";
        return -1;
    }
    //注册服务
    Registry::ptr rclient = std::make_shared<Registry>(FLAGS_etcd_host);
    rclient->registry(FLAGS_basedir+FLAGS_instance_name,FLAGS_access_host);

    //std::this_thread::sleep_for(std::chrono::seconds(500));
    server.RunUntilAskedToQuit();//休眠等待运行结束
    return 0;
}