// 实现语音识别子服务服务器的搭建
#include "message_server.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定，默认为debug");

DEFINE_string(etcd_host,"http://127.0.0.1:2379","服务注册地址");
DEFINE_string(basedir,"/service","服务监控目录");
DEFINE_string(instance_name,"/message_service/instance","实例名称");
DEFINE_string(access_host,"127.0.0.1:10005","当前实例的外部地址");  // 云服务器上给公网地址 rpc调用的时候能访问不同节点的主机

DEFINE_string(file_service, "/service/file_service", "文件管理子服务名称");
DEFINE_string(user_service, "/service/user_service", "用户管理子服务名称");

DEFINE_uint32(listen_port,10005,"rpc服务器监听端口");
DEFINE_int32(timeout,-1,"rpc等待时间");
DEFINE_uint32(nums_threads,1,"rpc服务器等待线程数量");

DEFINE_string(mysql_host, "127.0.0.1", "Mysql服务器访问地址");
DEFINE_string(mysql_user, "root", "Mysql服务器访问用户名");
DEFINE_string(mysql_pswd, "123456", "Mysql服务器访问密码");
DEFINE_string(mysql_db, "hxy_im", "Mysql默认库名称");
DEFINE_string(mysql_cset, "utf8", "Mysql客户端字符集");
DEFINE_int32(mysql_port, 0, "Mysql服务器访问端口");
DEFINE_int32(mysql_pool_count, 4, "Mysql连接池最大连接数量");

DEFINE_string(mq_user,"root","消息队列客户端用户名");
DEFINE_string(mq_passwd,"123456","消息队列服务用户密码");
DEFINE_string(mq_host,"127.0.0.1:5672","消息队列需要连接的ip和port");
DEFINE_string(mq_exchange_name,"msg_exchange","持久化消息的交换机名称");
DEFINE_string(mq_queue_name,"msg_queue","持久化消息的消费队列名称");
DEFINE_string(mq_binding_key,"msg_queue","持久化消息的发布队列名称");

DEFINE_string(es_host, "http://127.0.0.1:9200/", "ES搜索引擎服务器URL");

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    hxy_im::MessageServerBuilder msb;
    msb.make_es_message_object({FLAGS_es_host});
    msb.make_rabbitMQ_object(FLAGS_mq_user,FLAGS_mq_passwd,FLAGS_mq_host,
        FLAGS_mq_exchange_name,FLAGS_mq_queue_name,FLAGS_mq_binding_key);
    msb.make_mysql_object(FLAGS_mysql_user,FLAGS_mysql_pswd,FLAGS_mysql_db
        ,FLAGS_mysql_host,FLAGS_mysql_cset,FLAGS_mysql_port,FLAGS_mysql_pool_count);
    msb.make_discovery_object(FLAGS_etcd_host,FLAGS_basedir,FLAGS_file_service,FLAGS_user_service);
    msb.make_rpc_object(FLAGS_listen_port,FLAGS_timeout,FLAGS_nums_threads);
    msb.make_registry_object(FLAGS_etcd_host,FLAGS_basedir+FLAGS_instance_name,FLAGS_access_host);
    msb.build()->start();
    return 0;
}
