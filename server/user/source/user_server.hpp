// 用户管理子服务服务器模块

#include <brpc/server.h> //brpc框架头文件
#include <butil/logging.h>

#include "data_redis.hpp" //redis存储模块封装
#include "data_es.hpp"    //es搜索引擎模块封装
#include "mysql_data.hpp" //mysql存储模块封装
#include "etcd.hpp"       //服务注册模块封装
#include "logger.hpp"     //日志系统模块封装
#include "dms.hpp"        //短信平台sdk模块封装
#include "channel.hpp"    //信道管理对象封装
#include "util.hpp" // 通用工具类

#include "user.hxx" //user数据库表odb文件
#include "user-odb.hxx"

#include "user.pb.h" //protobuf框架代码
#include "base.pb.h" //protobuf框架代码
#include "file.pb.h" //protobuf框架代码

namespace hxy_im
{
    class UserServiceImpl : public hxy_im::UserService
    {
    public:
        UserServiceImpl(        
            const std::shared_ptr<elasticlient::Client>& es_client,
            const std::shared_ptr<odb::core::database>& mysql_client,
            const std::shared_ptr<sw::redis::Redis>& redis_client,
            const ServiceManager::ptr& channel_manager,
            const std::string& file_service_name,
            const DMSClient::ptr& dms_client):        
            _es_client(std::make_shared<ESUser>(es_client)),
            _mysql_client(std::make_shared<userTable>(mysql_client)),
            _redis_session(std::make_shared<Session>(redis_client)),
            _redis_status(std::make_shared<Status>(redis_client)),
            _redis_codes(std::make_shared<Codes>(redis_client)),
            _file_service_name(file_service_name),
            _mm_channel(channel_manager),
            _dms_client(dms_client)
        {
            _es_client->createIndex();
        }
        ~UserServiceImpl() {}
        bool check_nickname(const std::string& nickname)
        {
            return nickname.size()<22;
        }
        bool check_password(const std::string passwd)
        {
            if(passwd.size() < 6 || passwd.size() > 15) return false;
            for(auto ch : passwd)
            {
                if(!((ch >'a' && ch <'z') ||(ch >'A' && ch < 'Z') ||
                    (ch > '0' && ch < '9') || (ch == '_') || (ch == '-')))
                {
                    return false;
                }
            }
            return true;
        }
        //业务接口 -- 用户通过用户名和密码注册接口
        virtual void UserRegister(::google::protobuf::RpcController *controller,
                                  const ::hxy_im::UserRegisterReq *request,
                                  ::hxy_im::UserRegisterRsp *response,
                                  ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            //1. 从请求中取出昵称和密码
            std::string nickname = request->nickname();
            std::string passwd = request->password();
            //2. 检查昵称是否合法（简单检查一下长度吗,长度限制 3~15 之间）
            if(!check_nickname(nickname))
            {
                LOG_ERROR("{} 用户注册昵称不合法",request->request_id());
                return resp_err_ret(request->request_id(),"昵称长度不合法");
            }
            //3. 检查密码是否合法（只能包含字母，数字，长度限制 6~15 之间）
            if(!check_password(passwd))
            {
                LOG_ERROR("{} 用户注册密码包含不合法字符",request->request_id());
                return resp_err_ret(request->request_id(),"注册密码包含不合法字符");
            }
            //4. 根据昵称在数据库进行判断是否昵称已存在 -- 直接进行mysql查找 查找返回空指针则不存在
            if(_mysql_client->select_by_nickname(nickname))
            {
                LOG_ERROR("{} 用户注册昵称已被占用",request->request_id());
                return resp_err_ret(request->request_id(),"用户注册昵称已被占用");
            }
            //5. 向数据库新增数据 -- 需要注册的昵称在数据库找不到 没被占用 则进行注册
            std::string uid = uuid(); //为用户生成一个16字节的唯一id
            std::shared_ptr<User> user = std::make_shared<User>(uid,nickname,passwd);
            _mysql_client->insert(user);
            //6. 向 ES 服务器中新增用户信息
            _es_client->appendData(uid,nickname,"","","");
            //7. 组织响应，进行成功与否的响应即可。
            response->set_success(true);
            response->set_request_id(request->request_id());
        }
        //业务接口 -- 用户通过用户名和密码登录接口
        virtual void UserLogin(::google::protobuf::RpcController *controller,
                               const ::hxy_im::UserLoginReq *request,
                               ::hxy_im::UserLoginRsp *response,
                               ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            //1. 从请求中取出昵称和密码
            std::string nickname = request->nickname();
            std::string passwd = request->password();
            //2. 通过昵称获取用户信息，进行密码是否一致的判断
            auto user = _mysql_client->select_by_nickname(nickname);
            if(!user || user->passwd() != passwd)
            {
                LOG_ERROR("{} 用户名或密码错误",request->request_id());
                return resp_err_ret(request->request_id(),"用户名或密码错误");
            }
            //3. 根据 redis 中的登录标记信息是否存在判断用户是否已经登录。
            if(_redis_status->exists(request->request_id()))
            {
                LOG_ERROR("{} 用户已在其他地方登录",request->request_id());
                return resp_err_ret(request->request_id(),"用户已在其他地方登录");
            }
            //4. 构造会话 ID，生成会话键值对，向 redis 中添加会话信息以及登录标记信息
            std::string ssid = uuid();  //生成一个不重复的唯一ssid
            _redis_session->append(ssid,user->user_id());
            _redis_status->append(user->user_id());
            //5. 组织响应，返回生成的会话 ID
            response->set_success(true);
            response->set_request_id(request->request_id());
            response->set_login_session_id(ssid);
        }
        bool check_phone(std::string phone)
        {// 硬解码
            if(!(phone.size() == 11 && phone[0] == '1' && (phone[1] >= '3' || phone[1] <='9'))) return false;
            for(int i = 2;i<phone.size();++i)
            {
                if(phone[i] < '0' || phone[i] >'9') return false;
            }
            return true;
        }
        //业务接口 -- 用户获取手机号验证码接口
        virtual void GetPhoneVerifyCode(::google::protobuf::RpcController *controller,
                                        const ::hxy_im::PhoneVerifyCodeReq *request,
                                        ::hxy_im::PhoneVerifyCodeRsp *response,
                                        ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            LOG_DEBUG("发送手机验证码");
            // 1. 从请求中取出手机号码
            std::string phone = request->phone_number();
            // 2. 验证手机号码格式是否正确（必须以 1 开始，第二位 3~9 之间，后边 9 个数字字符）
            if(!check_phone(phone))
            {
                LOG_ERROR("{} 手机号输入格式错误",request->request_id());
                return resp_err_ret(request->request_id(),"手机号输入格式错误");
            }
            // 3. 生成 6 位随机验证码
            std::string code = vcode();
            LOG_DEBUG("生成手机验证码：{}",code);
            // 4. 基于短信平台 SDK 发送验证码
            _dms_client->send(phone,code);
            // 5. 构造验证码 ID，添加到 redis 验证码映射键值索引中
            std::string cid = uuid();
            _redis_codes->append(cid,code); //自动添加的验证码有效时间 为 60s
            // 6. 组织响应，返回生成的验证码 ID
            response->set_success(true);
            response->set_request_id(request->request_id());
            response->set_verify_code_id(cid);
            LOG_DEBUG("结束发送验证码");
        }
        //业务接口 -- 用户通过手机号注册接口
        virtual void PhoneRegister(::google::protobuf::RpcController *controller,
                                   const ::hxy_im::PhoneRegisterReq *request,
                                   ::hxy_im::PhoneRegisterRsp *response,
                                   ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出手机号码和验证码
            std::string phone = request->phone_number();
            std::string code = request->verify_code();
            // 2. 检查注册手机号码是否合法
            if(!check_phone(phone))
            {
                LOG_ERROR("{} 手机号输入格式错误",request->request_id());
                return resp_err_ret(request->request_id(),"手机号输入格式错误");
            }
            // 3. 从 redis 数据库中进行验证码 ID-验证码一致性匹配
            auto rcode = _redis_codes->code(request->verify_code_id());
            if(rcode != code)
            {
                LOG_ERROR("{} 输入验证码不匹配",request->request_id());
                return resp_err_ret(request->request_id(),"输入验证码不匹配");
            }
            // 4. 通过数据库查询判断手机号是否已经注册过
            auto user = _mysql_client->select_by_phone(phone);
            if(user)
            {
                LOG_ERROR("{} 手机号已被注册",request->request_id());
                return resp_err_ret(request->request_id(),"手机号已被注册");
            }
            // 5. 向数据库新增用户信息
            std::string uid = uuid();
            user = std::make_shared<User>(uid,phone);
            _mysql_client->insert(user);
            // 6. 向 ES 服务器中新增用户信息
            _es_client->appendData(uid,uid,phone,"","");
            // 7. 组织响应，返回注册成功与否
            response->set_success(true);
            response->set_request_id(request->request_id());
        }
        //业务接口 -- 用户通过手机号登录接口
        virtual void PhoneLogin(::google::protobuf::RpcController *controller,
                                const ::hxy_im::PhoneLoginReq *request,
                                ::hxy_im::PhoneLoginRsp *response,
                                ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出手机号码和验证码 ID，以及验证码。
            std::string phone = request->phone_number();
            std::string code_id = request->verify_code_id();
            std::string code = request->verify_code();
            LOG_DEBUG("phone:{}",phone);
            LOG_DEBUG("code_id:{}",code_id);
            LOG_DEBUG("code:{}",code);
            // 2. 检查注册手机号码是否合法
            if(!check_phone(phone))
            {
                LOG_ERROR("{} 手机号输入格式错误",request->request_id());
                return resp_err_ret(request->request_id(),"手机号输入格式错误");
            }
            // 3. 根据手机号从数据数据进行用户信息查询，判断用用户是否存在
            auto user = _mysql_client->select_by_phone(phone);
            if(!user)
            {
                LOG_ERROR("{} 手机号还未被注册",request->request_id());
                return resp_err_ret(request->request_id(),"手机号还未被注册");
            }
            // 4. 从 redis 数据库中进行验证码 ID-验证码一致性匹配
            auto rcode = _redis_codes->code(code_id);
            if(rcode != code)
            {
                LOG_ERROR("{} 输入验证码不匹配",request->request_id());
                return resp_err_ret(request->request_id(),"输入验证码不匹配");
            }
            //验证码匹配后需要进行删除验证码
            _redis_codes->remove(code_id);
            // 5. 根据 redis 中的登录标记信息是否存在判断用户是否已经登录。
            LOG_DEBUG("user_id:{}",user->user_id());
            if(_redis_status->exists(user->user_id()))
            {
                LOG_ERROR("{} 用户手机号已在其他地方登录:{}",request->request_id(),user->user_id());
                return resp_err_ret(request->request_id(),"用户手机号已在其他地方登录");
            }
            // 6. 构造会话 ID，生成会话键值对，向 redis 中添加会话信息以及登录标记信息
            std::string ssid = uuid();
            _redis_session->append(ssid,user->user_id());
            _redis_status->append(user->user_id());
            // 7. 组织响应，返回生成的会话 ID
            response->set_success(true);
            response->set_request_id(request->request_id());
            response->set_login_session_id(ssid);
        }
        //后面接口是用户登录成功之后提供的操作
        //业务接口 -- 获取用户信息接口
        virtual void GetUserInfo(::google::protobuf::RpcController *controller,
                                 const ::hxy_im::GetUserInfoReq *request,
                                 ::hxy_im::GetUserInfoRsp *response,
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
            std::string uid = request->user_id();
            // 2. 通过用户 ID，从数据库中查询用户信息
            auto user = _mysql_client->select_by_id(uid);
            if(!user)
            {
                LOG_ERROR("{} 未找到对于的用户id {}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"未找到对于的用户id");
            }
            // 3. 根据用户信息中的头像 ID，从文件服务器获取头像文件数据，组织完整用户信息
            UserInfo* user_info = response->mutable_user_info();
            user_info->set_user_id(user->user_id());
            if(!user->nickname().empty()) user_info->set_nickname(user->nickname());
            if(!user->description().empty())user_info->set_description(user->description());
            if(!user->phone().empty())user_info->set_phone(user->phone());

            if(!user->avatar_id().empty()){  //存在头像id需要进行rpc文件跨主机远程调用 获取对应头像数据
                auto channel = _mm_channel->choose(_file_service_name);
                if(!channel)
                {
                    LOG_ERROR("{} 没有找到可以选择的信道{}-{}",
                        request->request_id(),_file_service_name,uid);
                    return resp_err_ret(request->request_id(),"没有合适的信道可以选择");
                }
                hxy_im::FileService_Stub stub(channel.get());
                hxy_im::GetSingleFileReq req;
                req.set_request_id(request->request_id());
                req.set_file_id(user->avatar_id());
                brpc::Controller cntl;
                hxy_im::GetSingleFileRsp resp;
                stub.GetSingleFile(&cntl,&req,&resp,nullptr);   //阻塞调用
                if(cntl.Failed() == true|| resp.success() == false)
                {
                    LOG_ERROR("{} 文件调用rpc请求失败",request->request_id());
                    return resp_err_ret(request->request_id(),"文件调用rpc请求失败");
                }
                user_info->set_avatar(resp.file_data().file_content());
            }
            // 4. 组织响应，返回用户信息
            response->set_success(true);
            response->set_request_id(request->request_id());
        }
        //业务接口 -- 获取多用户信息接口
        virtual void GetMultiUserInfo(::google::protobuf::RpcController *controller,
                                      const ::hxy_im::GetMultiUserInfoReq *request,
                                      ::hxy_im::GetMultiUserInfoRsp *response,
                                      ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            //获取批量的用户id -- 存放多用户id表
            std::vector<std::string> uid_lists; 
            for(int i = 0;i<request->users_id_size();++i)
            {
                uid_lists.push_back(request->users_id(i));
            }
            //在数据库中读取多用户的User数据
            std::vector<User> Users = _mysql_client->select_mutils_users(uid_lists);
            if(Users.size() != request->users_id_size())//判断获取的用户数据数量和请求数据个数是否一致
            {
                LOG_ERROR("{} 读取到的文件数据个数和请求个数不一致",request->request_id());
                return resp_err_ret(request->request_id(),"读取到的文件数据个数和请求个数不一致");
            }
            //搭建通讯信道
            auto channel = _mm_channel->choose(_file_service_name);
            if(!channel)
            {
                LOG_ERROR("{} 多文件查询中没有找到可以选择的信道{}",
                    request->request_id(),_file_service_name);
                return resp_err_ret(request->request_id(),"多文件查询中没有找到可以选择的信道");
            }
            //组织多文件获取请求
            hxy_im::FileService_Stub stub(channel.get());
            hxy_im::GetMultiFileReq req;
            hxy_im::GetMultiFileRsp resp;
            req.set_request_id(request->request_id());
            for(auto user:Users)
            {
                if(user.avatar_id().empty()) continue;
                req.add_file_id_list(user.avatar_id());
            }
            brpc::Controller cntl;
            stub.GetMultiFile(&cntl,&req,&resp,nullptr);
            if(cntl.Failed() == true|| resp.success() == false)
            {
                LOG_ERROR("{} 文件子服务调用rpc请求失败{}-{}",request->request_id(),
                            _file_service_name,cntl.ErrorText());
                return resp_err_ret(request->request_id(),"文件子服务调用rpc请求失败");
            }
            //组织批量用户id的信息和获取对应的批量头像信息
            for(auto user:Users)
            {
                auto file_data = resp.mutable_file_data(); //rpc文件子服务响应的map数据结构 map[string,FileDownloadData]
                auto user_map = response->mutable_users_info(); //这是响应的map数据结构 map[string,UserInfo] --取的是指针类型
                UserInfo user_info;
                user_info.set_user_id(user.user_id());
                user_info.set_nickname(user.nickname());
                user_info.set_description(user.description());
                user_info.set_phone(user.phone());
                user_info.set_avatar((*file_data)[user.avatar_id()].file_content());
                (*user_map)[user.user_id()] = user_info;
            }
            //组织返回响应
            response->set_success(true);
            response->set_request_id(request->request_id());
        }
        //业务接口 -- 设置用户头像接口
        virtual void SetUserAvatar(::google::protobuf::RpcController *controller,
                                   const ::hxy_im::SetUserAvatarReq *request,
                                   ::hxy_im::SetUserAvatarRsp *response,
                                   ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出用户 ID 与头像数据
            std::string uid = request->user_id();
            // 2. 从数据库通过用户 ID 进行用户信息查询，判断用户是否存在
            auto user = _mysql_client->select_by_id(uid);
            if(!user)
            {
                LOG_ERROR("{} 未找到对于的用户id {}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"未找到对于的用户id");
            }
            //搭建通讯信道
            auto channel = _mm_channel->choose(_file_service_name);
            if(!channel)
            {
                LOG_ERROR("{} 多文件查询中没有找到可以选择的信道{}",
                    request->request_id(),_file_service_name);
                return resp_err_ret(request->request_id(),"多文件查询中没有找到可以选择的信道");
            }
            // 3. 上传头像文件到文件子服务，
            hxy_im::FileService_Stub stub(channel.get());
            hxy_im::PutSingleFileReq req;
            hxy_im::PutSingleFileRsp resp;
            req.set_request_id(request->request_id());
            req.mutable_file_data()->set_file_name("");
            req.mutable_file_data()->set_file_size(request->avatar().size());
            req.mutable_file_data()->set_file_content(request->avatar());

            brpc::Controller cntl;
            stub.PutSingleFile(&cntl,&req,&resp,nullptr);
            if(cntl.Failed() == true || resp.success() == false)
            {
                LOG_ERROR("{} 文件子服务调用rpc请求失败{}-{}",request->request_id(),
                            _file_service_name,cntl.ErrorText());
                return resp_err_ret(request->request_id(),"文件子服务调用rpc请求失败");
            }
            // 4. 将返回的头像文件 ID 更新到数据库中
            std::string avatar_id = resp.file_info().file_id();
            user->avatar_id(avatar_id);
            bool ret = _mysql_client->update(user);
            if(!ret)
            {
                LOG_ERROR("{} mysql文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"mysql文件更新失败");
            }
            // 5. 更新 ES 服务器中用户信息
            ret = _es_client->appendData(user->user_id(),user->nickname(),
                        user->phone(),user->description(),user->avatar_id());
            if(!ret)
            {
                LOG_ERROR("{} es文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"es文件更新失败");
            }          
            // 6. 组织响应，返回更新成功与否
            response->set_success(true);
            response->set_request_id(request->request_id());
        }   
        //业务接口 -- 设置用户昵称接口
        virtual void SetUserNickname(::google::protobuf::RpcController *controller,
                                     const ::hxy_im::SetUserNicknameReq *request,
                                     ::hxy_im::SetUserNicknameRsp *response,
                                     ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出用户 ID 与新的昵称
            std::string uid = request->user_id();
            std::string new_nickname = request->nickname();
            // 2. 判断昵称格式是否正确
            if(!check_nickname(new_nickname))
            {
                LOG_ERROR("{} 用户注册昵称不合法",request->request_id());
                return resp_err_ret(request->request_id(),"昵称长度不合法");
            }
            // 3. 从数据库通过用户 ID 进行用户信息查询，判断用户是否存在
            auto user = _mysql_client->select_by_id(uid);
            if(!user)
            {
                LOG_ERROR("{} 未找到对于的用户id {}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"未找到对于的用户id");
            }
            // 4. 将新的昵称更新到数据库中
            user->nickname(new_nickname);
            bool ret = _mysql_client->update(user);
            if(!ret)
            {
                LOG_ERROR("{} mysql文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"mysql文件更新失败");
            }
            // 5. 更新 ES 服务器中用户信息
            ret = _es_client->appendData(user->user_id(),user->nickname(),
            user->phone(),user->description(),user->avatar_id());
            if(!ret)
            {
                LOG_ERROR("{} es文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"es文件更新失败");
            } 
            // 6. 组织响应，返回更新成功与否
            response->set_success(true);
            response->set_request_id(request->request_id());
        }
        //业务接口 -- 设置用户个性签名接口
        virtual void SetUserDescription(::google::protobuf::RpcController *controller,
                                        const ::hxy_im::SetUserDescriptionReq *request,
                                        ::hxy_im::SetUserDescriptionRsp *response,
                                        ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出用户 ID 与新的签名
            std::string uid = request->user_id();
            std::string new_description = request->description();
            // 2. 从数据库通过用户 ID 进行用户信息查询，判断用户是否存在
            auto user = _mysql_client->select_by_id(uid);
            if(!user)
            {
                LOG_ERROR("{} 未找到对于的用户id {}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"未找到对于的用户id");
            }
            // 3. 将新的签名更新到数据库中
            user->description(new_description);
            bool ret = _mysql_client->update(user);
            if(!ret)
            {
                LOG_ERROR("{} mysql文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"mysql文件更新失败");
            }
            // 4. 更新 ES 服务器中用户信息
            ret = _es_client->appendData(user->user_id(),user->nickname(),
            user->phone(),user->description(),user->avatar_id());
            if(!ret)
            {
                LOG_ERROR("{} es文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"es文件更新失败");
            } 
            // 5. 组织响应，返回更新成功与否
            response->set_success(true);
            response->set_request_id(request->request_id());
        }
        //业务接口 -- 设置用户手机号接口
        virtual void SetUserPhoneNumber(::google::protobuf::RpcController *controller,
                                        const ::hxy_im::SetUserPhoneNumberReq *request,
                                        ::hxy_im::SetUserPhoneNumberRsp *response,
                                        ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            auto resp_err_ret = [this,response](const std::string& request_id,const std::string& errmsg){
                response->set_request_id(request_id);
                response->set_success(false);
                response->set_errmsg(errmsg);
                return;
            };
            // 1. 从请求中取出手机号码和验证码 ID，以及验证码。
            std::string uid = request->user_id();
            std::string new_phone = request->phone_number();
            std::string code = request->phone_verify_code();
            std::string code_id = request->phone_verify_code_id();
            // 2. 检查注册手机号码是否合法
            if(!check_phone(new_phone))
            {
                LOG_ERROR("{} 手机号输入格式错误",request->request_id());
                return resp_err_ret(request->request_id(),"手机号输入格式错误");
            }
            // 3. 从 redis 数据库中进行验证码 ID-验证码一致性匹配
            auto rcode = _redis_codes->code(code_id);
            if(rcode != code)
            {
                LOG_ERROR("{} 输入验证码不匹配",request->request_id());
                return resp_err_ret(request->request_id(),"输入验证码不匹配");
            }
            // 4. 根据手机号从数据数据进行用户信息查询，判断用用户是否存在
            auto user = _mysql_client->select_by_phone(new_phone);  //查找到的user如果不存在那user是一个空值
            if(user)
            {
                LOG_ERROR("{} 该手机号已被注册 {}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"该手机号已被注册");
            }
            // 5. 将新的手机号更新到数据库中
            auto new_user = _mysql_client->select_by_id(uid);    //只有uid进行查找拿到需要修改的用信息
            if(!new_user)
            {
                LOG_ERROR("{} 该用户不存在 {}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"该用户不存在");
            }
            new_user->phone(new_phone);
            bool ret = _mysql_client->update(new_user);
            if(!ret)
            {
                LOG_ERROR("{} mysql文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"mysql文件更新失败");
            }
            // 6. 更新 ES 服务器中用户信息
            ret = _es_client->appendData(new_user->user_id(),new_user->nickname(),
                new_user->phone(),new_user->description(),new_user->avatar_id());
            if(!ret)
            {
                LOG_ERROR("{} es文件更新失败{}",request->request_id(),uid);
                return resp_err_ret(request->request_id(),"es文件更新失败");
            } 
            // 7. 组织响应，返回更新成功与否
            response->set_success(true);
            response->set_request_id(request->request_id());
        }

    private:
        ESUser::ptr _es_client;
        userTable::ptr _mysql_client;
        Session::ptr _redis_session;
        Status::ptr _redis_status;
        Codes::ptr _redis_codes;
        //rpc调用相关对象
        std::string _file_service_name;
        ServiceManager::ptr _mm_channel;
        DMSClient::ptr _dms_client;
    };

    class UserServer
    {
    public:
        using ptr = std::shared_ptr<UserServer>;
        UserServer(const Discovery::ptr& discovery_client,
                     const Registry::ptr& registry_client,
                     const std::shared_ptr<elasticlient::Client>& es_client,
                     const std::shared_ptr<odb::core::database>& mysql_client,
                     const std::shared_ptr<sw::redis::Redis>& redis_client,
                     const std::shared_ptr<brpc::Server>& brpc_server
        ): _discovery_client(discovery_client),_registry_client(registry_client)
            ,_es_client(es_client),_mysql_client(mysql_client)
            ,_redis_client(redis_client),_brpc_server(brpc_server)
        {}
        ~UserServer() {}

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
            std::shared_ptr<sw::redis::Redis> _redis_client;
            std::shared_ptr<brpc::Server> _brpc_server;
    };
    // 用户管理服务器建造者模式 -- 建造服务器需要的对象，管理建造顺序
    class UserServerBuilder
    {
    public:
        UserServerBuilder() {}
        ~UserServerBuilder() {}
        
        //构造dms手机验证码客户端对象
        void make_dms_object(const std::string &accesskey_id,
            const std::string &accesskey_secret)
        {
            _dms_client = std::make_shared<DMSClient>(accesskey_id,accesskey_secret);
        }

        // 构造es客户端对象
        void make_es_object(const std::vector<std::string>& host_list)
        {
            _es_client = ElastiSearchFactory::create(host_list);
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
            const std::string &file_server_name)
        {
            _file_service_name = file_server_name;
            _mm_channels = std::make_shared<ServiceManager>();
            _mm_channels->delard(file_server_name);
            auto put_ch = std::bind(&ServiceManager::OnServiceOnline,_mm_channels.get(),std::placeholders::_1,std::placeholders::_2);
            auto del_ch = std::bind(&ServiceManager::OnServiceOffline,_mm_channels.get(),std::placeholders::_1,std::placeholders::_2);
            _discovery_client = std::make_shared<Discovery>(reg_host,base_server_name,put_ch,del_ch);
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
            if (!_redis_client)
            {
                LOG_ERROR("redis客户端未初始化成功");
                abort();
            }
            if (!_mm_channels)
            {
                LOG_ERROR("信道管理客户端未初始化成功");
                abort();
            }
            if (!_dms_client)
            {
                LOG_ERROR("手机验证码客户端未初始化成功");
                abort();
            }
            _brpc_server = std::make_shared<brpc::Server>();

            UserServiceImpl *userserver = new UserServiceImpl(
                _es_client,_mysql_client,_redis_client,
                _mm_channels,_file_service_name,_dms_client
            );

            // 业务逻辑处理对象添加到rpc调用的时候不能是在栈上的，在栈上会在执行完当前函数的时候自动释放了
            // 所有在设置  AddService 的时候需要SERVER_OWNS_SERVICE，将这个业务对象交给服务器管理释放
            auto ret = _brpc_server->AddService(userserver, brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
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
        UserServer::ptr build()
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
            UserServer::ptr server = std::make_shared<UserServer>(
                _discovery_client, _registry_client, _es_client,
                _mysql_client,_redis_client,_brpc_server
            );
            return server;
        }

    private:
        Registry::ptr _registry_client;

        std::shared_ptr<elasticlient::Client> _es_client;
        std::shared_ptr<odb::core::database> _mysql_client;
        std::shared_ptr<sw::redis::Redis> _redis_client;
        
        std::string _file_service_name;
        Discovery::ptr _discovery_client;
        ServiceManager::ptr _mm_channels;

        DMSClient::ptr _dms_client;

        std::shared_ptr<brpc::Server> _brpc_server;
    };
}
