#pragma once
#include <string>
#include <cstddef>
#include <boost/date_time/posix_time/posix_time.hpp>
#include <odb/core.hxx>
#include <odb/nullable.hxx>


#pragma db object
class Student
{
    public:
        Student(){}
        Student(unsigned long sn,const std::string& name,unsigned short age,unsigned long cid):
        _sn(sn),_name(name),_age(age),_class_id(cid)
        {}
        void sn(unsigned long num){_sn = num;}
        unsigned long sn(){return _sn;}

        void name(const std::string& na){_name = na;}
        std::string name(){return _name;}

        void age(unsigned short ag){_age = ag;}
        odb::nullable<unsigned short> age(){return _age;}

        void class_id(unsigned long id){_class_id = id;}
        unsigned long class_id(){return _class_id;}
    private:
        friend class odb::access;
        #pragma db id auto
        unsigned long _id; //学生id
        #pragma db unique
        unsigned long _sn; //学生学号
        std::string _name; //学生姓名
        odb::nullable<unsigned short> _age; //学生年龄
        #pragma db index
        unsigned long _class_id; //教室id
};

#pragma db object
class Classes
{
    public:
        Classes(){}
        Classes(const std::string& class_name):
        _class_name(class_name)
        {}
        void class_id(unsigned long id){_class_id = id;}
        unsigned long class_id(){return _class_id;}
    private:
        friend class odb::access;
        #pragma db id
        unsigned long _class_id; //教室id
        std::string _class_name; //教室名称
};

//查询所有学生信息，并显示班级名称
#pragma db view object(Student=stu) \
                object(Classes=cls : stu::_class_id == cls::_class_id) \
                query((?))
struct Student_Classes
{
    public:
    friend class odb::access;
    #pragma db column(stu::_id)
    unsigned long _id; //学生id
    #pragma db column(stu::_sn)
    unsigned long _sn; //学生学号
    #pragma db column(stu::_name)
    std::string _name; //学生姓名
    #pragma db column(stu::_age)
    odb::nullable<unsigned short> _age; //学生年龄
    #pragma db column(cls::_class_name)
    std::string _class_name; //教室名称
};


//只查学生姓名  （？） 外部调用时传入的过滤条件
#pragma db view query("select name from Student")
struct all_name
{
    public:
    std::string name;
};

//odb -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time student.hxx