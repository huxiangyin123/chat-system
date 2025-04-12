//会话信息 odb映射表 -- 生成用户关联的好友会话ID
#pragma once
#include <string>
#include <cstddef>
#include <odb/core.hxx>
#include <odb/nullable.hxx>
#include "chat_session_member.hxx"

namespace hxy_im
{

    enum ChatSessionType
    {
        SINGLE = 1,
        GROUP = 2
    };

    #pragma db object table("chatsession")
    class ChatSession
    {
        public:
            ChatSession(){}
            ChatSession(
                const std::string& ssid,
                const std::string& session_name,
                const ChatSessionType& session_type
            ):
            _chat_session_id(ssid),_chat_session_name(session_name),_chat_session_type(session_type)
            {}

            void chat_session_id(const std::string& val){_chat_session_id = val;}
            std::string chat_session_id(){return _chat_session_id;}

            void chat_session_name(const std::string& val){_chat_session_name = val;}
            std::string chat_session_name(){return _chat_session_name;}

            void chat_session_type(const ChatSessionType& val){_chat_session_type = val;}
            ChatSessionType chat_session_type(){return _chat_session_type;}

        private:
            friend class odb::access;
            #pragma db id auto
            unsigned long _id;  
            #pragma db type("varchar(64)") index unique
            std::string _chat_session_id;
            #pragma db type("varchar(64)")
            std::string _chat_session_name;
            #pragma db type("tinyint")
            ChatSessionType _chat_session_type;  // 1 表示单聊  2 表示群聊
    };

    //使用多表联查的方式 查找当前用户id所包含的所有好友会话id
    //使用到了聊天会话表 和 聊天会话成员表  
    //通过两个表中共有的ssid 联表操作 提供同个id中包含的userid
    // select session_name,user_id from chat_session css 
    //      join chat_session_member csm1 on csm1.session_id == css.session_id and csm1.user_id = uid
    //      join chat_session_member csm2 on csm2.session_id == css.session_id and csm2.user_id !=  csm1.user_id
    //      where css.chat_session_type == 1

#pragma db view object(ChatSession = css) \
                object(ChatSessionMember = csm1 : csm1::_session_id == css::_chat_session_id)\
                object(ChatSessionMember = csm2 : csm2::_session_id == css::_chat_session_id)\
                query((?))
struct SingleChatSession
{
    #pragma db column(css::_chat_session_id)
    std::string chat_session_id;
    #pragma db column(csm2::_user_id)
    std::string frient_id;
};

#pragma db view object(ChatSession = css) \
                object(ChatSessionMember = csm : csm::_session_id == css::_chat_session_id)\
                query((?))
struct GroupChatSession
{
    #pragma db column(css::_chat_session_id)
    std::string chat_session_id;
    #pragma db column(css::_chat_session_name)
    std::string chat_session_name;
};

}