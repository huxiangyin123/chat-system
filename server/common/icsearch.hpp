#pragma once
#include <elasticlient/client.h>
#include <cpr/response.h>
#include "./logger.hpp"
#include <jsoncpp/json/json.h>

namespace hxy_im
{

    bool serialization(const Json::Value &value, std::string &dst)
    {
        Json::StreamWriterBuilder swb;
        std::unique_ptr<Json::StreamWriter> sw(swb.newStreamWriter());
        std::stringstream ss;
        int ret = sw->write(value, &ss);
        if (ret != 0)
        {
            std::cout << "序列化失败！" << std::endl;
            return false;
        }
        dst = ss.str();
        return true;
    }

    bool deserialization(const std::string &ser, Json::Value *val)
    {
        Json::CharReaderBuilder crb;
        std::unique_ptr<Json::CharReader> cr(crb.newCharReader());
        std::string err;
        bool ret = cr->parse(ser.c_str(), ser.c_str() + ser.size(), val, &err);
        if (ret == false)
        {
            std::cout << "反序列化失败！原因：" << err << std::endl;
            return false;
        }
        return true;
    }

    // es 索引类
    class ESIndex
    {
    public:
        ESIndex(std::shared_ptr<elasticlient::Client> client,
                const std::string &name, const std::string &type = "_doc")
            : _client(client), _name(name), _type(type)
        {
            // 创建索引需要的前置类型和字段提前构建好
            Json::Value tokenizer;
            Json::Value ik;
            Json::Value analyzer;
            Json::Value analysis;
            tokenizer["tokenizer"] = "ik_max_word";
            ik["ik"] = tokenizer;
            analyzer["analyzer"] = ik;
            analysis["analysis"] = analyzer;
            _index["settings"] = analysis;
        }
        // 添加字段和映射
        ESIndex &append(const std::string &key,
                        const std::string &type = "text",
                        const std::string &analyzer = "ik_max_word",
                        bool enabled = true)
        {
            Json::Value fields;
            fields["type"] = type;
            fields["analyzer"] = analyzer;
            fields["enabled"] = enabled;
            _properties[key] = fields;
            return *this;
        }
        bool create(const std::string &index_id = "default_index_id")
        {
            Json::Value mappings;
            mappings["dynamic"] = true;
            mappings["properties"] = _properties;
            _index["mappings"] = mappings;

            std::string body;
            bool ret = serialization(_index, body);
            if (ret == false)
            {
                LOG_DEBUG("index序列化失败！");
                return false;
            }
            // LOG_INFO("序列化成功：请求正文：{}",body);
            try
            {
                auto rsp = _client->index(_name, _type, index_id, body);
                if (rsp.status_code < 200 || rsp.status_code >= 300)
                {
                    LOG_DEBUG("创建es索引{}失败,响应码异常{}", _name, rsp.status_code);
                    return false;
                }
            }
            catch (const std::exception &e)
            {
                LOG_DEBUG("创建es索引{}失败:{}", _name, e.what());
                return false;
            }
            return true;
        }

    private:
        std::shared_ptr<elasticlient::Client> _client;
        std::string _name;
        std::string _type;
        Json::Value _properties;
        Json::Value _index;
    };

    // es 插入数据类
    class ESInsert
    {
    public:
        ESInsert(std::shared_ptr<elasticlient::Client> client,
                 const std::string &name, const std::string &type = "_doc")
            : _client(client), _name(name), _type(type)
        {
        }
        template<typename T>
        ESInsert &append(const std::string &key, const T &val)
        {
            _items[key] = val;
            return *this;
        }
        bool insert(const std::string &id = "")
        {
            std::string body;
            bool ret = serialization(_items, body);
            if (ret == false)
            {
                LOG_DEBUG("_items序列化失败！");
                return false;
            }
            // LOG_INFO("序列化成功：请求正文：{}",body);
            try
            {
                auto rsp = _client->index(_name, _type, id, body);
                if (rsp.status_code < 200 || rsp.status_code >= 300)
                {
                    LOG_DEBUG("新增数据{}失败,响应码异常{}", body, rsp.status_code);
                    return false;
                }
            }
            catch (const std::exception &e)
            {
                LOG_DEBUG("新增数据{}失败:{}", body, e.what());
                return false;
            }
            return true;
        }

    private:
        std::string _name;
        std::string _type;
        Json::Value _items;
        std::shared_ptr<elasticlient::Client> _client;
    };

    // es删除数据
    class ESRemove
    {
    public:
        ESRemove(std::shared_ptr<elasticlient::Client> client,
                const std::string &name, const std::string &type = "_doc")
            : _client(client), _name(name), _type(type)
        {
        }
        bool remove(const std::string &id)
        {
            try
            {
                auto rsp = _client->remove(_name, _type, id);
                if (rsp.status_code < 200 || rsp.status_code >= 300)
                {
                    LOG_DEBUG("删除数据{}失败,响应码异常{}", id, rsp.status_code);
                    return false;
                }
            }
            catch (const std::exception &e)
            {
                LOG_DEBUG("删除数据{}失败:{}", _name, e.what());
                return false;
            }
            return true;
        }

    private:
        std::string _name;
        std::string _type;
        std::shared_ptr<elasticlient::Client> _client;
    };

    // es搜索数据
    class ESSearch
    {
    public:
        ESSearch(std::shared_ptr<elasticlient::Client> client,
                 const std::string &name, const std::string &type = "_doc")
            : _client(client), _name(name), _type(type)
        {
        }
        ESSearch &append_must_not_terms(const std::string &key, const std::vector<std::string> &vals)
        {
            Json::Value fields;
            for (const auto &val : vals)
            {
                fields[key].append(val);
            }
            Json::Value terms;
            terms["terms"] = fields;
            _must_not.append(terms);
            return *this;
        }
        ESSearch &append_should_match(const std::string &key, const std::string &val)
        {
            Json::Value fields;
            fields[key] = val;
            Json::Value terms;
            terms["match"] = fields;
            _should.append(terms);
            return *this;
        }
        ESSearch &append_must_term(const std::string &key, const std::string &val)
        {
            Json::Value fields;
            fields[key] = val;
            Json::Value match;
            match["term"] = fields;
            _must.append(match);
            return *this;
        }
        ESSearch &append_must_match(const std::string &key, const std::string &val)
        {
            Json::Value fields;
            fields[key] = val;
            Json::Value match;
            match["match"] = fields;
            _must.append(match);
            return *this;
        }
        Json::Value Search()
        {
            Json::Value cond;
            if (_must_not.empty() == false)
                cond["must_not"] = _must_not;
            if (_should.empty() == false)
                cond["should"] = _should;
            if (_must.empty() == false)
                cond["must"] = _must;
            Json::Value query;
            query["bool"] = cond;
            Json::Value root;
            root["query"] = query;

            std::string body;
            bool ser_ret = serialization(root, body);
            if (ser_ret == false)
            {
                LOG_DEBUG("query序列化失败！");
                return false;
            }
            // LOG_INFO("序列化成功：请求正文：{}",body);
            // 发起请求
            cpr::Response rsp;
            try
            {
                rsp = _client->search(_name, _type, body);
                if (rsp.status_code < 200 || rsp.status_code >= 300)
                {
                    LOG_DEBUG("索引查找数据{}失败,响应码异常{}", body, rsp.status_code);
                    return Json::Value();
                }
            }
            catch (const std::exception &e)
            {
                LOG_DEBUG("索引查找数据{}失败:{}", _name, e.what());
                return Json::Value();
            }
            // 请求回应成功后需要将数据反序列化
            LOG_DEBUG("\n检索响应正文: {}", rsp.text);
            Json::Value search_res;
            bool dser_ret = deserialization(rsp.text, &search_res);
            if (dser_ret == false)
            {
                LOG_DEBUG("索引查找数据{}反序列化失败", rsp.text);
                return Json::Value();
            }
            return search_res["hits"]["hits"];
        }

    private:
        std::string _name;
        std::string _type;
        Json::Value _must_not;
        Json::Value _should;
        Json::Value _must;
        std::shared_ptr<elasticlient::Client> _client;
    };

}