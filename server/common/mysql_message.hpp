#pragma once
#include "mysql.hpp"
#include "message.hxx"
#include "message-odb.hxx"

namespace hxy_im
{    
    class MessageTable
    {
        public:
            using ptr = std::shared_ptr<MessageTable>;
            MessageTable(const std::shared_ptr<odb::core::database>& db):_db(db){}
            bool append(message& msg)
            {
                try{
                    odb::transaction trans (_db->begin());
                    _db->persist(msg);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("新增数据信息失败：{}-{}-{}-{}!",
                        msg.message_id(),msg.session_id(),msg.user_id(),e.what());
                    return false;
                }
                return true;
            }
            bool remove(const std::string& ssid)
            {
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<message> query;
                    typedef odb::result<message> result;
                    _db->erase_query<message>(query::session_id == ssid);
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("删除会话所有信息失败：{}:{}!",ssid,e.what());
                    return false;
                }
                return true;
            }
            std::vector<message> recent(const std::string& ssid,int count)
            {
                std::vector<message> res;
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<message> query;
                    typedef odb::result<message> result;
                    //获取最近的count条信息 需要组织一个sql语句 
                    //select * from message where session_id = "ssid" order by create_time desc limit count;
                    std::stringstream ss;
                    ss<<"session_id ='"<<ssid<<"' ";
                    ss<< "order by create_time desc limit "<<count;
                    LOG_DEBUG("组织的语句为：{}",ss.str());
                    result r(_db->query<message>(ss.str()));
                    for(result::iterator it(r.begin());it != r.end();++it)
                    {
                        res.push_back(*it);
                    }
                    std::reverse(res.begin(),res.end());
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("获取多个会话对象数据失败：{}:{}-{}!",ssid,count,e.what());
                    return res;
                }
                return res;
            }
            std::vector<message> range(const std::string& ssid,
                boost::posix_time::ptime& stime,
                boost::posix_time::ptime& etime)
            {
                //获取一段时间区间内的数据
                std::vector<message> res;
                try{
                    odb::transaction trans (_db->begin());
                    typedef odb::query<message> query;
                    typedef odb::result<message> result;
                    result r(_db->query<message>(
                        query::session_id == ssid &&
                        query::create_time >= stime &&
                        query::create_time <= etime));
                    for(result::iterator it(r.begin());it != r.end();++it)
                    {
                        res.push_back(*it);
                    }
                    trans.commit();
                }catch(const std::exception& e)
                {
                    LOG_ERROR("通过时间区间获取多个会话对象数据失败：{}:{}-{}!",
                        boost::posix_time::to_simple_string(stime),
                        boost::posix_time::to_simple_string(etime),
                        e.what());
                }
                return res;
            }

        private:
            std::shared_ptr<odb::core::database> _db;
    };

}