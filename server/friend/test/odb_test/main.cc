#include<gflags/gflags.h>
#include "mysql_apply.hpp"
#include "mysql_session.hpp"
#include "mysql_relation.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定,默认为debug");

void test_relation(hxy_im::RelationTable& rt)
{
    rt.append("用户ID1","用户ID2");
    rt.append("用户ID3","用户ID1");
    rt.append("用户ID4","用户ID1");
    rt.append("用户ID2","用户ID3");

    std::cout<<rt.exists("用户ID1","用户ID3")<<std::endl;

    std::vector<std::string>ret = rt.friends("用户ID1");
    for(auto u : ret)
    {
        std::cout<<u<<std::endl;
    }

    rt.remove("用户ID2","用户ID3");
}


void test_friend(hxy_im::FriendApplyTable& fat)
{
//     hxy_im::FriendApply fa1("uuid1","用户ID1","用户ID2");
//    fat.append(fa1);
//     hxy_im::FriendApply fa2("uuid2","用户ID1","用户ID3");
//     fat.append(fa2);
//     hxy_im::FriendApply fa3("uuid3","用户ID1","用户ID4");
//     fat.append(fa3);

    hxy_im::FriendApply fa1("uuid4","用户ID2","用户ID1");
    fat.append(fa1);
    hxy_im::FriendApply fa2("uuid5","用户ID3","用户ID1");
    fat.append(fa2);
    hxy_im::FriendApply fa3("uuid6","用户ID4","用户ID1");
    fat.append(fa3);

//     std::cout<<fat.exists("用户ID1","用户ID2")<<std::endl;
//     std::cout<<fat.exists("用户ID2","用户ID1")<<std::endl;

    std::vector<std::string>ret = fat.friends("用户ID1");
    for(auto u : ret)
    {
        std::cout<<u<<std::endl;
    }

    // fat.remove("用户ID1","用户ID4");
}

void test_session(hxy_im::ChatSessionTable& cstb)
{
    // hxy_im::ChatSession cs1("会话ID2","会话名称1",hxy_im::ChatSessionType::SINGLE);
    // cstb.append(cs1);
    // hxy_im::ChatSession cs3("会话ID4","会话名称3",hxy_im::ChatSessionType::SINGLE);
    // cstb.append(cs3);
    // hxy_im::ChatSession cs4("会话ID3","会话名称1",hxy_im::ChatSessionType::SINGLE);
    // cstb.append(cs4);
    // hxy_im::ChatSession cs5("会话ID3","会话名称21",hxy_im::ChatSessionType::GROUP);
    // cstb.append(cs5);
    // hxy_im::ChatSession cs6("会话ID2","会话名称22",hxy_im::ChatSessionType::GROUP);
    // cstb.append(cs6);

    // auto ret1 = cstb.select("会话ID2");
    // std::cout<<ret1->chat_session_id()<<std::endl;
    // std::cout<<ret1->chat_session_name()<<std::endl;
    // std::cout<<ret1->chat_session_type()<<std::endl;

    std::vector<hxy_im::SingleChatSession>ret2 = cstb.singleSelect("7bf1-0bd31e62-0001");
    for(auto r : ret2)
    {    
        std::cout<<r.chat_session_id<<std::endl;
        std::cout<<r.frient_id<<std::endl;
    }

    // std::vector<hxy_im::GroupChatSession>ret3 = cstb.groupSelect("用户ID123");
    // for(auto r : ret3)
    // {    
    //     std::cout<<r.chat_session_id<<std::endl;
    //     std::cout<<r.chat_session_name<<std::endl;
    // }

    //cstb.remove("会话ID3");
    cstb.remove("用户ID4","用户ID5");
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //初始化odb工厂mysql连接池，创建连接对象
    hxy_im::ODBFactory factory;
    std::shared_ptr<odb::database> db = factory.create("root","123456","hxy_im","127.0.0.1","utf8",0,1);

    hxy_im::RelationTable rt(db);
    hxy_im::FriendApplyTable fat(db);
    hxy_im::ChatSessionTable cst(db);
    // test_relation(rt);
    //test_friend(fat);
    test_session(cst);
    return 0;
}