

#include<brpc/server.h>
#include<butil/logging.h>
#include"./main.pb.h"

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

int main()
{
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
    ret =server.Start(8080,&options);
    if(ret == -1)
    {
        std::cout<<"服务器启动失败！！\n";
        return -1;
    }
    server.RunUntilAskedToQuit();
    return 0;
}