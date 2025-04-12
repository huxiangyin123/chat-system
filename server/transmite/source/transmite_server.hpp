// 语音识别子服务服务器模块
#pragma once
#include <brpc/server.h> //brpc框架头文件
#include <butil/logging.h>

#include "channel.hpp"
#include "etcd.hpp"    //服务注册模块封装
#include "logger.hpp"  //日志系统模块封装
#include "rabbitmq.hpp"
#include "mysql_chat_session_member.hpp"     //消息转发mysql模块封装
#include "transmite.pb.h" //protobuf框架代码


#include "user.pb.h" //protobuf框架代码
#include "base.pb.h" //protobuf框架代码
#include "transmite.pb.h" //protobuf框架代码

namespace hxy_im
{
    class MsgTransmitServiceImpl : public hxy_im::MsgTransmitService
    {
        public:
            MsgTransmitServiceImpl(
                const std::string& user_service_name,
                const ServiceManager::ptr& mm_channel,
                const std::shared_ptr<odb::core::database>& mysql_client,
                const MQClient::ptr& mq_client,
                const std::string &exchange_name,
                const std::string &binding_key
            ):_user_service_name(user_service_name),_mm_channel(mm_channel),
                _mysql_session_client(std::make_shared<ChatSessionMemberTable>(mysql_client)),
                _exchange_name(exchange_name),_binding_key(binding_key),_mq_client(mq_client)
            {}
            
            ~MsgTransmitServiceImpl() {}

            virtual void GetTransmitTarget(google::protobuf::RpcController *controller,
                            const ::hxy_im::NewMessageReq *request,
                            ::hxy_im::GetTransmitTargetRsp *response,
                            ::google::protobuf::Closure *done)
            {
                brpc::ClosureGuard rpc_guard(done);
                auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                    response->set_request_id(request_id);
                    response->set_success(false);
                    response->set_errmsg(errmsg);
                    return;
                };
                // 1. 从请求中取出消息内容，会话 ID， 用户 ID
                std::string rid = request->request_id();
                std::string chat_session_id = request->chat_session_id();  // 聊天会话ID
                std::string user_id = request->user_id();
                MessageContent content = request->message();
                LOG_DEBUG("消息转发接口被调用：{}-{}-{}",rid,chat_session_id,user_id);
                //搭建rpc请求
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("{} 没有合适的信道可选择:{}",rid,_user_service_name);
                    return resp_err_ret(rid,"没有合适的信道可选择");
                }
                LOG_DEBUG("发现用户管理信道成功");
                UserService_Stub stub(channel.get());
                GetUserInfoReq req;
                GetUserInfoRsp rsp;
                req.set_request_id(rid);
                req.set_user_id(user_id);
                // 2. 根据用户 ID 从用户子服务获取当前发送者用户信息
                    //rpc发起请求
                brpc::Controller cntl;
                stub.GetUserInfo(&cntl,&req,&rsp,nullptr);
                if(cntl.Failed() == true|| rsp.success() == false)
                {
                    LOG_ERROR("{} 用户子服务调用rpc请求失败{}-{}",rid,
                        _user_service_name,cntl.ErrorText());
                    return resp_err_ret(rid,"用户子服务调用rpc请求失败");
                }
                LOG_DEBUG("获取用户信息rpc调用成功");
                // 3. 根据消息内容构造完成的消息结构（分配消息 ID，填充发送者信息，填充消息产生时间）
                MessageInfo message;
                message.set_message_id(uuid());
                message.set_chat_session_id(chat_session_id);
                message.set_timestamp(time(nullptr));
                message.mutable_sender()->CopyFrom(rsp.user_info());
                message.mutable_message()->CopyFrom(content);
                //在session_mysql中获取当前chat_session_id所管理的所有会话id
                auto target_lists = _mysql_session_client->session(chat_session_id);
                LOG_DEBUG("获取发送人发送的所有会话对象成功");
                // 4. 将消息序列化后发布到 MQ 消息队列中，让消息存储子服务对消息进行持久化存储
                auto ret = _mq_client->publish(_exchange_name,message.SerializeAsString(),_binding_key);
                if (ret == false) {
                    LOG_ERROR("{} - 持久化消息发布失败：{}:{}:{}！", request->request_id(), cntl.ErrorText(),_exchange_name,_binding_key);
                    return resp_err_ret(request->request_id(), "持久化消息发布失败：!");
                }
                LOG_DEBUG("消息队列发布成功");
                LOG_DEBUG("组织转发消息:{} : {} : {}",message.chat_session_id(),
                        message.sender().nickname(),message.sender().user_id());
                //组织响应返回 注意这部的返回类型是GetTransmitTargetRsp
                response->set_request_id(rid);
                response->set_success(true);
                response->mutable_message()->CopyFrom(message);
                for(auto& id:target_lists)
                {
                    response->add_target_id_list(id);
                    LOG_DEBUG("转发会话对象：{}",id);
                }
                LOG_DEBUG("组织响应成功");
                return;
            }

        private:
            std::string _user_service_name;     //user子服务发现路径
            ServiceManager::ptr _mm_channel;    //rpc调用客户端对象
            ChatSessionMemberTable::ptr _mysql_session_client;   //聊天会话表mysql客户端管理对象
            MQClient::ptr _mq_client;    //rabbitmq消息队列客户端对象
            std::string _exchange_name;
            std::string _binding_key;
    };

    class TransmiteServer
    {
    public:
        using ptr = std::shared_ptr<TransmiteServer>;
        TransmiteServer(const Discovery::ptr& discovery_client,
                     const Registry::ptr &rclient,
                     const std::shared_ptr<brpc::Server> &brpc_server)
            : _discovery_client(discovery_client), _registry_client(rclient), _brpc_server(brpc_server)
        {
        }
        ~TransmiteServer() {}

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
    class TransmiteServerBuilder
    {
    public:
        TransmiteServerBuilder() {}
        ~TransmiteServerBuilder() {}

        // 构造消息队列客户端对象
        void make_rabbitMQ_object(const std::string &user,
                                const std::string &passwd,
                                const std::string &host_port,
                                const std::string &exchange_name,
                                const std::string &queue_name,
                                const std::string &binding_key)
        {
            _exchange_name = exchange_name;
            _binding_key = binding_key;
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
            const std::string &user_server_name)
        {
            _user_service_name = user_server_name;
            _mm_channel = std::make_shared<ServiceManager>();
            _mm_channel->delard(_user_service_name);
            LOG_DEBUG("设置用户子服务为需添加管理的子服务：{}", _user_service_name);
            auto put_ch = std::bind(&ServiceManager::OnServiceOnline,_mm_channel.get(),std::placeholders::_1,std::placeholders::_2);
            auto del_ch = std::bind(&ServiceManager::OnServiceOffline,_mm_channel.get(),std::placeholders::_1,std::placeholders::_2);
            _discovery_client = std::make_shared<Discovery>(reg_host,base_server_name,put_ch,del_ch);
        }

        // 构建rpc服务器对象
        void make_rpc_object(uint16_t port, int32_t timeout, uint8_t num_threads)
        {
            if (!_mysql_client)
            {
                LOG_ERROR("mysql客户端未初始化成功");
                abort();
            }
            if (!_mq_client)
            {
                LOG_ERROR("redis客户端未初始化成功");
                abort();
            }
            if (!_mm_channel)
            {
                LOG_ERROR("信道管理客户端未初始化成功");
                abort();
            }
            
            _brpc_server = std::make_shared<brpc::Server>();
            //向rpc服务器添加心得服务处理对象
            MsgTransmitServiceImpl* transmiteserver = new MsgTransmitServiceImpl(
                _user_service_name,_mm_channel,_mysql_client,_mq_client,_exchange_name,_binding_key
            ); 
            //业务逻辑处理对象添加到rpc调用的时候不能是在栈上的，在栈上会在执行完当前函数的时候自动释放了
            //所有在设置  AddService 的时候需要SERVER_OWNS_SERVICE，将这个业务对象交给服务器管理释放
            auto ret = _brpc_server->AddService(transmiteserver,brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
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
        }
        TransmiteServer::ptr build()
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
            TransmiteServer::ptr transmiteserver = std::make_shared<TransmiteServer>(
                _discovery_client,_registry_client,_brpc_server);
            return transmiteserver;
        }
    private:
        Discovery::ptr _discovery_client;   //服务发现客户端
        Registry::ptr _registry_client;     //服务注册客户端
        std::shared_ptr<brpc::Server> _brpc_server; //rpc原程调用客户端

        ServiceManager::ptr _mm_channel;    //rpc调用客户端对象

        std::string _user_service_name;     //user子服务发现路径
        std::shared_ptr<odb::core::database> _mysql_client;   //聊天会话表mysql客户端管理对象

        MQClient::ptr _mq_client;    //rabbitmq消息队列客户端对象
        std::string _exchange_name;
        std::string _binding_key;
    };
}
