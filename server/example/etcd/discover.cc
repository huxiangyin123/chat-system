#include <gflags/gflags.h>
#include<thread>
#include "../common/etcd.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(basedir,"/service","服务监控目录");
DEFINE_string(server_host,"http://127.0.0.1:8080","客户端访问地址");

void online(const std::string& svr_name,const std::string& svr_host)
{
    LOG_DEBUG("上线服务，{}-{}",svr_name,svr_host);
}
void offline(const std::string& svr_name,const std::string& svr_host)
{
    LOG_DEBUG("下线服务，{}-{}",svr_name,svr_host);
}

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    Discovery::ptr dclient = std::make_shared<Discovery>(
        FLAGS_etcd_host,FLAGS_basedir,online,offline);
    
        std::this_thread::sleep_for(std::chrono::seconds(500));
    return 0;
}