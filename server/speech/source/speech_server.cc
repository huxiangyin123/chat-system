// 实现语音识别子服务服务器的搭建
#include "speech_server.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(basedir,"/service","服务监控目录");
DEFINE_string(instance_name,"/speech_service/instance","实例名称");
DEFINE_string(access_host,"127.0.0.1:10001","当前实例的外部地址");  // 云服务器上给公网地址 rpc调用的时候能访问不同节点的主机

DEFINE_string(storage_path,"./data/","文件存储路径");

DEFINE_uint32(listen_port,10001,"rpc服务器监听端口");
DEFINE_int32(timeout,-1,"rpc等待时间");
DEFINE_uint32(nums_threads,1,"rpc服务器等待线程数量");

DEFINE_string(app_id,"118219723","语音平台应用ID");
DEFINE_string(api_key,"bI7vL3JUgCFzPhm4SJWeO39g","语音平台的apiID");
DEFINE_string(secret_key,"xENNNjGia30DKyB5dNUnutXxmzp8i33U","语言平台的api密钥");

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    hxy_im::SpeechServerBuilder ssb;
    ssb.make_asr_object(FLAGS_app_id,FLAGS_api_key,FLAGS_secret_key);
    ssb.make_rpc_object(FLAGS_listen_port,FLAGS_timeout,FLAGS_nums_threads,FLAGS_storage_path);
    ssb.make_reg_object(FLAGS_etcd_host,FLAGS_basedir+FLAGS_instance_name,FLAGS_access_host);
    ssb.build()->start();
    return 0;
}
