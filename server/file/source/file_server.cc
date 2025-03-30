//按照流程完成服务器的搭建
//1. 参数解析
//2. 日志初始化
//3. 构造服务器对象，启动服务器

#include "file_server.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(basedir,"/service","服务监控目录");
DEFINE_string(instance_name,"/file_service/instance","实例名称");
DEFINE_string(access_host,"127.0.0.1:10002","当前实例的外部地址");  // 云服务器上给公网地址 rpc调用的时候能访问不同节点的主机

DEFINE_uint32(listen_port,10002,"rpc服务器监听端口");
DEFINE_int32(timeout,-1,"rpc等待时间");
DEFINE_uint32(nums_threads,1,"rpc服务器等待线程数量");

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    hxy_im::FileServerBuilder fsb;
    fsb.make_rpc_object(FLAGS_listen_port,FLAGS_timeout,FLAGS_nums_threads);
    fsb.make_reg_object(FLAGS_etcd_host,FLAGS_basedir+FLAGS_instance_name,FLAGS_access_host);
    fsb.build()->start();
    return 0;
}
