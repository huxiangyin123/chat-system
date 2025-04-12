// 实现语音识别子服务服务器的搭建
#include "gateway_server.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(basedir,"/service","服务监控目录");

DEFINE_string(file_service, "/service/file_service", "文件存储管理子服务名称");
DEFINE_string(user_service, "/service/user_service", "用户管理子服务名称");
DEFINE_string(message_service, "/service/message_service", "消息存储管理子服务名称");
DEFINE_string(transmite_service, "/service/transmite_service", "消息转发管理子服务名称");
DEFINE_string(speech_service, "/service/speech_service", "语音转发管理子服务名称");
DEFINE_string(friend_service, "/service/friend_service", "好友管理子服务名称");


DEFINE_string(redis_host, "127.0.0.1", "Redis服务器访问地址");
DEFINE_int32(redis_port, 6379, "Redis服务器访问端口");
DEFINE_int32(redis_db, 0, "Redis默认库号");
DEFINE_bool(redis_keep_alive, true, "Redis长连接保活选项");


DEFINE_int32(wb_port, 9000, "websocket服务器访问端口");
DEFINE_int32(http_port, 9001, "http服务器访问端口");

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    hxy_im::GatewayServerBuilder gsb;
    gsb.make_redis_object(FLAGS_redis_host,FLAGS_redis_port,FLAGS_redis_db,FLAGS_redis_keep_alive);
    gsb.make_discovery_object(FLAGS_etcd_host,FLAGS_basedir,
        FLAGS_user_service,FLAGS_file_service,FLAGS_message_service,
        FLAGS_transmite_service,FLAGS_friend_service,FLAGS_speech_service);
    gsb.make_server_port(FLAGS_wb_port,FLAGS_http_port);
    gsb.build()->ws_server_start();
    return 0;
}
