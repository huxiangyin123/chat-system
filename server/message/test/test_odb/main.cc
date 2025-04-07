#include<gflags/gflags.h>
#include "mysql_message.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定,默认为debug");

void test_append(const std::shared_ptr<odb::database>& db)
{
    hxy_im::MessageTable table(db);
    hxy_im::message msg1("消息ID4","会话ID1","用户ID4",0,boost::posix_time::time_from_string("2025-04-03 23:20:20.000"));
    table.append(msg1);
    hxy_im::message msg2("消息ID5","会话ID1","用户ID5",0,boost::posix_time::time_from_string("2025-04-01 10:10:10.000"));
    table.append(msg2);
    hxy_im::message msg3("消息ID6","会话ID1","用户ID6",0,boost::posix_time::time_from_string("2025-04-02 20:20:20.000"));
    table.append(msg3);
}

void test_remove(const std::shared_ptr<odb::database>& db)
{
    hxy_im::MessageTable table(db);
    table.remove("会话ID2");
}

void test_recent(const std::shared_ptr<odb::database>& db)
{
    hxy_im::MessageTable table(db);
    std::vector<hxy_im::message> ret = table.recent("会话ID1",2);
    auto rbegin = ret.rbegin();
    for(;rbegin != ret.rend();++rbegin)
    {
        std::cout<<rbegin->message_id()<<std::endl;
        std::cout<<rbegin->session_id()<<std::endl;
        std::cout<<rbegin->user_id()<<std::endl;
        std::cout<<boost::posix_time::to_simple_string(rbegin->create_time())<<std::endl;
    }
}
void test_range(const std::shared_ptr<odb::database>& db)
{
    boost::posix_time::ptime stime(boost::posix_time::time_from_string("2025-04-01 23:59:59.000"));
    boost::posix_time::ptime etime(boost::posix_time::time_from_string("2025-04-03 23:59:59.000"));
    hxy_im::MessageTable table(db);
    std::vector<hxy_im::message> ret = table.range("会话ID1",stime,etime);
    for(const auto& r : ret)
    {
        std::cout<<r.message_id()<<std::endl;
        std::cout<<r.session_id()<<std::endl;
        std::cout<<r.user_id()<<std::endl;
        std::cout<<boost::posix_time::to_simple_string(r.create_time())<<std::endl;
    }
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //初始化odb工厂mysql连接池，创建连接对象
    hxy_im::ODBFactory factory;
    std::shared_ptr<odb::database> db = factory.create("root","123456","hxy_im","127.0.0.1","utf8",0,1);

    //test_append(db);
    //test_remove(db);
    //test_recent(db);
    test_range(db);
    return 0;
}