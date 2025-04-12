// 入口网关子服务服务器模块

#include <brpc/server.h> //brpc框架头文件
#include <butil/logging.h>

#include "data_redis.hpp" //redis存储模块封装
#include "etcd.hpp"       //服务注册模块封装
#include "logger.hpp"     //日志系统模块封装
#include "channel.hpp"    //信道管理对象封装

#include "connection.hpp"   //长连接客户端管理

#include "user.pb.h" //protobuf框架代码
#include "base.pb.h" //protobuf框架代码
#include "file.pb.h" //protobuf框架代码
#include "message.pb.h" //protobuf框架代码
#include "transmite.pb.h" //protobuf框架代码
#include "friend.pb.h" //protobuf框架代码
#include "speech.pb.h" //protobuf框架代码
#include "gateway.pb.h" //protobuf框架代码
#include "notify.pb.h"  //网关proto文件 用于ws消息主动推送

#include "httplib.h"

namespace hxy_im
{
    #define GET_PHONE_VERIFY_CODE   "/service/user/get_phone_verify_code"
    #define USERNAME_REGISTER       "/service/user/username_register"
    #define USERNAME_LOGIN          "/service/user/username_login"
    #define PHONE_REGISTER          "/service/user/phone_register"
    #define PHONE_LOGIN             "/service/user/phone_login"
    #define GET_USERINFO            "/service/user/get_user_info"
    #define SET_USER_AVATAR         "/service/user/set_avatar"
    #define SET_USER_NICKNAME       "/service/user/set_nickname"
    #define SET_USER_DESC           "/service/user/set_description"
    #define SET_USER_PHONE          "/service/user/set_phone"
    #define FRIEND_GET_LIST         "/service/friend/get_friend_list"
    #define FRIEND_APPLY            "/service/friend/add_friend_apply"
    #define FRIEND_APPLY_PROCESS    "/service/friend/add_friend_process"
    #define FRIEND_REMOVE           "/service/friend/remove_friend"
    #define FRIEND_SEARCH           "/service/friend/search_friend"
    #define FRIEND_GET_PENDING_EV   "/service/friend/get_pending_friend_events"
    #define CSS_GET_LIST            "/service/friend/get_chat_session_list"
    #define CSS_CREATE              "/service/friend/create_chat_session"
    #define CSS_GET_MEMBER          "/service/friend/get_chat_session_member"
    #define MSG_GET_RANGE           "/service/message_storage/get_history"
    #define MSG_GET_RECENT          "/service/message_storage/get_recent"
    #define MSG_KEY_SEARCH          "/service/message_storage/search_history"
    #define NEW_MESSAGE             "/service/message_transmit/new_message"
    #define FILE_GET_SINGLE         "/service/file/get_single_file"
    #define FILE_GET_MULTI          "/service/file/get_multi_file"
    #define FILE_PUT_SINGLE         "/service/file/put_single_file"
    #define FILE_PUT_MULTI          "/service/file/put_multi_file"
    #define SPEECH_RECOGNITION      "/service/speech/recognition"

    class GatewayServer
    {
        public:
            using ptr = std::shared_ptr<GatewayServer>;
            GatewayServer(
                int ws_port,
                int http_port,
                const std::shared_ptr<sw::redis::Redis>& redis_client,
                const Discovery::ptr& discovery_client,
                const ServiceManager::ptr& channel_manager,
                const std::string& file_service_name,
                const std::string& user_service_name,
                const std::string& speech_service_name,
                const std::string& message_service_name,
                const std::string& transmite_service_name,
                const std::string& friend_service_name)
                :_redis_session(std::make_shared<Session>(redis_client)),
                _redis_status(std::make_shared<Status>(redis_client)),
                _discovery_client(discovery_client),
                _mm_channel(channel_manager),
                _file_service_name(file_service_name),
                _user_service_name(user_service_name),
                _speech_service_name(speech_service_name),
                _message_service_name(message_service_name),
                _transmite_service_name(transmite_service_name),
                _friend_service_name(friend_service_name),
                _connections(std::make_shared<Connection>())
            {
                //搭建websocket服务器
                _ws_server.set_access_channels(websocketpp::log::alevel::none);
                _ws_server.init_asio();
                //4. 设置 消息处理/连接握手成功/连接关闭成功 回调函数
                _ws_server.set_open_handler(std::bind(&GatewayServer::OnOpen,this,std::placeholders::_1));
                _ws_server.set_close_handler(std::bind(&GatewayServer::OnClose,this,std::placeholders::_1));
                auto handler = std::bind(&GatewayServer::OnMessage,this,
                    std::placeholders::_1,std::placeholders::_2);
                _ws_server.set_message_handler(handler);
                //5. 启动地址复用
                _ws_server.set_reuse_addr(true);
                //6. 设置监听端口
                _ws_server.listen(ws_port);
                //7. 开始监听
                _ws_server.start_accept();
                LOG_DEBUG("websocket开始监听");
                
                //搭建httplib服务器
                _http_server.Post(GET_PHONE_VERIFY_CODE  , (httplib::Server::Handler)std::bind(&GatewayServer::GetPhoneVerifyCode         , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(USERNAME_REGISTER      , (httplib::Server::Handler)std::bind(&GatewayServer::UserRegister               , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(USERNAME_LOGIN         , (httplib::Server::Handler)std::bind(&GatewayServer::UserLogin                  , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(PHONE_REGISTER         , (httplib::Server::Handler)std::bind(&GatewayServer::PhoneRegister              , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(PHONE_LOGIN            , (httplib::Server::Handler)std::bind(&GatewayServer::PhoneLogin                 , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(GET_USERINFO           , (httplib::Server::Handler)std::bind(&GatewayServer::GetUserInfo                , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(SET_USER_AVATAR        , (httplib::Server::Handler)std::bind(&GatewayServer::SetUserAvatar              , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(SET_USER_NICKNAME      , (httplib::Server::Handler)std::bind(&GatewayServer::SetUserNickname            , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(SET_USER_DESC          , (httplib::Server::Handler)std::bind(&GatewayServer::SetUserDescription         , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(SET_USER_PHONE         , (httplib::Server::Handler)std::bind(&GatewayServer::SetUserPhoneNumber         , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FRIEND_GET_LIST        , (httplib::Server::Handler)std::bind(&GatewayServer::GetFriendList              , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FRIEND_APPLY           , (httplib::Server::Handler)std::bind(&GatewayServer::FriendAdd                  , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FRIEND_APPLY_PROCESS   , (httplib::Server::Handler)std::bind(&GatewayServer::FriendAddProcess           , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FRIEND_REMOVE          , (httplib::Server::Handler)std::bind(&GatewayServer::FriendRemove               , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FRIEND_SEARCH          , (httplib::Server::Handler)std::bind(&GatewayServer::FriendSearch               , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FRIEND_GET_PENDING_EV  , (httplib::Server::Handler)std::bind(&GatewayServer::GetPendingFriendEventList  , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(CSS_GET_LIST           , (httplib::Server::Handler)std::bind(&GatewayServer::GetChatSessionList         , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(CSS_CREATE             , (httplib::Server::Handler)std::bind(&GatewayServer::ChatSessionCreate          , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(CSS_GET_MEMBER         , (httplib::Server::Handler)std::bind(&GatewayServer::GetChatSessionMember       , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(MSG_GET_RANGE          , (httplib::Server::Handler)std::bind(&GatewayServer::GetHistoryMsg              , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(MSG_GET_RECENT         , (httplib::Server::Handler)std::bind(&GatewayServer::GetRecentMsg               , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(MSG_KEY_SEARCH         , (httplib::Server::Handler)std::bind(&GatewayServer::MsgSearch                  , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(NEW_MESSAGE            , (httplib::Server::Handler)std::bind(&GatewayServer::NewMessage                 , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FILE_GET_SINGLE        , (httplib::Server::Handler)std::bind(&GatewayServer::GetSingleFile              , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FILE_GET_MULTI         , (httplib::Server::Handler)std::bind(&GatewayServer::GetMultiFile               , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FILE_PUT_SINGLE        , (httplib::Server::Handler)std::bind(&GatewayServer::PutSingleFile              , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(FILE_PUT_MULTI         , (httplib::Server::Handler)std::bind(&GatewayServer::PutMultiFile               , this, std::placeholders::_1, std::placeholders::_2));
                _http_server.Post(SPEECH_RECOGNITION     , (httplib::Server::Handler)std::bind(&GatewayServer::SpeechRecognition          , this, std::placeholders::_1, std::placeholders::_2));
                
                _http_thread = std::thread([this,http_port](){
                    _http_server.listen("0.0.0.0",http_port);   //服务器启动是一个阻塞的过程 一个main只能有一个服务器 
                });
                _http_thread.detach();
            }
            void ws_server_start()
            {
                //8. 启动服务器
                LOG_DEBUG("websocket启动成功");
                _ws_server.run();
            }
        private:
            // websocket 连接成功的回调函数
            void OnOpen(websocketpp::connection_hdl hdl)
            {
                LOG_DEBUG("客户端发起一个长链接建立");
            } 
            // websocket 连接成功的回调函数
            void OnClose(websocketpp::connection_hdl hdl)
            {
                LOG_DEBUG("客户端长连接准备关闭");
                auto conn = _ws_server.get_con_from_hdl(hdl);
                std::string uid,ssid;
                auto ret = _connections->client(conn,uid,ssid);
                if(!ret)
                {
                    LOG_ERROR("长连接关闭失败，未找到对应的uid和ssid:{}",(size_t)conn.get());
                    return;
                }
                //删除会话管理表中的信息
                _redis_session->remove(ssid);
                //删除状态管理表中的信息
                _redis_status->remove(uid);
                LOG_DEBUG("删除用户登录状态成功");
                //删除长连接管理的映射表中的客户端
                _connections->remove(conn);
                LOG_DEBUG("{}-{}-{} 长连接关闭，清楚缓存数据",ssid,uid,(size_t)conn.get());
                LOG_DEBUG("客户端长连接关闭成功");
            } 
            //长连接保活 每一分钟发一个空包给客户端
            void keepAlive(server_t::connection_ptr conn)
            {
                if(!conn || conn->get_state() != websocketpp::session::state::value::open)
                {
                    LOG_ERROR("非正常连接，结束连接保活");
                    return;
                }
                conn->ping("");
                conn->set_timer(1000,std::bind(&GatewayServer::keepAlive,this,conn));
            }
            // websocket 连接收到消息的回调函数
            void OnMessage(websocketpp::connection_hdl hdl,server_t::message_ptr msg)
            {
                //websocket主要使用在与客户端建立长连接的情况，且是客户端给wb发送第一条信息才开始建立
                //如果在一开始打开的时候 可能是客户端只是登录又退出了 
                //获得通讯连接
                auto conn = _ws_server.get_con_from_hdl(hdl);
                //对请求数据进行反序列化
                ClientAuthenticationReq request;
                auto ret = request.ParseFromString(msg->get_payload());
                //反序列化失败则组织错误响应
                if(ret == false)
                {
                    LOG_ERROR("长连接识别失败,消息反序列化失败");
                    _ws_server.close(hdl,websocketpp::close::status::unsupported_data,"反序列化失败");
                    return;
                }
                //成功则取出请求数据的uid ssid加入到管理当中
                    //从缓存中拿取uid
                std::string ssid = request.session_id();
                auto uid = _redis_session->uid(ssid);  //通过ssid拿去登录的uid
                //连接不存在则关闭连接
                if(!uid)
                {
                    LOG_ERROR("长连接识别失败,未找到对应的uid{}",ssid);
                    _ws_server.close(hdl,websocketpp::close::status::unsupported_data,"未找到对应的uid");
                    return;
                }
                _connections->insert(conn,*uid,ssid);
                LOG_DEBUG("新增用户管理：{}-{}-{}",*uid,ssid,(size_t)conn.get());
                keepAlive(conn);
            }
    
            void GetPhoneVerifyCode(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                PhoneVerifyCodeReq req;
                PhoneVerifyCodeRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetPhoneVerifyCode(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取手机验证码rpc调用失败");
                    return err_msg("获取手机验证码失败");
                }
                LOG_DEBUG("发送手机验证码成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void UserRegister(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                UserRegisterReq req;
                UserRegisterRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.UserRegister(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("用户账号密码注册rpc调用失败");
                    return err_msg("用户账号密码注册失败");
                }
                LOG_DEBUG("用户注册成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void UserLogin(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                UserLoginReq req;
                UserLoginRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.UserLogin(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("用户账号密码登录rpc调用失败");
                    return err_msg("用户账号密码登录失败");
                }
                LOG_DEBUG("用户登录成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void PhoneRegister(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                PhoneRegisterReq req;
                PhoneRegisterRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.PhoneRegister(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("手机号注册rpc调用失败");
                    return err_msg("手机号注册失败");
                }
                LOG_DEBUG("手机号注册成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void PhoneLogin(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                PhoneLoginReq req;
                PhoneLoginRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.PhoneLogin(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("手机号登录rpc调用失败");
                    return err_msg("手机号登录失败");
                }
                LOG_DEBUG("手机号登录成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetUserInfo(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetUserInfoReq req;
                GetUserInfoRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetUserInfo(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取用户信息调用失败");
                    return err_msg("获取用户信息调用失败");
                }
                LOG_DEBUG("获取用户信息成功成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void SetUserAvatar(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                SetUserAvatarReq req;
                SetUserAvatarRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.SetUserAvatar(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("设置用户头像数据失败");
                    return err_msg("设置用户头像数据失败");
                }
                LOG_DEBUG("设置用户头像成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void SetUserNickname(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                SetUserNicknameReq req;
                SetUserNicknameRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.SetUserNickname(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("设置用户名称rpc调用失败");
                    return err_msg("设置用户名称失败");
                }
                LOG_DEBUG("设置用户名称成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void SetUserDescription(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                SetUserDescriptionReq req;
                SetUserDescriptionRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.SetUserDescription(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("设置用户个性签名rpc调用失败");
                    return err_msg("设置用户个性签名失败");
                }
                LOG_DEBUG("设置用户描述信息成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void SetUserPhoneNumber(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                SetUserPhoneNumberReq req;
                SetUserPhoneNumberRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return err_msg("未能发现用户子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.SetUserPhoneNumber(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("设置用户手机号rpc调用失败");
                    return err_msg("设置用户手机号失败");
                }
                LOG_DEBUG("设置用户手机号成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetFriendList(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetFriendListReq req;
                GetFriendListRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetFriendList(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取好友列表rpc调用失败");
                    return err_msg("获取好友列表失败");
                }
                LOG_DEBUG("设置用户列表成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void FriendAdd(const httplib::Request& request,httplib::Response& response)
            {
                //好友申请需要服务端对被申请客户端进行消息推送，也就涉及到了websocket进行信息主动发送
                //组织响应错误信息
                FriendAddReq req;
                FriendAddRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.FriendAdd(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取好友列表rpc调用失败");
                    return err_msg("获取好友列表失败");
                }
                //好友子服务业务接口发现成功后 需要进行判断 当前好友申请是同意还是拒绝
                //并且对端长连接还存在
                std::string rid = req.request_id();
                auto conn = _connections->connection(req.respondent_id());  //获得被申请人的ws客户端
                if(rsp.success() == true && conn)
                {
                    LOG_DEBUG("找到被申请人 {} 长连接，对其进行好友申请通知", req.respondent_id());
                    //组织消息推送结构 -- 由ws主动发送给被申请人
                    auto user_info = _GetUserInfo(rid,*uid);
                    if(!user_info)
                    {
                        LOG_ERROR("获取请求好友信息失败");
                        return err_msg("获取请求好友信息失败");
                    }
                    hxy_im::NotifyMessage nf_msg;
                    nf_msg.set_notify_event_id(rsp.notify_event_id());
                    nf_msg.set_notify_type(NotifyType::FRIEND_ADD_APPLY_NOTIFY);
                    nf_msg.mutable_friend_add_apply()->mutable_user_info()->CopyFrom(user_info->user_info());
                    conn->send(nf_msg.SerializeAsString(), websocketpp::frame::opcode::value::binary);
                }
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void FriendAddProcess(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                FriendAddProcessReq req;
                FriendAddProcessRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.FriendAddProcess(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取好友列表rpc调用失败");
                    return err_msg("获取好友列表失败");
                }
                //处理好友申请同意或者失败需要注意的点：
                //1. 好友申请不同意则直接返回响应 不需要处理
                //2. 好友申请同意需要将同意信息通知给申请人
                //3. 通知完申请人后需要组织双方会话创建通知 -- 申请人通知需要组织被申请人的会话信息 反之
                if(rsp.success() == true)
                {
                    std::string apply_id = req.apply_user_id(); //申请人的user_id
                    std::string process_id = req.user_id(); //被申请人的user_id
                    auto apply_conn = _connections->connection(apply_id);   //获取申请人的ws客户端
                    if (apply_conn) {LOG_DEBUG("找到处理人的长连接！");}
                    else {LOG_DEBUG("未找到处理人的长连接！");}
                    auto process_conn = _connections->connection(process_id); //获取被申请人的ws客户端
                    if (process_conn) {LOG_DEBUG("找到被处理人的长连接！");}
                    else {LOG_DEBUG("找到被处理人的长连接！");}
                    auto apply_info = _GetUserInfo(req.request_id(),apply_id); // 获取申请人的用户信息
                    if(!apply_info)
                    {
                        LOG_ERROR("获取申请人的用户信息失败");
                        return err_msg("获取申请人的用户信息失败");
                    }
                    auto process_info = _GetUserInfo(rsp.request_id(),process_id); // 获取被申请人的用户信息
                    if(!process_info)
                    {
                        LOG_ERROR("获取被申请人的用户信息失败");
                        return err_msg("获取被申请人的用户信息失败");
                    }
                    //将申请结果给申请人通知
                    if(apply_conn)  //申请人客户端还与服务器连接才通知
                    {
                        NotifyMessage nf_msg;
                        nf_msg.set_notify_event_id(req.notify_event_id());
                        nf_msg.set_notify_type(NotifyType::FRIEND_ADD_PROCESS_NOTIFY);
                        auto result = nf_msg.mutable_friend_process_result();
                        result->set_agree(req.agree());
                        result->mutable_user_info()->CopyFrom(process_info->user_info());
                        apply_conn->send(nf_msg.SerializeAsString(),websocketpp::frame::opcode::value::binary);
                        LOG_DEBUG("向申请人返回申请通知");
                    }
                    //判断申请结果是同意的话 需要给双方建立单人会话信息，给双方进行推送对方的信息
                    if(req.agree() == true && apply_conn)
                    {
                        NotifyMessage nf_msg;
                        nf_msg.set_notify_type(NotifyType::CHAT_SESSION_CREATE_NOTIFY);
                        auto new_session_creat = nf_msg.mutable_new_chat_session_info();
                        new_session_creat->mutable_chat_session_info()->set_single_chat_friend_id(process_id);
                        new_session_creat->mutable_chat_session_info()->set_chat_session_id(rsp.new_session_id());
                        new_session_creat->mutable_chat_session_info()->set_chat_session_name(process_info->user_info().nickname());
                        new_session_creat->mutable_chat_session_info()->set_avatar(process_info->user_info().avatar());
                        apply_conn->send(nf_msg.SerializeAsString(),websocketpp::frame::opcode::value::binary);  
                        LOG_DEBUG("对申请人进行会话创建通知！");
                    }
                    if(req.agree() == true && process_conn)
                    {
                        NotifyMessage nf_msg;
                        nf_msg.set_notify_type(NotifyType::CHAT_SESSION_CREATE_NOTIFY);
                        auto new_session_creat = nf_msg.mutable_new_chat_session_info();
                        new_session_creat->mutable_chat_session_info()->set_single_chat_friend_id(apply_id);
                        new_session_creat->mutable_chat_session_info()->set_chat_session_id(rsp.new_session_id());
                        new_session_creat->mutable_chat_session_info()->set_chat_session_name(apply_info->user_info().nickname());
                        new_session_creat->mutable_chat_session_info()->set_avatar(apply_info->user_info().avatar());
                        process_conn->send(nf_msg.SerializeAsString(),websocketpp::frame::opcode::value::binary);
                        LOG_DEBUG("对被申请人进行会话创建通知！");
                    }
                }
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void FriendRemove(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                FriendRemoveReq req;
                FriendRemoveRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.FriendRemove(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("删除好友rpc调用失败");
                    return err_msg("删除好友失败");
                }
                //好友子服务业务接口发现成功后 需要进行判断 当前好友申请是同意还是拒绝
                //并且对端长连接还存在
                std::string rid = req.request_id();
                auto conn = _connections->connection(req.peer_id());  //获得被申请人的ws客户端
                if(rsp.success() == true && conn)
                {
                    LOG_DEBUG("删除人删除被删除人{}", req.peer_id());
                    //组织消息推送结构 -- 由ws主动发送给被申请人
                    auto user_info = _GetUserInfo(rid,*uid);
                    if(!user_info)
                    {
                        LOG_ERROR("获取请求好友信息失败");
                        return err_msg("获取请求好友信息失败");
                    }
                    hxy_im::NotifyMessage nf_msg;
                    nf_msg.set_notify_type(NotifyType::FRIEND_REMOVE_NOTIFY);
                    nf_msg.mutable_friend_remove()->set_user_id(*uid);
                    conn->send(nf_msg.SerializeAsString(), websocketpp::frame::opcode::value::binary);
                }
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void FriendSearch(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                FriendSearchReq req;
                FriendSearchRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.FriendSearch(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("查找好友rpc调用失败");
                    return err_msg("查找好友失败");
                }
                LOG_DEBUG("好友查找成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetPendingFriendEventList(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetPendingFriendEventListReq req;
                GetPendingFriendEventListRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetPendingFriendEventList(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取好友申请事件表rpc调用失败");
                    return err_msg("获取好友申请事件表失败");
                }
                LOG_DEBUG("获取好友请求列表成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetChatSessionList(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetChatSessionListReq req;
                GetChatSessionListRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetChatSessionList(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取聊天会话列表rpc调用失败");
                    return err_msg("获取聊天会话列表失败");
                }
                LOG_DEBUG("获取聊天会话列表成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void ChatSessionCreate(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                ChatSessionCreateReq req;
                ChatSessionCreateRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.ChatSessionCreate(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取聊天会话列表rpc调用失败");
                    return err_msg("获取聊天会话列表失败");
                }
                LOG_DEBUG("群聊会话创建成功");
                if(rsp.success())
                {
                    for(int i = 0;i<req.member_id_list_size();i++)
                    {
                        auto conn = _connections->connection(req.member_id_list(i));  //获得被申请人的ws客户端
                        if(!conn){continue;}
                        LOG_DEBUG("给在线好友 {} 发送群聊成功",req.member_id_list(i));
                        hxy_im::NotifyMessage nf_msg;
                        nf_msg.set_notify_type(NotifyType::CHAT_SESSION_CREATE_NOTIFY);
                        auto new_chat_session = nf_msg.mutable_new_chat_session_info();
                        new_chat_session->mutable_chat_session_info()->CopyFrom(rsp.chat_session_info());
                        conn->send(nf_msg.SerializeAsString(), websocketpp::frame::opcode::value::binary);
                    }
                }
                rsp.clear_chat_session_info();
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetChatSessionMember(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetChatSessionMemberReq req;
                GetChatSessionMemberRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_friend_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FriendService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetChatSessionMember(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取聊天会话列表rpc调用失败");
                    return err_msg("获取聊天会话列表失败");
                }
                LOG_DEBUG("获取会话聊天成员成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetHistoryMsg(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetHistoryMsgReq req;
                GetHistoryMsgRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_message_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::MsgStorageService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetHistoryMsg(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("按时间区间获取消息rpc调用失败");
                    return err_msg("按时间区间获取消息失败");
                }
                LOG_DEBUG("获取历史消息成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetRecentMsg(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetRecentMsgReq req;
                GetRecentMsgRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_message_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::MsgStorageService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetRecentMsg(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取最新消息rpc调用失败");
                    return err_msg("获取最新消息失败");
                }
                LOG_DEBUG("获取最近消息成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void MsgSearch(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                MsgSearchReq req;
                MsgSearchRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_message_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::MsgStorageService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.MsgSearch(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("查找消息rpc调用失败");
                    return err_msg("查找消息失败");
                }
                LOG_DEBUG("消息查找成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetSingleFile(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetSingleFileReq req;
                GetSingleFileRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_file_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FileService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetSingleFile(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("下载单文件rpc调用失败");
                    return err_msg("下载单文件失败");
                }
                LOG_DEBUG("单文件下载成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void GetMultiFile(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                GetMultiFileReq req;
                GetMultiFileRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_file_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FileService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetMultiFile(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("多文件下载rpc调用失败");
                    return err_msg("多文件下载失败");
                }
                LOG_DEBUG("多文件下载成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void PutSingleFile(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                PutSingleFileReq req;
                PutSingleFileRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_file_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FileService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.PutSingleFile(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("单文件上传rpc调用失败");
                    return err_msg("单文件上传失败");
                }
                LOG_DEBUG("单文件上传成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void PutMultiFile(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                PutMultiFileReq req;
                PutMultiFileRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_file_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::FileService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.PutMultiFile(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("多文件上传rpc调用失败");
                    return err_msg("多文件上传失败");
                }
                LOG_DEBUG("多文件上传成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void SpeechRecognition(const httplib::Request& request,httplib::Response& response)
            {
                //组织响应错误信息
                SpeechRecognitionReq req;
                SpeechRecognitionRsp rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_speech_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                //服务发现成功 进行rpc调用
                hxy_im::SpeechService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.SpeechRecognition(&cntl,&req,&rsp,nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("语音转文字rpc调用失败");
                    return err_msg("语音转文字失败");
                }
                LOG_DEBUG("语音识别成功");
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }
            void NewMessage(const httplib::Request& request,httplib::Response& response)
            {
                LOG_DEBUG("收到新消息转发接口被调用");
                //组织响应错误信息
                NewMessageReq req;
                NewMessageRsp rsp;
                GetTransmitTargetRsp target_rsp;
                auto err_msg = [&req,&rsp,&response](const std::string& msg){
                    rsp.set_success(false);
                    rsp.set_errmsg(msg);
                    response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
                };
                // 将请求进行反序列化
                auto ret = req.ParseFromString(request.body);
                if(ret == false)
                {
                    LOG_ERROR("请求内容反序列化失败");
                    return err_msg("请求内容反序列化失败");
                }
                // 进行客户端操作鉴权
                auto uid = _redis_session->uid(req.session_id());
                if(!uid)
                {
                    LOG_ERROR("客户端操作鉴权失败，不存在对应的用户登录码：{}",req.session_id());
                    return err_msg("客户端操作鉴权失败，不存在对应的用户登录码");
                }
                req.set_user_id(*uid);
                //进行好友管理子服务发现
                auto channel = _mm_channel->choose(_transmite_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现好友管理子服务");
                    return err_msg("未能发现好友管理子服务");
                }
                LOG_DEBUG("发现消息转发信道成功");
                //服务发现成功 进行rpc调用
                hxy_im::MsgTransmitService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetTransmitTarget(&cntl,&req,&target_rsp,nullptr);
                LOG_DEBUG("消息转发rpc调用成功");
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取聊天会话列表rpc调用失败");
                    return err_msg("获取聊天会话列表失败");
                }
                LOG_DEBUG("消息转发子服务调用成功：{}",target_rsp.success());
                if(target_rsp.success())
                {
                    for(int i = 0;i<target_rsp.target_id_list_size();i++)
                    {
                        if(target_rsp.target_id_list(i) == *uid) {continue;} //不通知自己
                        auto conn = _connections->connection(target_rsp.target_id_list(i));  //获得被申请人的ws客户端
                        if(!conn){continue;}      
                        LOG_DEBUG("新消息通知成功：被通知人:{}",target_rsp.target_id_list(i));
                        hxy_im::NotifyMessage nf_msg;
                        nf_msg.set_notify_type(NotifyType::CHAT_MESSAGE_NOTIFY);
                        auto new_chat_session = nf_msg.mutable_new_message_info();
                        new_chat_session->mutable_message_info()->CopyFrom(target_rsp.message());
                        conn->send(nf_msg.SerializeAsString(), websocketpp::frame::opcode::value::binary);
                        LOG_DEBUG("通知信息发送成功");
                    }
                }
                rsp.set_request_id(target_rsp.request_id());
                rsp.set_success(target_rsp.success());
                rsp.set_errmsg(target_rsp.errmsg());
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                response.set_content(rsp.SerializeAsString(),"application/x-protbuf");
            }

        private:
            //获取用户信息类内接口
            std::shared_ptr<GetUserInfoRsp> _GetUserInfo(const std::string& rid,const std::string& uid)
            {
                GetUserInfoReq req;
                auto rsp = std::make_shared<GetUserInfoRsp>();
                req.set_request_id(rid);
                req.set_user_id(uid);
                //进行服务发现
                auto channel = _mm_channel->choose(_user_service_name);
                if(!channel)
                {
                    LOG_ERROR("未能发现用户子服务");
                    return rsp;
                }
                //服务发现成功 进行rpc调用
                hxy_im::UserService_Stub stub(channel.get());
                brpc::Controller cntl;  
                stub.GetUserInfo(&cntl,&req,rsp.get(),nullptr);
                //判断rpc调用是非成功 -- 请求失败网关服务器不管，失败原因传给客户端即可
                if(cntl.Failed() == true)
                {
                    LOG_ERROR("获取用户信息调用失败");
                    return rsp;
                }
                
                //rpc调用成功后组织http响应回复 -- 响应放回是放回在http正文当中，且需要进行序列化
                return rsp;
            }

        private:
            Session::ptr _redis_session;
            Status::ptr _redis_status;

            Discovery::ptr _discovery_client;
            ServiceManager::ptr _mm_channel;
            std::string _file_service_name;
            std::string _user_service_name;
            std::string _speech_service_name;
            std::string _message_service_name;
            std::string _transmite_service_name;
            std::string _friend_service_name;

            Connection::ptr _connections;

            server_t _ws_server;
            httplib::Server _http_server;
            std::thread _http_thread;
    };

    class GatewayServerBuilder
    {
        public:
        // 构造redis客户端对象
        void make_redis_object(const std::string& host,
            int port,
            int db,
            bool keep_alive)
        {
            _redis_client = redisFactory::create(host,port,db,keep_alive);
        }

        // 构造服务发现客户端&信道管理对象
        void make_discovery_object(const std::string &reg_host,
            const std::string &base_server_name,
            const std::string &user_server_name,
            const std::string &file_server_name,
            const std::string &message_server_name,
            const std::string &transmite_server_name,
            const std::string &friend_server_name,
            const std::string &speech_server_name)
        {
            _user_service_name      = user_server_name;
            _file_service_name      = file_server_name;
            _message_service_name   = message_server_name;
            _transmite_service_name = transmite_server_name;
            _friend_service_name    = friend_server_name;
            _speech_service_name    = speech_server_name;

            _mm_channels = std::make_shared<ServiceManager>();
            _mm_channels->delard(user_server_name);
            _mm_channels->delard(file_server_name);
            _mm_channels->delard(message_server_name);
            _mm_channels->delard(transmite_server_name);
            _mm_channels->delard(friend_server_name);
            _mm_channels->delard(speech_server_name);
            auto put_ch = std::bind(&ServiceManager::OnServiceOnline,_mm_channels.get(),std::placeholders::_1,std::placeholders::_2);
            auto del_ch = std::bind(&ServiceManager::OnServiceOffline,_mm_channels.get(),std::placeholders::_1,std::placeholders::_2);
            _discovery_client = std::make_shared<Discovery>(reg_host,base_server_name,put_ch,del_ch);
        }
        void make_server_port(int websocket_port, int http_port)
        {
            _wb_port = websocket_port;
            _http_port = http_port;
        }
        GatewayServer::ptr build()
        {
            if (!_discovery_client)
            {
                LOG_ERROR("服务发现客户端未初始化成功");
                abort();
            }
            if (!_mm_channels)
            {
                LOG_ERROR("信道管理模块未初始化成功");
                abort();
            }

            GatewayServer::ptr server = std::make_shared<GatewayServer>(
                _wb_port,_http_port,
                _redis_client,_discovery_client, _mm_channels,
                _file_service_name,_user_service_name,_speech_service_name,
                _message_service_name,_transmite_service_name,_friend_service_name
            );
            return server;
        }
        private:
        std::shared_ptr<sw::redis::Redis> _redis_client;

        Discovery::ptr _discovery_client;
        ServiceManager::ptr _mm_channels;

        std::string _user_service_name;    
        std::string _file_service_name;     
        std::string _message_service_name;
        std::string _transmite_service_name;
        std::string _friend_service_name; 
        std::string _speech_service_name; 
        
        int _wb_port;
        int _http_port;
    };


}
