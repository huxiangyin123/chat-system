#pragma once
#include "mysql.hpp"
#include "chat_session_member.hxx"
#include "chat_session_member-odb.hxx"

namespace hxy_im
{    
    class ChatSessionMemberTable
    {
        public:
            using ptr = std::shared_ptr<ChatSessionMemberTable>;
            ChatSessionMemberTable(const std::shared_ptr<odb::core::database>& db):_db(db){}
            //单会话对象添加
            bool append(ChatSessionMember& csn){
                try{
                    odb::transaction trans (_db->begin());
                    _db->persist(csn);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("新增会话失败：{}-{}-{}!",csn.session_id(),csn.user_id(),e.what());
                    return false;
                }
                return true;
            }
            //多会话对象添加
            bool append(std::vector<ChatSessionMember>& csn){
                try{
                    odb::transaction trans (_db->begin());
                    for(auto& c : csn)
                    {
                        _db->persist(c);
                    }
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("新增多个会话失败：{}-{}-{}!",csn.size(),e.what());
                    return false;
                }
                return true;
            }
            //删除一个会话对象
            bool remove(ChatSessionMember& csn){
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<ChatSessionMember> query;
                    typedef odb::result<ChatSessionMember> result;
                    _db->erase_query<ChatSessionMember>(query::user_id == csn.user_id() 
                            && query::session_id == csn.session_id());
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("删除一个会话对象失败：{}-{}:{}!",csn.user_id(),csn.session_id(),e.what());
                    return false;
                }
                return true;
            }
            //删除全部会话成员
            bool remove(const std::string& ssid){
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<ChatSessionMember> query;
                    typedef odb::result<ChatSessionMember> result;
                    _db->erase_query<ChatSessionMember>(query::session_id == ssid);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("删除会话会话成员失败：{}-{}!",ssid,e.what());
                    return false;
                }
                return true;
            }
            //从数据库中获取一个会话对象
            std::vector<std::string> session(const std::string& ssid){
                std::vector<std::string> res;
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<ChatSessionMember> query;
                    typedef odb::result<ChatSessionMember> result;
                    result r(_db->query<ChatSessionMember>(query::session_id ==ssid));
                    for(result::iterator it(r.begin());it != r.end();++it)
                    {
                        res.push_back(it->user_id());
                    }
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("删除一个会话对象失败：{}-{}-{}!",ssid,e.what());
                    return res;
                }
                return res;
            }
        private:
            std::shared_ptr<odb::core::database> _db;
    };
}