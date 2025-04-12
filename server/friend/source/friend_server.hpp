// 好友管理子服务服务器模块

#include <brpc/server.h> //brpc框架头文件
#include <butil/logging.h>

#include "data_es.hpp"                   //es搜索引擎模块封装
#include "mysql_relation.hpp"            //mysql存储模块封装
#include "mysql_apply.hpp"               //mysql存储模块封装
#include "mysql_session.hpp"             //mysql存储模块封装
#include "mysql_chat_session_member.hpp" //mysql存储模块封装
#include "etcd.hpp"                      //服务注册模块封装
#include "logger.hpp"                    //日志系统模块封装
#include "channel.hpp"                   //信道管理对象封装
#include "util.hpp"                      // 通用工具类

#include "user.pb.h"    //protobuf框架代码
#include "base.pb.h"    //protobuf框架代码
#include "message.pb.h" //protobuf框架代码
#include "friend.pb.h"

namespace hxy_im
{
    class FriendServiceImpl : public hxy_im::FriendService
    {
    public:
        FriendServiceImpl(
            const std::shared_ptr<elasticlient::Client> &es_client,
            const std::shared_ptr<odb::core::database> &mysql_client,
            const ServiceManager::ptr &channel_manager,
            const std::string &user_service_name,
            const std::string &message_service_name) 
            : _es_client(std::make_shared<ESUser>(es_client)),
            _mysql_relation_client(std::make_shared<RelationTable>(mysql_client)),
            _mysql_apply_client(std::make_shared<FriendApplyTable>(mysql_client)),
            _mysql_session_client(std::make_shared<ChatSessionTable>(mysql_client)),
            _mysql_session_member_client(std::make_shared<ChatSessionMemberTable>(mysql_client)),
            _user_service_name(user_service_name),
            _message_service_name(message_service_name),
            _mm_channel(channel_manager)
        {}
        //获取好友列表消息
        virtual void GetFriendList(::google::protobuf::RpcController *controller,
                                   const ::hxy_im::GetFriendListReq *request,
                                   ::hxy_im::GetFriendListRsp *response,
                                   ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 获取请求中的用户 ID
            std::string rid = request->request_id();
            std::string uid = request->user_id();
            // 2. 根据用户 ID，从数据库的好友关系表&用户表中取出该用户所有的好友简息
            auto _friend_id_lists = _mysql_relation_client->friends(uid);
            // 3. 根据好友简息中的好友头像 ID，批量获取头像数据，组织完整用户信息结构
            std::unordered_set<std::string> _fid_lists;
            for(auto& fid : _friend_id_lists)
            {
                _fid_lists.insert(fid);
            }
            std::unordered_map<std::string,UserInfo> _user_lists;
            auto ret = _GetUserInfo(rid,_fid_lists,_user_lists);
            if(!ret)
            {
                LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,uid);
                return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
            }
            // 4. 组织响应，将好友列表返回给网关
            response->set_request_id(rid);
            response->set_success(true);
            for(const auto& user_it : _user_lists)
            {
                auto user_info = response->add_friend_list();
                user_info->CopyFrom(user_it.second);
            }
        }
        virtual void FriendRemove(::google::protobuf::RpcController *controller,
                                  const ::hxy_im::FriendRemoveReq *request,
                                  ::hxy_im::FriendRemoveRsp *response,
                                  ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 取出请求中的删除者 ID 和被删除者 ID
            std::string rid = request->request_id();
            std::string uid = request->user_id();
            std::string pid = request->peer_id();
            // 2. 从用户好友关系表中删除相关关系数据，从会话表中删除单聊会话，从会话成员
            auto ret = _mysql_relation_client->remove(uid,pid);
            if(!ret)
            {
                LOG_ERROR("{} 删除用户好友关系表失败{}-{}",rid,uid,pid);
                return resp_err_ret(rid,"删除用户好友关系表失败");
            }
            // 表中删除会话成员信息
            ret = _mysql_session_client->remove(uid,pid);   //删除会话管理表和会话成员表中的信息
            if(!ret)
            {
                LOG_ERROR("{} 删除会话管理表和会话成员表中的信息失败{}-{}",rid,uid,pid);
                return resp_err_ret(rid,"删除会话管理表和会话成员表中的信息失败");
            }
            // 3. 组织响应，返回给网关
            response->set_request_id(rid);
            response->set_success(true);
        }
        virtual void FriendAdd(::google::protobuf::RpcController *controller,
                               const ::hxy_im::FriendAddReq *request,
                               ::hxy_im::FriendAddRsp *response,
                               ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 取出请求中的申请人 ID，和被申请人 ID，以及处理结果
            std::string rid = request->request_id();
            std::string uid = request->user_id();   //申请人id
            std::string pid = request->respondent_id(); //被申请人id
            // 2. 根据两人 ID 在申请事件表中查询判断是否存在申请事件
            auto ret = _mysql_apply_client->exists(uid,pid);
            if(ret)
            {
                LOG_ERROR("{} 该申请事件存在{}-{}",rid,uid,pid);
                return resp_err_ret(rid,"该申请事件存在");
            }
            // 3. 判断两人是否已经是好友（互相加好友的情况）
            ret = _mysql_relation_client->exists(uid,pid);
            if(ret)
            {
                LOG_ERROR("{} 申请人和被申请人已是好友{}-{}",rid,uid,pid);
                return resp_err_ret(rid,"申请人和被申请人已是好友");
            }
            // 4. 向好友申请表中添加事件
            std::string eid = uuid();
            FriendApply fa(eid,uid,pid);
            ret = _mysql_apply_client->append(fa);
            if(!ret)
            {
                LOG_ERROR("{} 向好友申请表添加新数据失败{}-{}",rid,uid,pid);
                return resp_err_ret(rid,"向好友申请表添加新数据失败");
            }
            // 5. 组织响应
            response->set_request_id(rid);
            response->set_success(true);
            response->set_notify_event_id(eid);
        }
        virtual void FriendAddProcess(::google::protobuf::RpcController *controller,
                                      const ::hxy_im::FriendAddProcessReq *request,
                                      ::hxy_im::FriendAddProcessRsp *response,
                                      ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            //1. 提取请求中的关键要素：申请人用户ID；被申请人用户ID；处理结果；事件ID
            std::string rid = request->request_id();
            std::string uid = request->apply_user_id();   //申请人id
            std::string pid = request->user_id(); //被申请人id
            std::string eid = request->notify_event_id();
            bool agree = request->agree();
            //2. 判断有没有该申请事件
            auto ret = _mysql_apply_client->exists(uid,pid);
            if(!ret)
            {
                LOG_ERROR("{} 申请事件表中不存在申请事件{}-{}",rid,uid,pid);
                return resp_err_ret(rid,"申请事件表中不存在申请事件");
            }
            //3. 如果有： 可以处理； --- 删除申请事件--事件已经处理完毕
            ret = _mysql_apply_client->remove(uid,pid);
            if(!ret)
            {
                LOG_ERROR("{} 删除申请事件失败{}-{}",rid,uid,pid);
                return resp_err_ret(rid,"删除申请事件失败");
            }
            //4. 如果处理结果是同意：向数据库新增好友关系信息；新增单聊会话信息及会话成员
            std::string ssid;
            if(agree == true)
            {
                ret = _mysql_relation_client->append(uid,pid);
                if(!ret)
                {
                    LOG_ERROR("{} 好友关系表添加好友关系失败{}-{}",rid,uid,pid);
                    return resp_err_ret(rid,"好友关系表添加好友关系失败");
                }
                ssid = uuid();
                ChatSession  css(ssid,"",ChatSessionType::SINGLE);
                ret = _mysql_session_client->append(css);
                if(!ret)
                {
                    LOG_ERROR("{} 新增会话信息失败{}-{}",rid,uid,pid);
                    return resp_err_ret(rid,"新增会话信息失败");
                }
                ChatSessionMember csm1(ssid,uid);
                ChatSessionMember csm2(ssid,pid);
                std::vector<ChatSessionMember> csm_list = {csm1,csm2};
                ret = _mysql_session_member_client->append(csm_list);
                if(!ret)
                {
                    LOG_ERROR("{} 新增会话成员信息失败{}-{}",rid,uid,pid);
                    return resp_err_ret(rid,"新增会话成员信息失败");
                }
            }
            //5. 组织响应
            response->set_request_id(rid);
            response->set_success(true);
            response->set_new_session_id(ssid);
        }

        virtual void FriendSearch(::google::protobuf::RpcController *controller,
                                  const ::hxy_im::FriendSearchReq *request,
                                  ::hxy_im::FriendSearchRsp *response,
                                  ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 取出请求中的用户 ID，和搜索关键字
            std::string rid = request->request_id();
            std::string uid = request->user_id(); 
            std::string search_key = request->search_key();
            // 2. 从好友关系表中取出该用户所有好友 ID
            auto friend_id_lists = _mysql_relation_client->friends(uid);
            friend_id_lists.push_back(uid); //将自己也进行过滤
            // 3. 根据关键字从 ES 服务器中进行用户搜索，搜索的时候需要将关键字作为用户 ID/
            //     手机号/昵称的搜索关键字进行搜索，且需要根据自己的 ID 和好友 ID 过滤掉自己和自己的好友。
            auto user_info_lists = _es_client->search(search_key,friend_id_lists);
            LOG_DEBUG("查找用户成功：{}",user_info_lists.size());
            // 4. 根据搜索到的用户简息中的头像 ID，从文件服务器批量获取用户头像数据
            std::unordered_set<std::string> _uid_lists;
            for(auto& uid : user_info_lists)
            {
                _uid_lists.insert(uid.user_id());
            }
            std::unordered_map<std::string,UserInfo> _user_lists;
            auto ret = _GetUserInfo(rid,_uid_lists,_user_lists);
            if(!ret)
            {
                LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,uid);
                return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
            }
            LOG_DEBUG("获取用户信息成功{}",_user_lists.size());
            // 5. 组织响应，将搜索到的用户列表响应给网关
            response->set_request_id(rid);
            response->set_success(true);
            for(const auto& user_it : _user_lists)
            {
                auto user_info = response->add_user_info();
                user_info->CopyFrom(user_it.second);
            }
        }
        //获取待处理的，申请自己好友的信息列表
        virtual void GetPendingFriendEventList(::google::protobuf::RpcController *controller,
                                               const ::hxy_im::GetPendingFriendEventListReq *request,
                                               ::hxy_im::GetPendingFriendEventListRsp *response,
                                               ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 取出请求中的用户 ID
            std::string rid = request->request_id();
            std::string uid = request->user_id(); 
            // 2. 从数据库获取待处理的申请事件信息 --- 申请人用户ID列表
            auto event_lists = _mysql_apply_client->friends(uid);
            // 3. 批量获取申请人用户信息、
            std::unordered_set<std::string> _uid_lists;
            for(auto& uid : event_lists)
            {
                _uid_lists.insert(uid);
            }
            std::unordered_map<std::string,UserInfo> _user_lists;
            auto ret = _GetUserInfo(rid,_uid_lists,_user_lists);
            if(!ret)
            {
                LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,uid);
                return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
            }
            // 4. 组织响应，将申请事件列表响应给网关
            response->set_request_id(rid);
            response->set_success(true);
            for(const auto& user_info : _user_lists)
            {
                auto event = response->add_event();
                event->mutable_sender()->CopyFrom(user_info.second);
            }
        }
        virtual void GetChatSessionList(::google::protobuf::RpcController *controller,
                                        const ::hxy_im::GetChatSessionListReq *request,
                                        ::hxy_im::GetChatSessionListRsp *response,
                                        ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出用户 ID
            std::string rid = request->request_id();
            std::string uid = request->user_id(); 
            // 2. 根据用户 ID，从会话表&会话成员表&用户表中取出好友的单聊会话列表（会话 ID，
            //     好友用户 ID，好友昵称，好友头像 ID），并组织会话信息结构对象
            //     a. 单聊会话中，对方的昵称就是会话名称，对方的头像就是会话头像，会话类型为单聊类型
            auto _sigle_lists = _mysql_session_client->singleSelect(uid);
            // 3. 根据单聊会话 ID，从消息存储子服务获取会话的最后一条消息，根据好友头像 ID，从文件存储子服务批量获取好友头像数据，
            std::unordered_set<std::string> _fid_lists;
            for(auto& fid : _sigle_lists)
            {
                _fid_lists.insert(fid.frient_id);
            }
            std::unordered_map<std::string,UserInfo> _user_lists;
            auto ret = _GetUserInfo(rid,_fid_lists,_user_lists);
            if(!ret)
            {
                LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,uid);
                return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
            }
            // 5. 组织好单聊会话结构数据
            // 6. 根据用户 ID，从会话表&会话成员表中取出群聊会话列表（会话 ID，会话名称）
            auto group_lists = _mysql_session_client->groupSelect(uid);
            // 7. 根据群聊会话 ID，从消息存储子服务获取会话的最后一条消息,组织好群聊会话结构数据
                //组织好单聊和群聊的响应
            response->set_request_id(rid);
            response->set_success(true);
            //组织个人会话信息
            for(auto& slist : _sigle_lists)
            {
                auto ChatSessionInfo = response->add_chat_session_info_list();
                ChatSessionInfo->set_single_chat_friend_id(slist.frient_id);
                ChatSessionInfo->set_chat_session_id(slist.chat_session_id);
                ChatSessionInfo->set_chat_session_name(_user_lists[slist.frient_id].nickname());   //单聊会话名称是好友名称
                ChatSessionInfo->set_avatar(_user_lists[slist.frient_id].avatar());
                MessageInfo msginfo;
                ret = _GetRecentMsg(rid,slist.chat_session_id,msginfo);
                if(ret == false) {continue;}    //可能新建用户并没有会话信息 进行返回
                ChatSessionInfo->mutable_prev_message()->CopyFrom(msginfo);
            }
            //组织群聊会话信息
            for(auto& glist : group_lists)
            {
                auto ChatSessionInfo = response->add_chat_session_info_list();
                ChatSessionInfo->set_chat_session_id(glist.chat_session_id);
                ChatSessionInfo->set_chat_session_name(glist.chat_session_name);
                MessageInfo msginfo;
                ret = _GetRecentMsg(rid,glist.chat_session_id,msginfo);
                if(ret == false) {continue;}    //可能新建用户并没有会话信息 进行返回
                ChatSessionInfo->mutable_prev_message()->CopyFrom(msginfo);
            }
        }
        virtual void ChatSessionCreate(::google::protobuf::RpcController *controller,
                                       const ::hxy_im::ChatSessionCreateReq *request,
                                       ::hxy_im::ChatSessionCreateRsp *response,
                                       ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出用户 ID 与会话名称，以及会话的成员 ID 列表
            std::string rid = request->request_id();
            std::string uid = request->user_id(); 
            std::string session_name = request->chat_session_name(); 
            std::vector<std::string> member_id_lists;
            for(int i = 0;i<request->member_id_list_size();i++)
            {
                member_id_lists.push_back(request->member_id_list(i));
            }
            // 2. 生成会话 ID，并向会话表中新增信息数会话据，会话为群聊会话（单聊会话是同意好友申请的时候创建的）
            std::string ssid = uuid();
            ChatSession css(ssid,session_name,ChatSessionType::GROUP);
            auto ret = _mysql_session_client->append(css);
            if(!ret)
            {
                LOG_ERROR("{} 创建群聊会话失败{}",rid,uid);
                return resp_err_ret(rid,"创建群聊会话失败");
            }
            // 3. 向会话成员表中新增所有的成员信息
            std::vector<ChatSessionMember> member_lists;
            for(auto& mid : member_id_lists)
            {
                ChatSessionMember csm(ssid,mid);
                member_lists.push_back(csm);
            }
            ret = _mysql_session_member_client->append(member_lists);
            if(!ret)
            {
                LOG_ERROR("{} 会话成员表添加失败{}",rid,uid);
                return resp_err_ret(rid,"会话成员表添加失败");
            }
            // 4. 组织响应，将组织好的会话信息响应给网关。
            response->set_request_id(rid);
            response->set_success(true);
            response->mutable_chat_session_info()->set_chat_session_id(ssid);
            response->mutable_chat_session_info()->set_chat_session_name(session_name);

        }
        virtual void GetChatSessionMember(::google::protobuf::RpcController *controller,
                                          const ::hxy_im::GetChatSessionMemberReq *request,
                                          ::hxy_im::GetChatSessionMemberRsp *response,
                                          ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 取出请求中用户 ID，和会话 ID
            std::string rid = request->request_id();
            std::string uid = request->user_id(); 
            std::string chat_session_id = request->chat_session_id(); 
            // 2. 根据会话 ID，从会话成员表&用户表中取出所有的成员用户信息
            auto session_mid_lists = _mysql_session_member_client->session(chat_session_id);
            std::unordered_set<std::string> _fid_lists;
            for(auto& mid : session_mid_lists)
            {
                _fid_lists.insert(mid);
            }
            std::unordered_map<std::string,UserInfo> _user_lists;
            auto ret = _GetUserInfo(rid,_fid_lists,_user_lists);
            if(!ret)
            {
                LOG_ERROR("{} 向用户子服务获取批量用户信息失败{}",rid,uid);
                return resp_err_ret(rid,"向用户子服务获取批量用户信息失败");
            }
            // 4. 组织响应，将会话的成员用户信息列表响应给网关
            response->set_request_id(rid);
            response->set_success(true);
            for(auto& user_info : _user_lists)
            {
                auto member_info = response->add_member_info_list();
                member_info->CopyFrom(user_info.second);
            }
        }
        ~FriendServiceImpl() {}
    private:
        bool _GetRecentMsg(const std::string& rid,const std::string&cssid,MessageInfo& msg_info)
        {
            auto channel = _mm_channel->choose(_message_service_name);
                if(!channel)
                {
                    LOG_ERROR("{} 信息存储子服务信道不存在:{}",rid,_message_service_name);
                    return false;
                }
                MsgStorageService_Stub stub(channel.get());
                GetRecentMsgReq req;
                GetRecentMsgRsp rsp;
                req.set_request_id(rid);
                req.set_chat_session_id(cssid);
                req.set_msg_count(1);
                
                brpc::Controller cntl;
                stub.GetRecentMsg(&cntl,&req,&rsp,nullptr);
                if(cntl.Failed() == true|| rsp.success() == false)
                {
                    LOG_ERROR("{} 信息存储子服务调用rpc请求失败{}-{}",rid,cntl.ErrorText(),rsp.errmsg());
                    return false;
                }
                if(rsp.msg_list_size() > 0)
                {
                    msg_info.CopyFrom(rsp.msg_list(0));
                    return true;
                }
                return false;
        }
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
    private:
        ESUser::ptr _es_client;
        RelationTable::ptr _mysql_relation_client;
        FriendApplyTable::ptr _mysql_apply_client;
        ChatSessionTable::ptr _mysql_session_client;
        ChatSessionMemberTable::ptr _mysql_session_member_client;
        // rpc调用相关对象
        std::string _user_service_name;
        std::string _message_service_name;
        ServiceManager::ptr _mm_channel;
    };

    class FriendServer
    {
    public:
        using ptr = std::shared_ptr<FriendServer>;
        FriendServer(const Discovery::ptr &discovery_client,
                     const Registry::ptr &registry_client,
                     const std::shared_ptr<elasticlient::Client> &es_client,
                     const std::shared_ptr<odb::core::database> &mysql_client,
                     const std::shared_ptr<brpc::Server> &brpc_server) : _discovery_client(discovery_client), _registry_client(registry_client), _es_client(es_client), _mysql_client(mysql_client), _brpc_server(brpc_server)
        {
        }
        ~FriendServer() {}

        // 搭建rpc服务器，启动服务器
        void start()
        {
            _brpc_server->RunUntilAskedToQuit();
        }

    private:
        Discovery::ptr _discovery_client;
        Registry::ptr _registry_client;
        std::shared_ptr<elasticlient::Client> _es_client;
        std::shared_ptr<odb::core::database> _mysql_client;
        std::shared_ptr<brpc::Server> _brpc_server;
    };
    // 用户管理服务器建造者模式 -- 建造服务器需要的对象，管理建造顺序
    class FriendServerBuilder
    {
    public:
        FriendServerBuilder() {}
        ~FriendServerBuilder() {}
        // 构造es客户端对象
        void make_es_object(const std::vector<std::string> &host_list)
        {
            _es_client = ElastiSearchFactory::create(host_list);
        }
        // 构造mysql客户端对象
        void make_mysql_object(const std::string &user,
                               const std::string &passwd,
                               const std::string &db,
                               const std::string &host,
                               const std::string &cset,
                               int port,
                               int conn_pool_num)
        {
            _mysql_client = ODBFactory::create(user, passwd, db, host, cset, port, conn_pool_num);
        }

        // 构造服务发现客户端&信道管理对象
        void make_discovery_object(const std::string &reg_host,
                                   const std::string &base_server_name,
                                   const std::string &user_server_name,
                                   const std::string &message_server_name)
        {
            _user_service_name = user_server_name;
            _message_service_name = message_server_name;
            _mm_channels = std::make_shared<ServiceManager>();
            _mm_channels->delard(user_server_name);
            _mm_channels->delard(message_server_name);
            auto put_ch = std::bind(&ServiceManager::OnServiceOnline, _mm_channels.get(), std::placeholders::_1, std::placeholders::_2);
            auto del_ch = std::bind(&ServiceManager::OnServiceOffline, _mm_channels.get(), std::placeholders::_1, std::placeholders::_2);
            _discovery_client = std::make_shared<Discovery>(reg_host, base_server_name, put_ch, del_ch);
        }
        // 构造服务注册客户端对象
        void make_registry_object(const std::string &reg_host,
                                  const std::string &server_name,
                                  const std::string &access_host)
        {
            _registry_client = std::make_shared<Registry>(reg_host);
            _registry_client->registry(server_name, access_host);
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
            if (!_mm_channels)
            {
                LOG_ERROR("信道管理客户端未初始化成功");
                abort();
            }
            _brpc_server = std::make_shared<brpc::Server>();

            FriendServiceImpl *friendserver = new FriendServiceImpl(
                _es_client, _mysql_client, _mm_channels, _user_service_name, _message_service_name);

            // 业务逻辑处理对象添加到rpc调用的时候不能是在栈上的，在栈上会在执行完当前函数的时候自动释放了
            // 所有在设置  AddService 的时候需要SERVER_OWNS_SERVICE，将这个业务对象交给服务器管理释放
            auto ret = _brpc_server->AddService(friendserver, brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
            if (ret == -1)
            {
                LOG_ERROR("新增服务失败！！");
                abort();
            }
            // 4.启动服务器
            brpc::ServerOptions options;
            options.idle_timeout_sec = timeout; // 连接空闲超时时间 -- 超时后连接会被自动关闭
            options.num_threads = num_threads;  // 设置io线程数量
            ret = _brpc_server->Start(port, &options);
            if (ret == -1)
            {
                LOG_ERROR("语音识别rpc服务器启动失败");
                abort();
            }
        }
        FriendServer::ptr build()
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
            FriendServer::ptr server = std::make_shared<FriendServer>(
                _discovery_client, _registry_client, _es_client,
                _mysql_client, _brpc_server);
            return server;
        }

    private:
        Registry::ptr _registry_client;

        std::shared_ptr<elasticlient::Client> _es_client;
        std::shared_ptr<odb::core::database> _mysql_client;

        std::string _user_service_name;
        std::string _message_service_name;
        Discovery::ptr _discovery_client;
        ServiceManager::ptr _mm_channels;

        std::shared_ptr<brpc::Server> _brpc_server;
    };
}
