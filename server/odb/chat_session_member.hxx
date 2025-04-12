//会话成员表 odb映射表 -- 用于生成用户在服务端存储的信息
#pragma once
#include <string>
#include <cstddef>
//#include <boost/date_time/posix_time/posix_time.hpp>
#include <odb/core.hxx>
#include <odb/nullable.hxx>

namespace hxy_im
{
    #pragma db object table("chat_session_member")
    class ChatSessionMember
    {
        public:
            ChatSessionMember(){}
            ChatSessionMember(const std::string& _session_id,const std::string& _user_id)
            :_session_id(_session_id),_user_id(_user_id){}
            ~ChatSessionMember(){}

            std::string session_id(){return _session_id;}
            void session_id(const std::string& ssid){_session_id = ssid;}

            std::string user_id(){return _user_id;}
            void user_id(const std::string& uid){_user_id = uid;}
            
        private:
            friend class odb::access;
            #pragma db id auto
            unsigned long _id;  
            #pragma db type("varchar(64)") index
            std::string _session_id;   //会话id -- 对于的文件名
            #pragma db type("varchar(64)")
            std::string _user_id;   //用户id -- 对于的文件名
    };
}