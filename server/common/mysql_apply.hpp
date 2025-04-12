#pragma once
#include "mysql.hpp"
#include "friend_apply.hxx"
#include "friend_apply-odb.hxx"


namespace hxy_im
{    
    class FriendApplyTable
    {
        public:
            using ptr = std::shared_ptr<FriendApplyTable>;
            FriendApplyTable(const std::shared_ptr<odb::core::database>& db):_db(db){}
            ~FriendApplyTable(){}
            // 新增好友申请事件：申请的时候新增
            bool append(FriendApply& fa)
            {
                try{
                    odb::transaction trans (_db->begin());
                    _db->persist(fa);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("新增好友申请数据信息失败：{}:{}-{}!",
                        fa.user_id(),fa.event_id(),e.what());
                    return false;
                }
                return true;
            }
            bool exists(const std::string& uid,const std::string& pid)
            {
                typedef odb::query<FriendApply> query;
                typedef odb::result<FriendApply> result;
                result r;
                bool flag = false;
                try{
                    odb::transaction trans (_db->begin());
                    r = _db->query<FriendApply>(query::user_id == uid && query::peer_id == pid);
                    flag = !r.empty();
                    LOG_DEBUG("{} - {} 好友事件数量：{}", uid, pid, r.size());
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("判断用户ID和peerid失败：{}-{}:{}!",uid,pid,e.what());
                    return flag;
                }
                return flag;
            }
            // 删除好友申请事件：处理完毕（同意/拒绝）的时候删除
            bool remove(const std::string& uid,const std::string& pid)
            {
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<FriendApply> query;
                    typedef odb::result<FriendApply> result;
                    _db->erase_query<FriendApply>(query::user_id == uid && query::peer_id == pid);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("删除好友申请事件失败：{}:{}!",uid,e.what());
                    return false;
                }
                return true;
            }
            // 获取指定用户的所有待处理事件及关联申请者用户信息（连接用户表）
            std::vector<std::string> friends(const std::string& uid)
            {
                std::vector<std::string> res;
                typedef odb::query<FriendApply> query;
                typedef odb::result<FriendApply> result;
                bool flag = false;
                try{
                    odb::transaction trans (_db->begin());
                    //当前的uid是被申请者的用户ID
                    result r(_db->query<FriendApply>(query::peer_id == uid));
                    for(auto it = r.begin();it != r.end();++it)
                    {
                        res.push_back(it->user_id());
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