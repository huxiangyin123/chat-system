// 实现语音识别子服务服务器的搭建
#include "friend_server.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(basedir,"/service","服务监控目录");
DEFINE_string(instance_name,"/friend_service/instance","实例名称");
DEFINE_string(access_host,"127.0.0.1:10006","当前实例的外部地址");  // 云服务器上给公网地址 rpc调用的时候能访问不同节点的主机

DEFINE_string(user_service, "/service/user_service", "用户管理子服务名称");
DEFINE_string(message_service, "/service/message_service", "消息管理子服务名称");

DEFINE_uint32(listen_port,10006,"rpc服务器监听端口");
DEFINE_int32(timeout,-1,"rpc等待时间");
DEFINE_uint32(nums_threads,1,"rpc服务器等待线程数量");

DEFINE_string(es_host, "http://127.0.0.1:9200/", "ES搜索引擎服务器URL");

DEFINE_string(mysql_host, "127.0.0.1", "Mysql服务器访问地址");
DEFINE_string(mysql_user, "root", "Mysql服务器访问用户名");
DEFINE_string(mysql_pswd, "123456", "Mysql服务器访问密码");
DEFINE_string(mysql_db, "hxy_im", "Mysql默认库名称");
DEFINE_string(mysql_cset, "utf8", "Mysql客户端字符集");
DEFINE_int32(mysql_port, 0, "Mysql服务器访问端口");
DEFINE_int32(mysql_pool_count, 4, "Mysql连接池最大连接数量");

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    hxy_im::FriendServerBuilder fsb;
    fsb.make_es_object({FLAGS_es_host});
    fsb.make_mysql_object(FLAGS_mysql_user,FLAGS_mysql_pswd,FLAGS_mysql_db
        ,FLAGS_mysql_host,FLAGS_mysql_cset,FLAGS_mysql_port,FLAGS_mysql_pool_count);
    fsb.make_discovery_object(FLAGS_etcd_host,FLAGS_basedir,FLAGS_user_service,FLAGS_message_service);
    fsb.make_rpc_object(FLAGS_listen_port,FLAGS_timeout,FLAGS_nums_threads);
    fsb.make_registry_object(FLAGS_etcd_host,FLAGS_basedir+FLAGS_instance_name,FLAGS_access_host);
    fsb.build()->start();
    return 0;
}
