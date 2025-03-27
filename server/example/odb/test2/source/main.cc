#include <iostream>
#include <memory>
#include <odb/database.hxx>
#include <odb/mysql/database.hxx>
#include "student.hxx"
#include "student-odb.hxx"
#include<gflags/gflags.h>

DEFINE_string(ip,"127.0.0.1","这是服务端的监听ip地址，格式为127.0.0.1");
DEFINE_int32(port,0,"这是服务端的端口，默认为8080");
DEFINE_string(db,"TestDB","MySQL默认数据库名");
DEFINE_string(user,"root","MySQL默认用户");
DEFINE_string(pswd,"123456","MySQL密码");
DEFINE_string(cset,"utf8","MySQL默认字符集");
DEFINE_int32(max_pool,3,"mysql最大连接池的数量");

void insert_class(const std::shared_ptr<odb::core::database>& db)
{
    try{
        std::unique_ptr<odb::core::transaction> trans(new odb::core::transaction(db->begin()));
        Classes c1("一年级");
        Classes c2("二年级");
        db->persist(c1);
        db->persist(c2);
        trans->commit();
    }catch(const std::exception& ex)
    {
        std::cout<<ex.what()<<std::endl;
    }
}

void insert_student(const std::shared_ptr<odb::core::database>& db)
{
    try{
        std::unique_ptr<odb::core::transaction> trans(new odb::core::transaction(db->begin()));
        Student s1(1,"张三",18,1);
        Student s2(2,"李四",19,1);
        Student s3(3,"王五",20,1);
        Student s4(4,"赵六",21,2);
        Student s5(5,"田七",22,2);
        Student s6(6,"孙八",23,2);
        db->persist(s1);
        db->persist(s2);
        db->persist(s3);
        db->persist(s4);
        db->persist(s5);
        db->persist(s6);
        trans->commit();
    }catch(const std::exception& ex)
    {
        std::cout<<ex.what()<<std::endl;
    }
}

void update_student(const std::shared_ptr<odb::core::database>& db,Student stu)
{
    try{
        std::unique_ptr<odb::core::transaction> trans(new odb::core::transaction(db->begin()));
        db->update(stu);
        trans->commit();
    }catch(const std::exception& ex)
    {
        std::cout<<ex.what()<<std::endl;
    }
}

Student query_stu(std::shared_ptr<odb::core::database>& db)
{
    Student res;
    try{
        std::unique_ptr<odb::core::transaction> trans(new odb::core::transaction(db->begin()));
        typedef odb::query<Student> query;
        typedef odb::result<Student> result;
        result r(db->query<Student>(query::name == "张三"));
        if(r.size() != 1)
        {
            std::cout<<"查找的数量不对\n";
            return Student();
        }
        res = *r.begin();
        trans->commit();
    }catch(const std::exception& ex)
    {
        std::cout<<"查找人名失败 : "<<ex.what()<<std::endl;
    }
    return res;
}

void delete_Stu(std::shared_ptr<odb::core::database>& db)
{
    try{
        std::unique_ptr<odb::core::transaction> trans(new odb::core::transaction(db->begin()));
        typedef odb::query<Student> query;
        db->erase_query<Student>(query::id == 8);
        trans->commit();
    }catch(const std::exception& ex)
    {
        std::cout<<ex.what()<<std::endl;
    }
}

void class_student(std::shared_ptr<odb::core::database>& db)
{
    try{
        std::unique_ptr<odb::core::transaction> trans(new odb::core::transaction(db->begin()));
        typedef odb::query<Student_Classes> query;
        typedef odb::result<Student_Classes> result;
        result r(db->query<Student_Classes>(query::cls::class_id == 1));
        for(auto it = r.begin();it != r.end();++it)
        {
            std::cout<<"name: "<<it->_name<<" age: "<<*it->_age<<" sn: "<<it->_sn<<" id: "<<it->_id<<" class_name :"<<it->_class_name<<std::endl;
        }
        trans->commit();
    }catch(const std::exception& ex)
    {
        std::cout<<"联合查找失败 : "<<ex.what()<<std::endl;
    }
}

void all_name(std::shared_ptr<odb::core::database>& db)
{
    try{
        std::unique_ptr<odb::core::transaction> trans(new odb::core::transaction(db->begin()));
        typedef odb::query<Student> query;
        typedef odb::result<struct all_name> result;
        result r(db->query<struct all_name>(query::class_id == 1));
        for(auto it = r.begin();it != r.end();++it)
        {
            std::cout<<it->name<<std::endl;
        }
        trans->commit();
    }catch(const std::exception& ex)
    {
        std::cout<<"查找所有名字失败 : "<<ex.what()<<std::endl;
    }
}

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    //创建数据库连接池工厂对象
    std::unique_ptr<odb::mysql::connection_pool_factory> cpf(new odb::mysql::connection_pool_factory(
        FLAGS_max_pool,0
    ));
    //创建mysql连接对象
    std::shared_ptr<odb::core::database> db(new odb::mysql::database(
        FLAGS_user,FLAGS_pswd,FLAGS_db,
        FLAGS_ip,FLAGS_port,"",
        FLAGS_cset,0,std::move(cpf)));
    //数据操作
    //insert_class(db);
    //insert_student(db);
    // auto res = query_stu(db);
    // std::cout<<res.name()<<" "<<*res.age()<<" "<<res.class_id()<<" "<<res.sn()<<std::endl;
    
    // res.age(100);
    // update_student(db,res);
    //delete_Stu(db);
    //class_student(db);
    all_name(db);
    return 0;
}

//main: main.cc student-odb.cxx
//	g++ -o $@ $^ -std=c++17 -lgflags -lodb-mysql -lodb -lodb-boost -lboost_date_time