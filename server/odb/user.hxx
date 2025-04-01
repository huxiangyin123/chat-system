//用户信息 odb映射表 -- 用于生成用户在服务端存储的信息
#pragma once
#include <string>
#include <cstddef>
//#include <boost/date_time/posix_time/posix_time.hpp>
#include <odb/core.hxx>
#include <odb/nullable.hxx>

namespace hxy_im
{
#pragma db object table("user")
class User
{
    public:
        User(){}
        //用户登录的时候可以通过 -- 用户ID + 用户昵称 + 用户密码
        User(const std::string& user_id,const std::string& nickname,const std::string& passwd):
        _user_id(user_id),_nickname(nickname),_passwd(passwd)
        {}

        //用户登录还可以通过 -- 用户ID + 用户手机号登录
        User(const std::string& user_id,const std::string& phone):
        _user_id(user_id),_nickname(user_id),_phone(phone)
        {}

        ~User(){}
        void user_id(const std::string& val){_user_id = val;}
        std::string user_id(){return _user_id;}

        void nickname(const std::string& val){_nickname = val;}
        std::string nickname(){
            if(_nickname) return *_nickname;
            return std::string();
        }

        void description(const std::string& val){_description = val;}
        std::string description(){
            if(_description) return *_description;
            return std::string();
        }

        void passwd(const std::string& val){_passwd = val;}
        std::string passwd(){
            if(_passwd) return *_passwd;
            return std::string();
        }

        void phone(const std::string& val){_phone = val;}
        std::string phone(){
            if(_phone) return *_phone;
            return std::string();
        }

        void avatar_id(const std::string& val){_avatar_id = val;}
        std::string avatar_id(){
            if(_avatar_id) return *_avatar_id;
            return std::string();
        }
    private:
        friend class odb::access;
        #pragma db id auto
        unsigned long _id;  
        #pragma db type("varchar(64)") index unique
        std::string _user_id;   //用户id -- 对于的文件名
        #pragma db type("varchar(64)") index unique
        odb::nullable<std::string> _nickname;   //用户昵称

        odb::nullable<std::string> _description;  //用户签名
        #pragma db type("varchar(64)")
        odb::nullable<std::string> _passwd; //用户密码
        #pragma db type("varchar(64)") index unique
        odb::nullable<std::string> _phone; //用户手机号
        #pragma db type("varchar(64)")
        odb::nullable<std::string> _avatar_id; //用户头像id
};
}
//odb -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time person.hxx

