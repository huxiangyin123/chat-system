#include<gflags/gflags.h>
#include<thread>
#include "data_es.hpp"
#include "logger.hpp"
#include "message.hxx"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");


DEFINE_string(es_client,"http://127.0.0.1:9200/","es客户端访问地址");

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    hxy_im::ElastiSearchFactory factory;
    std::shared_ptr<elasticlient::Client> es = factory.create({FLAGS_es_client});
    hxy_im::ESmessage es_client(es);
    es_client.createIndex();
    // es_client.appendData("用户ID1","消息ID1",1743698644,"会话ID1","吃饭了吗？");
    // es_client.appendData("用户ID2","消息ID2",1743698644 - 100,"会话ID1","吃了,吃的盖浇饭！");
    // es_client.appendData("用户ID3","消息ID3",1743698644,"会话ID2","吃饭了吗？");
    // es_client.appendData("用户ID4","消息ID4",1743698644 - 100,"会话ID2","吃了,吃的盖浇饭！");

    auto res = es_client.search("盖浇饭", "会话ID1");
    for (auto &u : res) {
        std::cout << "-----------------" << std::endl;
        std::cout << u.user_id() << std::endl;
        std::cout << u.message_id() << std::endl;
        std::cout << u.session_id() << std::endl;
        std::cout << boost::posix_time::to_simple_string(u.create_time()) << std::endl;
        std::cout << u.message_content() << std::endl;
    }
    return 0;
}