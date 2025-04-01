#include<gflags/gflags.h>
#include<thread>
#include "data_es.hpp"
#include "logger.hpp"
#include "user.hxx"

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
    hxy_im::ESUser es_client(es);
    es_client.createIndex();
    es_client.appendData("用户ID1","小猪佩奇","11223344","全村最可爱的猪","aueohfoaasc");
    es_client.appendData("用户ID2","小猪乔治","55667788","全村最小的猪","$(@*&$THFE)");
    //std::this_thread::sleep_for(std::chrono::seconds(5));
    auto ret = es_client.search("小猪",{"用户ID1"});
    for(auto& r : ret)
    {
        std::cout<<"---------------------"<<std::endl;
        std::cout<<r.user_id()<<std::endl;
        std::cout<<(*r.nickname())<<std::endl;
        std::cout<<(*r.phone())<<std::endl;
        std::cout<<(*r.description())<<std::endl;
        std::cout<<(*r.avatar_id())<<std::endl;
    }
    return 0;
}