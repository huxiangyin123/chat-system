#include <iostream>
#include <memory>
#include <odb/database.hxx>
#include <odb/mysql/database.hxx>
#include "user.hxx"
#include "user-odb.hxx"
#include "../../../common/logger.hpp"
#include "../../../common/mysql_data.hpp"
#include<gflags/gflags.h>

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,0,"这是日志的输出等级限定,默认为debug");

void test_insert(const std::shared_ptr<odb::database>& db)
{
    std::shared_ptr<hxy_im::User> user1 = std::make_shared<hxy_im::User>("用户ID1","昵称1","123456");
    std::shared_ptr<hxy_im::User> user2 = std::make_shared<hxy_im::User>("用户ID2","112233445566");
    hxy_im::userTable table(db);
    table.insert(user1); 
    table.insert(user2);
}

void test_up_sle_1(const std::shared_ptr<odb::database>& db)
{
    hxy_im::userTable table(db);
    std::shared_ptr<hxy_im::User> user = table.select_by_id("用户ID1");
    user->phone("123456789");
    table.update(user);
}

void test_up_sle_2(const std::shared_ptr<odb::database>& db)
{
    hxy_im::userTable table(db);
    std::shared_ptr<hxy_im::User> user = table.select_by_nickname("用户ID2");
    user->nickname("昵称2");
    table.update(user);
}
void test_up_sle_3(const std::shared_ptr<odb::database>& db)
{
    hxy_im::userTable table(db);
    std::shared_ptr<hxy_im::User> user = table.select_by_phone("112233445566");
    user->passwd("112233");
    table.update(user);
}

void test_mutil_select(const std::shared_ptr<odb::database>& db)
{
    std::vector<std::string> users = {"用户ID1","用户ID2"};
    hxy_im::userTable table(db);
    std::vector<hxy_im::User> user = table.select_mutils_users(users);
    for(auto u : user)
    {
        u.description("我是用户：" + u.user_id());
        table.update(std::make_shared<hxy_im::User>(u));
        
    }
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    //初始化odb工厂mysql连接池，创建连接对象
    hxy_im::ODBFactory factory;
    std::shared_ptr<odb::database> db = factory.create("root","123456","hxy_im","127.0.0.1","utf8",0,1);
    //test_insert(db);
    //test_up_sle_3(db);
    test_mutil_select(db);
    return 0;
}