// 语音识别子服务服务器模块
#pragma once
#include <brpc/server.h> //brpc框架头文件
#include <butil/logging.h>

#include "asr.hpp"     //语音识别模块封装
#include "etcd.hpp"    //服务注册模块封装
#include "logger.hpp"  //日志系统模块封装
#include "speech.pb.h" //protobuf框架代码

namespace hxy_im
{
    // 1.继承hxy_im::SpeechService创建一个子类，实现rpc调用的业务逻辑 
    //  语音识别子服务提供给rpc调用的类 -- 实际业务逻辑类
    //hxy_im::SpeechService 是由speech.proto生成出来的.pb.h文件继承了protobuf::service
    class SpeechServiceImpl : public hxy_im::SpeechService
    {
    public:
        SpeechServiceImpl(const ASRClient::ptr &asr_client) : _asr_client(asr_client)
        {
        }
        ~SpeechServiceImpl() {}
        virtual void SpeechRecognition(google::protobuf::RpcController *controller,
                          const ::hxy_im::SpeechRecognitionReq *request,
                          ::hxy_im::SpeechRecognitionRsp *response,
                          ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            // 取到请求中的语音消息，进行语音转化
            std::string err;
            auto res = _asr_client->recognize(request->speech_content(), err);
            // 判断语音转换失败需要做的响应
            if (res.empty())
            {
                LOG_ERROR("{} 语音转换失败", request->request_id());
                response->set_request_id(request->request_id());
                response->set_success(false);
                response->set_errmsg("语音转换失败: " + err);
                return;
            }
            // 语音识别成功后组织响应返回
            response->set_recognition_result(res);
            response->set_request_id(request->request_id());
            response->set_success(true);
        }

    private:
        ASRClient::ptr _asr_client;
    };

    class SpeechServer
    {
    public:
        using ptr = std::shared_ptr<SpeechServer>;
        SpeechServer(const ASRClient::ptr &asr_client,
                     const Registry::ptr &rclient,
                     const std::shared_ptr<brpc::Server> &brpc_server)
            : _asr_client(asr_client), _rclient(rclient), _brpc_server(brpc_server)
        {
        }
        ~SpeechServer() {}

        // 搭建rpc服务器，启动服务器
        void start()
        {

            _brpc_server->RunUntilAskedToQuit();
        }
    private:
        ASRClient::ptr _asr_client;
        Registry::ptr _rclient;
        std::shared_ptr<brpc::Server> _brpc_server;
    };
    //语音转换服务器建造者模式 -- 建造服务器需要的对象，管理建造顺序
    class SpeechServerBuilder
    {
    public:
        SpeechServerBuilder() {}
        ~SpeechServerBuilder() {}
        // 构造语音识别客户端对象
        void make_asr_object(const std::string &app_id,
                             const std::string &api_key,
                             const std::string &secret_key)
        {
            _asr_client = std::make_shared<ASRClient>(app_id,api_key,secret_key);
        }
        // 构造服务注册客户端对象
        void make_reg_object(const std::string &reg_host,
                             const std::string &server_name,
                             const std::string &access_host)
        {
            _rclient = std::make_shared<Registry>(reg_host);
            _rclient->registry(server_name,access_host);
        }
        // 构建rpc服务器对象
        void make_rpc_object(uint16_t port, int32_t timeout, uint8_t num_threads)
        {
            _brpc_server = std::make_shared<brpc::Server>();
            //向rpc服务器添加心得服务处理对象
            if(!_asr_client)
            {
                LOG_ERROR("语音识别客户端未初始化成功");
                abort();
            }
            SpeechServiceImpl* speechserver = new SpeechServiceImpl(_asr_client); 
            //业务逻辑处理对象添加到rpc调用的时候不能是在栈上的，在栈上会在执行完当前函数的时候自动释放了
            //所有在设置  AddService 的时候需要SERVER_OWNS_SERVICE，将这个业务对象交给服务器管理释放
            auto ret = _brpc_server->AddService(speechserver,brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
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
        SpeechServer::ptr build()
        {
            if(!_asr_client)
            {
                LOG_ERROR("语音识别客户端未初始化成功");
                abort();
            }
            if(!_rclient)
            {
                LOG_ERROR("服务注册客户端未初始化成功");
                abort();
            }
            if(!_brpc_server)
            {
                LOG_ERROR("brpc客户端未初始化成功");
                abort();
            }
            SpeechServer::ptr speechserver = std::make_shared<SpeechServer>(_asr_client,_rclient,_brpc_server);
            return speechserver;
        }
    private:
        ASRClient::ptr _asr_client;
        Registry::ptr _rclient;
        std::shared_ptr<brpc::Server> _brpc_server;
    };
}
