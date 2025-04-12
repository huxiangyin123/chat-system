#include<gflags/gflags.h>
#include "../../../common/chat_mysql_session_member.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定,默认为debug");

void test_insert(const std::shared_ptr<odb::database>& db)
{
    hxy_im::ChatSessionMemberTable csnt(db);
    std::vector<hxy_im::ChatSessionMember> csns = {{"会话ID2","用户ID2"},
    {"会话ID3","用户ID3"},{"会话ID3","用户ID33"},{"会话ID3","用户ID333"},{"会话ID4","用户ID4"}};
    csnt.append(csns);
}

void test_erase(const std::shared_ptr<odb::database>& db)
{
    hxy_im::ChatSessionMemberTable csnt(db);
    hxy_im::ChatSessionMember csm("会话ID1","用户ID1");
    csnt.remove(csm);
    std::cout<<"删除会话Id1成功"<<std::endl;
}

void test_session(const std::shared_ptr<odb::database>& db)
{
    hxy_im::ChatSessionMemberTable csnt(db);
    hxy_im::ChatSessionMember csm("会话ID1","用户ID1");
    std::vector<std::string>ret = csnt.session("会话ID3");
    for(auto r : ret)
    {
        std::cout<<"会话ID3: "<<r<<std::endl;
    }
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //初始化odb工厂mysql连接池，创建连接对象
    hxy_im::ODBFactory factory;
    std::shared_ptr<odb::database> db = factory.create("root","123456","hxy_im","127.0.0.1","utf8",0,1);
    test_insert(db); 
    test_erase(db);
    test_session(db);
    return 0;
}