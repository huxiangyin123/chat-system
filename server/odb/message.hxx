//消息存储表 odb映射表 -- 用于生成用户在服务端存储的信息
#pragma once
#include <string>
#include <cstddef>
#include <odb/core.hxx>
#include <odb/nullable.hxx>
#include <boost/date_time/posix_time/posix_time.hpp>

namespace hxy_im
{
    #pragma db object table("message")
    class message
    {
        public:
            message(){}
            message(const std::string& mid,
                const std::string& ssid,
                const std::string& uid,
                const unsigned char message_type,
                const boost::posix_time::ptime& time):
                _message_id(mid),_session_id(ssid),
                _user_id(uid),_message_type(message_type),
                _create_time(time){}
            ~message(){}

            std::string message_id() const{return _message_id;}
            void message_id(const std::string& val){_message_id = val;}

            std::string session_id()const{return _session_id;}
            void session_id(const std::string& val){_session_id = val;}

            std::string user_id()const{return _user_id;}
            void user_id(const std::string& val){_user_id = val;}

            unsigned char message_type()const{return _message_type;}
            void message_type(unsigned char val){_message_type = val;}

            boost::posix_time::ptime create_time()const{return _create_time;}
            void create_time(const boost::posix_time::ptime& val){_create_time = val;}

            std::string message_content()const{
                if(!_message_content) return std::string();
                return *_message_content;
            }
            void message_content(const std::string& val){_message_content = val;}

            std::string file_name()const{
                if(!_file_name) return std::string();
                return *_file_name;
            }
            void file_name(const std::string& val){_file_name = val;}

            std::string file_id()const{
                if(!_file_id) return 0;
                return *_file_id;
            }
            void file_id(const std::string& val){_file_id = val;}

            unsigned long file_size()const{
                if(!_file_size) return 0;
                return *_file_size;
            }
            void file_size(unsigned long val){_file_size = val;}

        private:
            friend class odb::access;
            #pragma db id auto
            unsigned long _id;
            #pragma db type("varchar(64)") index unique
            std::string _message_id;   //会话id -- 对于的文件名
            #pragma db type("varchar(64)") index
            std::string _session_id;
            #pragma db type("varchar(64)")
            std::string _user_id;
            unsigned char _message_type;  //消息发送类型 -- 1 文本消息类型 2 图片文件类型 3 文件类型 4 语音文件类型
            #pragma db type("TIMESTAMP")
            boost::posix_time::ptime _create_time;

            odb::nullable<std::string> _message_content;  //只存储文本消息 不能存放其他类型消息
            #pragma db type("varchar(64)")
            odb::nullable<std::string> _file_id; //存放除了文本文件的消息 一个表数据中文本文件和其他文件是互斥
            #pragma db type("varchar(64)")
            odb::nullable<std::string> _file_name;  // 文件名称字段 -- 只针对文件类型数据
            odb::nullable<unsigned long> _file_size;    //文件大小字段 -- 只针对文件类型数据
    };
}

//odb -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time person.hxx