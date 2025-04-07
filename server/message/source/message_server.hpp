// 消息存储子服务服务器模块
#pragma once
#include <brpc/server.h> //brpc框架头文件
#include <butil/logging.h>

#include "logger.hpp"  //日志系统模块封装
#include "mysql_message.hpp"     //消息转发mysql模块封装
#include "data_es.hpp"
#include "channel.hpp"
#include "etcd.hpp"    //服务注册模块封装
#include "rabbitmq.hpp"

#include "user.pb.h"
#include "base.pb.h" //protobuf框架代码
#include "file.pb.h" //protobuf框架代码
#include "message.pb.h" //protobuf框架代码

namespace hxy_im
{
    class MsgStorageServiceImpl : public hxy_im::MsgStorageService
    {
        public:
            MsgStorageServiceImpl(
                const std::shared_ptr<elasticlient::Client>& es_message_client,
                const std::string& file_service_name,
                const std::string& user_service_name,
                const ServiceManager::ptr& mm_channel,
                const std::shared_ptr<odb::core::database>& mysql_client,
                const MQClient::ptr& mq_client)
                :_es_message_client(std::make_shared<ESmessage>(es_message_client)),
                _file_service_name(file_service_name),
                _user_service_name(user_service_name),_mm_channel(mm_channel),
                _mysql_message_client(std::make_shared<MessageTable>(mysql_client)),
                _mq_client(mq_client)
            {
                _es_message_client->createIndex();  //创建索引
            }
            ~MsgStorageServiceImpl() {}
            virtual void GetHistoryMsg(google::protobuf::RpcController *controller,
                            const ::hxy_im::GetHistoryMsgReq *request,
                            ::hxy_im::GetHistoryMsgRsp *response,
                            ::google::protobuf::Closure *done)
            {
                brpc::ClosureGuard rpc_guard(done); 
                auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                    response->set_request_id(request_id);
                    response->set_success(false);
                    response->set_errmsg(errmsg);
                    return;
                };
                // 1. 从请求中，获取会话 ID， 要获取的消息的起始时间与结束时间。
                    std::string rid = request->request_id();
                    std::string ssid = request->chat_session_id();
                    boost::posix_time::ptime stime = boost::posix_time::from_time_t(request->start_time());
                    boost::posix_time::ptime etime = boost::posix_time::from_time_t(request->over_time());
                // 2. 访问数据库，从数据库中按时间进行范围查询，获取消息简略信息（
                //      消息 ID，会话 ID，消息类型，产生时间，发送者用户 ID，文本消息内容，文件消息元信息）
                auto msg_lists = _mysql_message_client->range(ssid,stime,etime);
                if(msg_lists.empty() == true)
                {
                    LOG_ERROR("{} 按时间范围获取数据信息错误{}:{}-{}",rid,ssid,request->start_time(),request->over_time());
                    return resp_err_ret(rid,"按时间范围获取数据信息错误");
                }
                // 3. 循环构造完整消息（从用户子服务获取消息的发送者用户信息，从文件子服务获取文件/语音/图片数据）
                //从文件子服务获取file_id的数据内容
                std::unordered_set<std::string> file_id_lists;
                for(const auto& msg_list : msg_lists)
                {
                    if(msg_list.file_id().empty()) continue;
                    LOG_DEBUG("需要获取文件内容的fid:{}",msg_list.file_id());
                    file_id_lists.insert(msg_list.file_id());
                }
                std::unordered_map<std::string,std::string> file_content_map;
                auto ret = _GetFile(rid,file_id_lists,file_content_map);
                if(!ret)
                {
                    LOG_ERROR("{} 向文件子服务获取批量文件内容失败{}",rid,ssid);
                    return resp_err_ret(rid,"向文件子服务获取批量文件内容失败");
                }
                //从用户子服务中获取用户数据
                std::unordered_set<std::string> user_id_lists;
                for(const auto& msg_list:msg_lists)
                {
                    user_id_lists.insert(msg_list.user_id());
                }
                std::unordered_map<std::string,UserInfo> user_info_map;
                ret = _GetUserInfo(rid,user_id_lists,user_info_map);
                if(!ret)
                {
                    LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,ssid);
                    return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
                }
                // 4. 组织响应返回给网关服务器。
                response->set_request_id(rid);
                response->set_success(true);
                for(const auto& msg_list : msg_lists)
                {
                    auto message_info = response->add_msg_list();   //获取一个msg_list*对象
                    message_info->set_message_id(msg_list.message_id());
                    message_info->set_chat_session_id(msg_list.session_id());
                    message_info->set_timestamp(boost::posix_time::to_time_t(msg_list.create_time()));
                    message_info->mutable_sender()->CopyFrom(user_info_map[msg_list.user_id()]);
                    switch(msg_list.message_type())
                    {
                        case MessageType::STRING:       //文本文件数据
                        message_info->mutable_message()->set_message_type(MessageType::STRING);
                        message_info->mutable_message()->mutable_string_message()->set_content(msg_list.message_content());
                        break;
                        case MessageType::IMAGE:    //图像文件数据
                        message_info->mutable_message()->set_message_type(MessageType::IMAGE);
                        message_info->mutable_message()->mutable_image_message()->set_file_id(msg_list.file_id());
                        message_info->mutable_message()->mutable_image_message()->set_image_content(file_content_map[msg_list.file_id()]);    
                        break;
                        case MessageType::FILE:     //文件数据
                        message_info->mutable_message()->set_message_type(MessageType::FILE);
                        message_info->mutable_message()->mutable_file_message()->set_file_id(msg_list.file_id());
                        message_info->mutable_message()->mutable_file_message()->set_file_size(msg_list.file_size());
                        message_info->mutable_message()->mutable_file_message()->set_file_name(msg_list.file_name());
                        message_info->mutable_message()->mutable_file_message()->set_file_contents(file_content_map[msg_list.file_id()]);
                        break;
                        case MessageType::SPEECH:   //语音文件数据
                        message_info->mutable_message()->set_message_type(MessageType::SPEECH);
                        message_info->mutable_message()->mutable_speech_message()->set_file_id(msg_list.file_id());
                        message_info->mutable_message()->mutable_speech_message()->set_file_contents(file_content_map[msg_list.file_id()]);
                        break;
                        default:
                        LOG_ERROR("消息类型错误！！");
                        return;
                    }
                }
                return;
            }
            virtual void GetRecentMsg(google::protobuf::RpcController *controller,
                const ::hxy_im::GetRecentMsgReq *request,
                ::hxy_im::GetRecentMsgRsp *response,
                ::google::protobuf::Closure *done)
            {
                brpc::ClosureGuard rpc_guard(done);
                auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                    response->set_request_id(request_id);
                    response->set_success(false);
                    response->set_errmsg(errmsg);
                    return;
                };
                // 1. 从请求中，获取会话 ID， 要获取的消息数量
                std::string rid = request->request_id();
                std::string ssid = request->chat_session_id();
                int count = request->msg_count();
                // 2. 访问数据库，从数据库中按时间排序，获取指定数量的消息简略信息（
                //     消息 ID，会话 ID，消息类型，产生时间，发送者用户 ID，文本消息内容，文件消息元信息）
                std::vector<message> msg_lists = _mysql_message_client->recent(ssid,count); 
                if(msg_lists.empty() == true)
                {
                    response->set_request_id(rid);
                    response->set_success(true);
                    return ;
                }
                // 3. 循环构造完整消息（从用户子服务获取消息的发送者用户信息，从文件子服务获取文件/语音/图片数据）
                //从文件子服务获取file_id的数据内容
                std::unordered_set<std::string> file_id_lists;
                for(const auto& msg_list : msg_lists)
                {
                    if(msg_list.file_id().empty()) continue;
                    LOG_DEBUG("需要获取文件内容的fid:{}",msg_list.file_id());
                    file_id_lists.insert(msg_list.file_id());
                }
                std::unordered_map<std::string,std::string> file_content_map;
                auto ret = _GetFile(rid,file_id_lists,file_content_map);
                if(!ret)
                {
                    LOG_ERROR("{} 向文件子服务获取最近指定数量文件内容失败{}",rid,ssid);
                    return resp_err_ret(rid,"向文件子服务获取最近指定数量文件内容失败");
                }
                //从用户子服务中获取用户数据
                std::unordered_set<std::string> user_id_lists;
                for(const auto& msg_list:msg_lists)
                {
                    user_id_lists.insert(msg_list.user_id());
                }
                std::unordered_map<std::string,UserInfo> user_info_map;
                ret = _GetUserInfo(rid,user_id_lists,user_info_map);
                if(!ret)
                {
                    LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,ssid);
                    return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
                }
                // 4. 组织响应返回给网关服务器。
                response->set_request_id(rid);
                response->set_success(true);
                for(const auto& msg_list : msg_lists)
                {
                    auto message_info = response->add_msg_list();   //获取一个msg_list*对象
                    message_info->set_message_id(msg_list.message_id());
                    message_info->set_chat_session_id(msg_list.session_id());
                    message_info->set_timestamp(boost::posix_time::to_time_t(msg_list.create_time()));
                    message_info->mutable_sender()->CopyFrom(user_info_map[msg_list.user_id()]);
                    switch(msg_list.message_type())
                    {
                        case MessageType::STRING:       //文本文件数据
                        message_info->mutable_message()->set_message_type(MessageType::STRING);
                        message_info->mutable_message()->mutable_string_message()->set_content(msg_list.message_content());
                        break;
                        case MessageType::IMAGE:    //图像文件数据
                        message_info->mutable_message()->set_message_type(MessageType::IMAGE);
                        message_info->mutable_message()->mutable_image_message()->set_file_id(msg_list.file_id());
                        message_info->mutable_message()->mutable_image_message()->set_image_content(file_content_map[msg_list.file_id()]);    
                        break;
                        case MessageType::FILE:     //文件数据
                        message_info->mutable_message()->set_message_type(MessageType::FILE);
                        message_info->mutable_message()->mutable_file_message()->set_file_id(msg_list.file_id());
                        message_info->mutable_message()->mutable_file_message()->set_file_size(msg_list.file_size());
                        message_info->mutable_message()->mutable_file_message()->set_file_name(msg_list.file_name());
                        message_info->mutable_message()->mutable_file_message()->set_file_contents(file_content_map[msg_list.file_id()]);
                        break;
                        case MessageType::SPEECH:   //语音文件数据
                        message_info->mutable_message()->set_message_type(MessageType::SPEECH);
                        message_info->mutable_message()->mutable_speech_message()->set_file_id(msg_list.file_id());
                        message_info->mutable_message()->mutable_speech_message()->set_file_contents(file_content_map[msg_list.file_id()]);
                        break;
                        default:
                        LOG_ERROR("消息类型错误！！");
                        return;
                    }
                }
                return;        
            }
            virtual void MsgSearch(google::protobuf::RpcController *controller,
                const ::hxy_im::MsgSearchReq *request,
                ::hxy_im::MsgSearchRsp *response,
                ::google::protobuf::Closure *done)
            {
                brpc::ClosureGuard rpc_guard(done); 
                auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                    response->set_request_id(request_id);
                    response->set_success(false);
                    response->set_errmsg(errmsg);
                    return;
                };
                // 1. 从请求中，获取会话 ID， 搜索关键字。
                std::string rid = request->request_id();
                std::string ssid = request->chat_session_id();
                std::string wkey = request->search_key();
                // 2. 基于封装的 ES 客户端，访问 ES 服务器进行文本消息搜索（以消息内容进行搜索，
                //     以会话 ID 进行过滤），从 ES 服务器获取到消息简息（消息 ID，会话 ID， 文本消息内容）。
                auto msg_lists = _es_message_client->search(wkey,ssid); 
                if(msg_lists.empty() == true)
                {
                    LOG_ERROR("{} 向es服务器获取文本数据错误{}:{}",rid,ssid,wkey);
                    return resp_err_ret(rid,"向es服务器获取文本数据错误");
                }
                // 3. 循环从数据库根据消息 ID 获取消息简息（
                //     消息 ID，消息类型，会话 ID，发送者ID，产生时间，文本消息内容，文件消息元数据）。
                //从用户子服务中获取用户数据
                std::unordered_set<std::string> user_id_lists;
                for(const auto& msg_list : msg_lists)
                {
                    user_id_lists.insert(msg_list.user_id());
                }
                std::unordered_map<std::string,UserInfo> user_info_map;
                auto ret = _GetUserInfo(rid,user_id_lists,user_info_map);
                if(!ret)
                {
                    LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,ssid);
                    return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
                }
                // 4. 组织响应返回给网关服务器。
                response->set_request_id(rid);
                response->set_success(true);
                for(const auto& msg_list : msg_lists)
                {
                    auto message_info = response->add_msg_list();   //获取一个msg_list*对象
                    message_info->set_message_id(msg_list.message_id());
                    message_info->set_chat_session_id(msg_list.session_id());
                    message_info->set_timestamp(boost::posix_time::to_time_t(msg_list.create_time()));
                    message_info->mutable_sender()->CopyFrom(user_info_map[msg_list.user_id()]);
                    message_info->mutable_message()->set_message_type(MessageType::STRING);
                    message_info->mutable_message()->mutable_string_message()->set_content(msg_list.message_content());
                }
                return;      
            }

            void onMessage(const char* str,size_t sz)
            {
                //消费消息队列数据 -- 对消息转发子服务传入的数据进行处理
                //1. 对取出的数据进行反序列化
                MessageInfo MsgInfo;  //数据取出后会组织成MessageInfo结构
                auto ret = MsgInfo.ParseFromArray(str,sz);
                if(!ret)
                {
                    LOG_ERROR("rabbitmq数据反序列化失败");
                    return;
                }
                //2. 分文件类型执行不同的处理方式
                std::string file_name,file_id,content;
                unsigned long file_size;
                switch(MsgInfo.message().message_type())
                {
                    case MessageType::STRING:
                        //处理文本消息 -- 添加到es搜索引擎当中
                        content = MsgInfo.message().string_message().content();
                        ret = _es_message_client->appendData(
                            MsgInfo.sender().user_id(),
                            MsgInfo.message_id(),
                            MsgInfo.timestamp(),
                            MsgInfo.chat_session_id(),
                            content
                        );
                        if(!ret)
                        {
                            LOG_ERROR("文本消息向存储引擎进行存储失败！");
                            return;
                        }
                        break;
                    //处理除文本信息外的数据文件 -- 调用文件存储子服务，进行文件上传到文件子服务存储
                    case MessageType::IMAGE:
                    {
                        const auto& msg = MsgInfo.message().image_message();
                        ret = _PutFile("",msg.image_content(),msg.image_content().size(),file_id);
                        if(!ret)
                        {
                            LOG_ERROR("图像文件上传文件子服务器失败");
                            return;
                        }
                    }
                        break;
                    case MessageType::FILE:
                    {
                        const auto& msg = MsgInfo.message().file_message(); 
                        file_name = MsgInfo.message().file_message().file_name();       
                        file_size = MsgInfo.message().file_message().file_size();
                        ret = _PutFile(file_name,msg.file_contents(),file_size,file_id);
                        if(!ret)
                        {
                            LOG_ERROR("文件信息文件上传文件子服务器失败");
                            return;
                        }
                    }
                        break;
                    case MessageType::SPEECH:
                    {
                        const auto& msg = MsgInfo.message().speech_message(); 
                        ret = _PutFile("",msg.file_contents(),msg.file_contents().size(),file_id);
                        if(!ret)
                        {
                            LOG_ERROR("语音文件上传文件子服务器失败");
                            return;
                        }
                    }
                        break;
                    default:
                        LOG_ERROR("消息类型错误！");
                        return;
                }
                //3. 将文件元数据存储到mysql数据库中
                    //不存在的字段内容传空值即可
                message msg(
                    MsgInfo.message_id(),
                    MsgInfo.chat_session_id(),
                    MsgInfo.sender().user_id(),
                    MsgInfo.message().message_type(),
                    boost::posix_time::from_time_t(MsgInfo.timestamp())
                );
                msg.message_content(content);
                msg.file_name(file_name);
                msg.file_id(file_id);
                msg.file_size(file_size);

                ret = _mysql_message_client->append(msg);
                if(!ret)
                {
                    LOG_ERROR("消息mysql文件存储失败");
                    return;
                }
            }
            private:
            //向用户子服务获取多个用户信息接口
            bool _GetUserInfo(const std::string& request_id,
                const std::unordered_set<std::string>& user_id_lists,
                std::unordered_map<std::string,UserInfo>& user_info_map)
            {
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("{} 文件子服务信道不存在:{}",request_id,_user_service_name);
                    return false;
                }
                UserService_Stub stub(channel.get());
                GetMultiUserInfoReq req;
                GetMultiUserInfoRsp rsp;
                req.set_request_id(request_id);
                for(const auto& user_id : user_id_lists)
                {
                    req.add_users_id(user_id);
                }

                brpc::Controller cntl;
                stub.GetMultiUserInfo(&cntl,&req,&rsp,nullptr);
                if(cntl.Failed() == true|| rsp.success() == false)
                {
                    LOG_ERROR("{} 用户子服务调用rpc请求失败{}",request_id,cntl.ErrorText());
                    return false;
                }
                auto begin = rsp.users_info().begin();
                for(;begin!=rsp.users_info().end();++begin)
                {
                    user_info_map.insert(std::make_pair(begin->first,begin->second));
                }
                return true;
            }
            //向文件子服务获取多个文件信息接口
            bool _GetFile(const std::string& request_id,
                const std::unordered_set<std::string>& file_id_lists,
                std::unordered_map<std::string,std::string>& file_content_map)
            {
                auto channel = _mm_channel->choose(_file_service_name);
                if(!channel)
                {
                    LOG_ERROR("{} 文件子服务信道不存在:{}",request_id,_file_service_name);
                    return false;
                }
                FileService_Stub stub(channel.get());
                GetMultiFileReq req;
                GetMultiFileRsp rsp;
                req.set_request_id(request_id);
                for(const auto& file_id : file_id_lists)
                {
                    req.add_file_id_list(file_id);
                }

                brpc::Controller cntl;
                stub.GetMultiFile(&cntl,&req,&rsp,nullptr);
                if(cntl.Failed() == true|| rsp.success() == false)
                {
                    LOG_ERROR("{} 文件子服务调用rpc请求失败{}",request_id,cntl.ErrorText());
                    return false;
                }
                auto begin = rsp.file_data().begin();
                for(;begin!=rsp.file_data().end();++begin)
                {
                    file_content_map.insert(std::make_pair(begin->first,begin->second.file_content()));
                }
                return true;
            }
            //向文件子服务上传单个文件信息
            bool _PutFile(const std::string& file_name,
                const std::string&content,
                const unsigned long& file_size,
                std::string& file_id)
            {   
                //进行rpc信道选择，调用对应文件子服务接口
                auto channel = _mm_channel->choose(_file_service_name);
                if(!channel)
                {
                    LOG_ERROR("{} 文件子服务信道不存在:{}",file_name,_file_service_name);
                    return false;
                }
                FileService_Stub stub(channel.get());
                PutSingleFileReq req;
                PutSingleFileRsp rsp;
                req.mutable_file_data()->set_file_name(file_name);  //内部调用上传文件不需要session_id
                req.mutable_file_data()->set_file_size(file_size);  //上传文件在内部自动生成存储文件名
                req.mutable_file_data()->set_file_content(content);

                brpc::Controller cntl;
                stub.PutSingleFile(&cntl,&req,&rsp,nullptr);
                if(cntl.Failed() == true|| rsp.success() == false)
                {
                    LOG_ERROR("{} 文件子服务调用rpc请求失败{}-{}",file_name,
                        file_size,cntl.ErrorText());
                    return false;
                }
                file_id = rsp.file_info().file_id();    //只需要提取存储的文件id信息存储到mysql中即可
                return true;
            }
        private:
            std::string _file_service_name;     //file子服务发现路径
            std::string _user_service_name;     //user子服务发现路径
            ServiceManager::ptr _mm_channel;    //rpc调用客户端对象
            MessageTable::ptr _mysql_message_client;   //会话消息存储表mysql客户端管理对象
            ESmessage::ptr _es_message_client;   //es搜索引擎数据存储
            MQClient::ptr _mq_client;    //rabbitmq消息队列客户端对象
    };

    class MessageServer
    {
    public:
        using ptr = std::shared_ptr<MessageServer>;
        MessageServer(const Discovery::ptr& discovery_client,
                     const Registry::ptr &rclient,
                     const std::shared_ptr<brpc::Server> &brpc_server)
            : _discovery_client(discovery_client), _registry_client(rclient), _brpc_server(brpc_server)
        {
        }
        ~MessageServer() {}

        // 搭建rpc服务器，启动服务器
        void start()
        {
            _brpc_server->RunUntilAskedToQuit();
        }
    private:
        Discovery::ptr _discovery_client;   //服务发现客户端
        Registry::ptr _registry_client;     //服务注册客户端
        std::shared_ptr<brpc::Server> _brpc_server; //rpc原程调用客户端
    };
    //语音转换服务器建造者模式 -- 建造服务器需要的对象，管理建造顺序
    class MessageServerBuilder
    {
    public:
        MessageServerBuilder() {}
        ~MessageServerBuilder() {}
        
        //构建es搜索引擎客户端对象
        void make_es_message_object(const std::vector<std::string>& url)
        {
            _es_client = ElastiSearchFactory::create(url);
        }

        // 构造消息队列客户端对象
        void make_rabbitMQ_object(const std::string &user,
                                const std::string &passwd,
                                const std::string &host_port,
                                const std::string &exchange_name,
                                const std::string &queue_name,
                                const std::string &binding_key)
        {
            _queue_name = queue_name;
            _mq_client = std::make_shared<MQClient>(user,passwd,host_port);
            _mq_client->declareComponents(exchange_name,queue_name,binding_key);
        }

        // 构造服务注册客户端对象
        void make_registry_object(const std::string &reg_host,
                             const std::string &server_name,
                             const std::string &access_host)
        {
            _registry_client = std::make_shared<Registry>(reg_host);
            _registry_client->registry(server_name,access_host);
        }

        // 构造mysql客户端对象
        void make_mysql_object(const std::string& user,
            const std::string& passwd,
            const std::string& db,
            const std::string& host,  
            const std::string& cset,
            int port,
            int conn_pool_num)
        {
            _mysql_client = ODBFactory::create(user,passwd,db,host,cset,port,conn_pool_num);
        }
        
        // 构造服务发现客户端&信道管理对象
        void make_discovery_object(const std::string &reg_host,
            const std::string &base_server_name,
            const std::string &file_server_name,
            const std::string &user_service_name)
        {
            _user_service_name = user_service_name;
            _file_service_name = file_server_name;
            _mm_channel = std::make_shared<ServiceManager>();
            _mm_channel->delard(file_server_name);
            _mm_channel->delard(user_service_name);
            LOG_DEBUG("设置文件子服务为需添加管理的子服务：{}", _file_service_name);
            LOG_DEBUG("设置用户子服务为需添加管理的子服务：{}", user_service_name);
            auto put_ch = std::bind(&ServiceManager::OnServiceOnline,_mm_channel.get(),std::placeholders::_1,std::placeholders::_2);
            auto del_ch = std::bind(&ServiceManager::OnServiceOffline,_mm_channel.get(),std::placeholders::_1,std::placeholders::_2);
            _discovery_client = std::make_shared<Discovery>(reg_host,base_server_name,put_ch,del_ch);
        }

        // 构建rpc服务器对象
        void make_rpc_object(uint16_t port, int32_t timeout, uint8_t num_threads)
        {
            if (!_es_client)
            {
                LOG_ERROR("es搜索引擎客户端未初始化成功");
                abort();
            }
            if (!_mysql_client)
            {
                LOG_ERROR("mysql客户端未初始化成功");
                abort();
            }
            if (!_mq_client)
            {
                LOG_ERROR("rabbitmq客户端未初始化成功");
                abort();
            }
            if (!_mm_channel)
            {
                LOG_ERROR("信道管理客户端未初始化成功");
                abort();
            }
            
            _brpc_server = std::make_shared<brpc::Server>();
            //向rpc服务器添加心得服务处理对象
            MsgStorageServiceImpl* messageserver = new MsgStorageServiceImpl(
                _es_client,_file_service_name,_user_service_name,_mm_channel,
                _mysql_client,_mq_client
            ); 
            //业务逻辑处理对象添加到rpc调用的时候不能是在栈上的，在栈上会在执行完当前函数的时候自动释放了
            //所有在设置  AddService 的时候需要SERVER_OWNS_SERVICE，将这个业务对象交给服务器管理释放
            auto ret = _brpc_server->AddService(messageserver,brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
            if(ret == -1)
            {
                LOG_ERROR("新增服务失败！！");
                abort();
            }
            //4.启动服务器
            brpc::ServerOptions options;
            options.idle_timeout_sec = timeout;  //连接空闲超时时间 -- 超时后连接会被自动关闭
            options.num_threads = num_threads;    //设置io线程数量
            ret = _brpc_server->Start(port,&options);
            if(ret == -1)
            {
                LOG_ERROR("语音识别rpc服务器启动失败");
                abort();
            }

            //消息队列订阅信息，调用处理的回调函数
            auto callback = std::bind(&MsgStorageServiceImpl::onMessage,messageserver,
                std::placeholders::_1,std::placeholders::_2);
            _mq_client->consume(_queue_name,callback);
        }
        MessageServer::ptr build()
        {
            if (!_discovery_client)
            {
                LOG_ERROR("服务发现客户端未初始化成功");
                abort();
            }
            if (!_registry_client)
            {
                LOG_ERROR("服务注册客户端未初始化成功");
                abort();
            }
            if (!_brpc_server)
            {
                LOG_ERROR("brpc客户端未初始化成功");
                abort();
            }
            MessageServer::ptr messageserver = std::make_shared<MessageServer>(
                _discovery_client,_registry_client,_brpc_server);
            return messageserver;
        }
    private:
        Discovery::ptr _discovery_client;   //服务发现客户端
        Registry::ptr _registry_client;     //服务注册客户端
        std::shared_ptr<brpc::Server> _brpc_server; //rpc原程调用客户端

        ServiceManager::ptr _mm_channel;    //rpc调用客户端对象

        std::string _user_service_name;
        std::string _file_service_name;     //user子服务发现路径
        std::shared_ptr<odb::core::database> _mysql_client;   //聊天会话表mysql客户端管理对象

        MQClient::ptr _mq_client;    //rabbitmq消息队列客户端对象

        std::string _queue_name;
        std::shared_ptr<elasticlient::Client> _es_client;    //es搜索引擎数据存储
    };
}
