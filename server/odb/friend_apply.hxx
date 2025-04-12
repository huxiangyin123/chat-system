//好友申请事件 odb映射表 -- 生成用户关联的好友会话ID
#pragma once
#include <string>
#include <cstddef>
#include <odb/core.hxx>
#include <odb/nullable.hxx>

namespace hxy_im
{
    #pragma db object table("friendapply")
    class FriendApply
    {
        public:
            FriendApply(){}
            FriendApply(const std::string& eid,const std::string& uid,const std::string& pid)
            :_event_id(eid),_user_id(uid),_peer_id(pid){}

            void event_id(const std::string& val){_event_id = val;}
            std::string event_id(){return _event_id;}

            void user_id(const std::string& val){_user_id = val;}
            std::string user_id(){return _user_id;}

            void peer_id(const std::string& val){_peer_id = val;}
            std::string peer_id(){return _peer_id;}

        private:
            friend class odb::access;
            #pragma db id auto
            unsigned long _id;  
            #pragma db type("varchar(64)") index unique
            std::string _event_id;  //事件ID
            #pragma db type("varchar(64)") index
            std::string _user_id;
            #pragma db type("varchar(64)") index
            std::string _peer_id;
    };

}