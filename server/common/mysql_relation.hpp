#pragma once
#include "mysql.hpp"
#include "relation.hxx"
#include "relation-odb.hxx"


namespace hxy_im
{    
    class RelationTable
    {
        public:
            using ptr = std::shared_ptr<RelationTable>;
            RelationTable(const std::shared_ptr<odb::core::database>& db):_db(db){}
            ~RelationTable(){}
            //新增用户关系
            bool append(const std::string& uid,const std::string& pid)
            {
                try{
                    Relation rel1(uid,pid);
                    Relation rel2(pid,uid);
                    odb::transaction trans (_db->begin());
                    _db->persist(rel1);
                    _db->persist(rel2);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("新增用户关系数据信息失败：{}:{}-{}!",
                        uid,pid,e.what());
                    return false;
                }
                return true;
            }
            //移除用户关系
            bool remove(const std::string& uid,const std::string& pid)
            {
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<Relation> query;
                    typedef odb::result<Relation> result;
                    _db->erase_query<Relation>(query::user_id == uid && query::peer_id == pid);
                    _db->erase_query<Relation>(query::user_id == pid && query::peer_id == uid);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("删除会话所有信息失败：{}:{}!",uid,e.what());
                    return false;
                }
                return true;
            }
            //判断用户和会话成员是非是好友
            bool exists(const std::string& uid,const std::string& pid)
            {
                typedef odb::query<Relation> query;
                typedef odb::result<Relation> result;
                result r;
                bool flag = false;
                try{
                    odb::transaction trans (_db->begin());
                    r = _db->query<Relation>(query::user_id == uid && query::peer_id == pid);
                    flag = !r.empty();
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("判断用户ID和peerid失败：{}-{}:{}!",uid,pid,e.what());
                    return flag;
                }
                return flag;
            }
            //获取用户关联的好友信息
            std::vector<std::string> friends(const std::string& uid)
            {
                std::vector<std::string> res;
                typedef odb::query<Relation> query;
                typedef odb::result<Relation> result;
                ;
                bool flag = false;
                try{
                    odb::transaction trans (_db->begin());
                    result r(_db->query<Relation>(query::user_id == uid));
                    for(auto it = r.begin();it != r.end();++it)
                    {
                        res.push_back(it->peer_id());
                    }
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("获取好友信息失败失败：{}:{}!",uid,e.what());
                    return res;
                }
                return res;
            }
        private:
            std::shared_ptr<odb::core::database> _db;
    };

}