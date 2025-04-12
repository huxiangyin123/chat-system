#pragma once
#include <iostream>
#include <memory>
#include <vector>
#include <odb/database.hxx>
#include <odb/mysql/database.hxx>
#include "logger.hpp"
#include "util.hpp"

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
}