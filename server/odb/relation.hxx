//用户关系 odb映射表 -- 生成用户关联的好友会话ID
#pragma once
#include <string>
#include <cstddef>
#include <odb/core.hxx>
#include <odb/nullable.hxx>

namespace hxy_im
{
    #pragma db object table("relation")
    class Relation
    {
        public:
            Relation(){}
            Relation(std::string uid,std::string pid)
            :_user_id(uid),_peer_id(pid){}

            void user_id(const std::string& val){_user_id = val;}
            std::string user_id(){return _user_id;}

            void peer_id(const std::string& val){_peer_id = val;}
            std::string peer_id(){return _peer_id;}

        private:
            friend class odb::access;
            #pragma db id auto
            unsigned long _id;  
            #pragma db type("varchar(64)") index
            std::string _user_id;
            #pragma db type("varchar(64)")
            std::string _peer_id;
    };

}
//odb -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time person.hxx