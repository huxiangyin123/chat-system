#include <iostream>
#include <memory>
#include <vector>
#include <odb/database.hxx>
#include <odb/mysql/database.hxx>
#include "user.hxx"
#include "user-odb.hxx"
#include "logger.hpp"

namespace hxy_im
{
    //odb工厂模式 工厂类 -- 生产不同的数据库连接池
    class ODBFactory
    {
        public:
        static std::shared_ptr<odb::core::database> create(
            const std::string& user,
            const std::string& passwd,
            const std::string& db,
            const std::string& host,  
            const std::string& cset,
            int port,
            int conn_pool_num
        )
        {
            std::unique_ptr<odb::mysql::connection_pool_factory> cpf(
                new odb::mysql::connection_pool_factory(conn_pool_num,0));
            std::shared_ptr<odb::core::database> newodb(new odb::mysql::database(
                user,passwd,db,
                host,port,"",
                cset,0,std::move(cpf)));
            return newodb;
        }
    };

    class userTable
    {
        public:
        using ptr = std::shared_ptr<userTable>;
        userTable(const std::shared_ptr<odb::core::database>& db):_db(db){}

        bool insert(const std::shared_ptr<User>& user)
        {
            try{
                odb::transaction trans (_db->begin());
                _db->persist(*user);
                trans.commit();
            }catch(const std::exception& e)
            {
                LOG_ERROR("新增用户失败：{}-{}!",user->nickname(),e.what());
                return false;
            }
            return true;
        }

        bool update(const std::shared_ptr<User>& user){
            try{
                odb::transaction trans (_db->begin());
                _db->update(*user);
                trans.commit();
            }catch(const std::exception& e)
            {
                LOG_ERROR("更新用户失败：{}-{}!",user->nickname(),e.what());
                return false;
            }
            return true;
        }
        std::shared_ptr<User> select_by_nickname(const std::string& name){
            std::shared_ptr<User> res;
            try{
                odb::transaction trans (_db->begin());
                typedef odb::query<User> query;
                typedef odb::result<User> result;
                res.reset(_db->query_one<User>(query::nickname == name));
                trans.commit();
            }catch(const std::exception& e)
            {
                LOG_ERROR("通过昵称查找用户失败：{}-{}!",name,e.what());
            }
            return res;
        }
        std::shared_ptr<User> select_by_phone(const std::string& phone){
            std::shared_ptr<User> res;
            try{
                odb::transaction trans (_db->begin());
                typedef odb::query<User> query;
                typedef odb::result<User> result;
                res.reset(_db->query_one<User>(query::phone == phone));
                trans.commit();
            }catch(const std::exception& e)
            {
                LOG_ERROR("通过手机号查找用户失败：{}-{}!",phone,e.what());
            }
            return res;
        }
        std::shared_ptr<User> select_by_id(const std::string& user_id){
            std::shared_ptr<User> res;
            try{
                odb::transaction trans (_db->begin());
                typedef odb::query<User> query;
                typedef odb::result<User> result;
                res.reset(_db->query_one<User>(query::user_id == user_id));
                trans.commit();
            }catch(const std::exception& e)
            {
                LOG_ERROR("通过手机号查找用户失败：{}-{}!",user_id,e.what());
            }
            return res;
        }
        std::vector<User> select_mutils_users(std::vector<std::string> user_ids){
            //多用户查询语句： select * from User where user_id in ('id1','id2','id3',...)
            std::vector<User> res;
            try{
                odb::transaction trans (_db->begin());
                typedef odb::query<User> query;
                typedef odb::result<User> result;
                std::stringstream ss;
                ss<<"user_id in (";
                for(auto id : user_ids)
                {
                    ss<<"'"<<id<<"',";
                }
                std::string condition = ss.str();
                condition.pop_back(); //去掉最后一个，
                condition.push_back(')');
                result r(_db->query<User>(condition));
                for(auto it = r.begin();it != r.end();++it)
                {
                    res.push_back(*it);
                }
                trans.commit();
            }catch(const std::exception& e)
            {
                LOG_ERROR("通过用户ID批量查找用户失败：{}!",e.what());
            }
            return res;
        }
        private:
        std::shared_ptr<odb::core::database> _db;
    };
}