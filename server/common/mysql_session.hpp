#pragma once
#include "mysql.hpp"
#include "chat_session.hxx"
#include "chat_session-odb.hxx"
#include "mysql_chat_session_member.hpp"

//在多人聊天中，舍弃了群的概念，添加了聊天会话的概念，因为会话既可以是两人
// 单聊会话，也可以是多人聊天会话，这样就可以统一管理了

namespace hxy_im
{    
    class ChatSessionTable
    {
        public:
            using ptr = std::shared_ptr<ChatSessionTable>;
            ChatSessionTable(const std::shared_ptr<odb::core::database>& db):_db(db){}
            ~ChatSessionTable(){}
            //新增聊天会话信息
            bool append(ChatSession& css){
                try{
                    odb::transaction trans (_db->begin());
                    _db->persist(css);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("新增聊天会话数据信息失败：{}!",e.what());
                    return false;
                }
                return true;
            }
            //删除指定会话信息
            bool remove(const std::string &ssid){
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<ChatSession> query;
                    typedef odb::result<ChatSession> result;
                    _db->erase_query<ChatSession>(query::chat_session_id == ssid);

                    typedef odb::query<ChatSessionMember> cquery;
                    _db->erase_query<ChatSessionMember>(cquery::session_id == ssid);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("删除好友申请事件失败：{}:{}!",ssid,e.what());
                    return false;
                }
                return true;
            }
            bool remove(const std::string &uid,const std::string &pid){
                //单聊会话的删除 -- 根据单聊会话的两个成员
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<SingleChatSession> query;
                    typedef odb::result<SingleChatSession> result;
                    //当前的uid是被申请者的用户ID
                    auto res = _db->query_one<SingleChatSession>(
                        query::csm1::user_id == uid &&
                        query::csm2::user_id == pid &&
                        query::css::chat_session_type == ChatSessionType::SINGLE
                    );
                    std::string ssid = res->chat_session_id;
                    typedef odb::query<ChatSession> cquery;
                    _db->erase_query<ChatSession>(cquery::chat_session_id == ssid);

                    typedef odb::query<ChatSessionMember> squery;
                    _db->erase_query<ChatSessionMember>(squery::session_id == ssid);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("获取指定会话ID信息失败：{}-{}:{}!",uid,pid,e.what());
                    return false;
                }
                return true;
            }
            //通过会话ID获取会话的详细信息
            std::shared_ptr<ChatSession> select(const std::string &ssid){
                std::shared_ptr<ChatSession> res;
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<ChatSession> query;
                    typedef odb::result<ChatSession> result;
                    //当前的uid是被申请者的用户ID
                    res.reset(_db->query_one<ChatSession>(query::chat_session_id == ssid));
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("获取指定会话ID信息失败：{}:{}!",ssid,e.what());
                    return res;
                }
                return res;
            }
            //通过用户ID获取所有的单聊会话信息
            std::vector<SingleChatSession> singleSelect(const std::string &uid)
            {
                std::vector<SingleChatSession> res;
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<SingleChatSession> query;
                    typedef odb::result<SingleChatSession> result;
                    //当前的uid是被申请者的用户ID
                    result r(_db->query<SingleChatSession>(
                        query::css::chat_session_type == ChatSessionType::SINGLE &&
                        query::csm1::user_id == uid &&
                        query::csm2::user_id != query::csm1::user_id
                    ));
                    for(auto it = r.begin();it != r.end();++it)
                    {
                        res.push_back(*it);
                    }
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("获取uid单聊所有好友失败：{}:{}!",uid,e.what());
                    return res;
                }
                return res;
            }
            //通过用户ID获取所有群聊会话信息
            std::vector<GroupChatSession> groupSelect(const std::string &uid)
            {
                std::vector<GroupChatSession> res;
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<GroupChatSession> query;
                    typedef odb::result<GroupChatSession> result;
                    //当前的uid是被申请者的用户ID
                    result r(_db->query<GroupChatSession>(
                        query::csm::user_id == uid &&
                        query::css::chat_session_type == ChatSessionType::GROUP
                    ));
                    for(auto it = r.begin();it != r.end();++it)
                    {
                        res.push_back(*it);
                    }
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("获取uid所有群聊信息失败失败：{}:{}!",uid,e.what());
                    return res;
                }
                return res;
            }
            
        private:
            std::shared_ptr<odb::core::database> _db;
    };

}