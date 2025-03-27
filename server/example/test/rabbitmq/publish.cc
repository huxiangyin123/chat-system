
#include "../../common/rabbitmq.hpp"
#include<gflags/gflags.h>


DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");

DEFINE_string(user,"root","服务注册地址");
DEFINE_string(passwd,"123456","服务监控根目录");
DEFINE_string(host,"127.0.0.1:5672","服务监控目录");


int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);
    
    MQClient client(FLAGS_user,FLAGS_passwd,FLAGS_host);
    client.declareComponents("test-exchange","test-queue");
    for(int i = 1;i<=10;++i)
    {
        std::string msg;
        msg+="Hello World "+std::to_string(i);
        auto ret = client.publish("test-exchange",msg);
        if(ret == false)
        {
            std::cout<<"发布信息失败"<<std::endl;
        }
    }  
    std::this_thread::sleep_for(std::chrono::seconds(3));
    return 0;
}