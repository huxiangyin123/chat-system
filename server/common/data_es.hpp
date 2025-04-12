/*
    提供es用户数据操作接口的使用，简化操作，建立索引、插入数据、查找数据
*/

#include"icsearch.hpp"
#include"user.hxx"
#include"logger.hpp"
#include"message.hxx"

namespace hxy_im
{
    class ElastiSearchFactory
    {
        public:
        static std::shared_ptr<elasticlient::Client> create(const std::vector<std::string>& url)
        {
            return std::make_shared<elasticlient::Client>(url);
        }
    };

    class ESUser
    {
        public:
            using ptr = std::shared_ptr<ESUser>;
            ESUser(const std::shared_ptr<elasticlient::Client>& es_client):_es_client(es_client)
            {}
            bool createIndex()
            {
                bool ret = ESIndex(_es_client,"user")
                    .append(_uid_key,"keyword","standard",true)
                    .append(_name_key)
                    .append(_phone_key,"keyword","standard",true)
                    .append(_desc_key,"keyword","standard",false)
                    .append(_avatar_key,"keyword","standard",false)
                    .create();
                if(ret == false)
                {
                    LOG_ERROR("索引创建失败~");
                    return false;
                }
                LOG_DEBUG("索引创建成功");
                return true;
            }
            bool appendData(
                const std::string& user_id,
                const std::string& nickname,
                const std::string& phone,
                const std::string& description,
                const std::string& avatar_id
            ){
                auto ret =ESInsert(_es_client,"user")
                    .append(_uid_key,user_id)
                    .append(_name_key,nickname)
                    .append(_phone_key,phone)
                    .append(_desc_key,description)
                    .append(_avatar_key,avatar_id)
                    .insert(user_id);
                if(ret == false)
                {
                    LOG_ERROR("新增数据失败！");
                    return false;
                }
                LOG_DEBUG("新增索引成功");
                return true;
            }
            std::vector<hxy_im::User> search(const std::string& key,const std::vector<std::string> uidlist)
            {
                std::vector<hxy_im::User> users;
                Json::Value json_user = ESSearch (_es_client,"user")
                .append_should_match(_uid_key+".keyword",key)
                .append_should_match(_phone_key+".keyword",key)
                .append_should_match(_name_key,key)
                .append_must_not_terms(_uid_key+".keyword",uidlist)
                .Search();
                if(json_user.isArray() == false)
                {
                    LOG_ERROR("数据为空或者数据不是数组类型");
                    return users;
                }
                LOG_DEBUG("检索的条数为：{}",json_user.size());
                for(int i = 0;i<json_user.size();i++)
                {
                    hxy_im::User user;
                    user.user_id(json_user[i]["_source"][_uid_key].asString());
                    user.description(json_user[i]["_source"][_desc_key].asString());
                    user.phone(json_user[i]["_source"][_phone_key].asString());
                    user.nickname(json_user[i]["_source"][_name_key].asString());
                    user.avatar_id(json_user[i]["_source"][_avatar_key].asString());
                    users.push_back(user);
                }
                return users;
            }
        private:
            const std::string _uid_key = "user_id";     //用户id
            const std::string _desc_key = "description";  //用户签名信息
            const std::string _phone_key = "phone";     //用户手机号
            const std::string _name_key = "nickname";   //用户昵称
            const std::string _avatar_key = "avatar_id";    //用户头像id
            std::shared_ptr<elasticlient::Client> _es_client;  
    };

    class ESmessage
    {
        public:
            using ptr = std::shared_ptr<ESmessage>;
            ESmessage(const std::shared_ptr<elasticlient::Client>& es_client):_es_client(es_client)
            {}
            bool createIndex()
            {
                bool ret = ESIndex(_es_client,"message")
                    .append(_user_id,"keyword","standard",false)
                    .append(_message_id,"keyword","standard",false)
                    .append(_create_time,"long","standard",false)
                    .append(_chat_session_id,"keyword","standard",true)
                    .append(_content)
                    .create();
                if(ret == false)
                {
                    LOG_ERROR("消息信息索引创建失败~");
                    return false;
                }
                LOG_DEBUG("消息信息索引创建成功");
                return true;
            }
            bool appendData(
                const std::string& user_id,
                const std::string& message_id,
                const Json::Int& create_time,
                const std::string& chat_session_id,
                const std::string& content
            ){
                auto ret =ESInsert(_es_client,"message")
                    .append(_user_id,user_id)
                    .append(_message_id,message_id)
                    .append(_create_time,create_time)
                    .append(_chat_session_id,chat_session_id)
                    .append(_content,content)
                    .insert(user_id);
                if(ret == false)
                {
                    LOG_ERROR("消息数据插入/更新失败");
                    return false;
                }
                LOG_DEBUG("消息数据插入/更新成功");
                return true;
            }
            bool remove(const std::string &mid) {
                bool ret = ESRemove(_es_client, "message").remove(mid);
                if (ret == false) {
                    LOG_ERROR("消息数据删除失败!");
                    return false;
                }
                LOG_INFO("消息数据删除成功!");
                return true;
            }
            std::vector<hxy_im::message> search(const std::string& key,const std::string& ssid)
            {
                std::vector<hxy_im::message> msg;
                Json::Value json_user = ESSearch (_es_client,"message")
                .append_must_term(_chat_session_id+".keyword",ssid)
                .append_must_match(_content,key)
                .Search();
                if(json_user.isArray() == false)
                {
                    LOG_ERROR("数据为空或者数据不是数组类型");
                    return msg;
                }
                LOG_DEBUG("检索的条数为：{}",json_user.size());
                for(int i = 0;i<json_user.size();i++)
                {
                    hxy_im::message message;
                    message.user_id(json_user[i]["_source"][_user_id].asString());
                    message.message_id(json_user[i]["_source"][_message_id].asString());
                    message.create_time(
                        boost::posix_time::ptime(
                            boost::posix_time::from_time_t(
                                json_user[i]["_source"][_create_time].asInt64()
                            )
                        )
                    );
                    message.session_id(json_user[i]["_source"][_chat_session_id].asString());
                    message.message_content(json_user[i]["_source"][_content].asString());
                    msg.push_back(message);
                }
                return msg;
            }
        private:
            const std::string _user_id = "user_id";     //用户id
            const std::string _message_id = "message_id";  //用户签名信息
            const std::string _create_time = "create_time";     //用户手机号
            const std::string _chat_session_id = "chat_session_id";   //用户昵称
            const std::string _content = "content";    //用户头像id
            std::shared_ptr<elasticlient::Client> _es_client;
    };

}