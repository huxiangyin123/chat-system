// 实现文件存储子服务
// 1. 实现文件rpc服务类 --- 实现rpc调用的业务处理接口
// 2. 实现文件存储子服务的服务器类
// 3. 实现文件存储子服务类的构造者

#include <brpc/server.h> //brpc框架头文件
#include <butil/logging.h>

#include "etcd.hpp"   //服务注册模块封装
#include "logger.hpp" //日志系统模块封装
#include "util.hpp"
#include "file.pb.h"  //protobuf框架代码
#include "base.pb.h"

namespace hxy_im
{
    class FileServiceImpl : public hxy_im::FileService
    {
    public:
        FileServiceImpl(const std::string& storage_path):
        _storage_path(storage_path)
        {
            umask(0);
            mkdir(_storage_path.c_str(),0755);
            if(_storage_path.back() != '/') _storage_path.push_back('/');
        }
        ~FileServiceImpl() {}
        virtual void GetSingleFile(google::protobuf::RpcController *controller,
                                   const ::hxy_im::GetSingleFileReq *request,
                                   ::hxy_im::GetSingleFileRsp *response,
                                   ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            response->set_request_id(request->request_id());
            //获取请求的文件id -- 文件名
            std::string fid = request->file_id();
            std::string path = _storage_path + fid;
            std::string body;
            //读取文件数据
            auto ret = hxy_im::readFile(path,body);
            if(ret == false)
            {
                LOG_ERROR("{} 请求读取文件失败！",request->request_id());
                response->set_success(false);
                response->set_errmsg("读取文件失败");
                return;
            }
            //组织响应
            response->set_success(true);
            response->mutable_file_data()->set_file_id(fid);
            response->mutable_file_data()->set_file_content(body);
        }
        virtual void GetMultiFile(google::protobuf::RpcController *controller,
                                   const ::hxy_im::GetMultiFileReq *request,
                                   ::hxy_im::GetMultiFileRsp *response,
                                   ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            //多文件获取需要进行遍历当前文件夹下多个文件上传
            response->set_request_id(request->request_id());
            for(int i = 0;i<request->file_id_list_size();i++)
            {
                //获取请求的文件id -- 文件名
                std::string fid = request->file_id_list(i);
                std::string path = _storage_path + fid;
                std::string body;
                //读取文件数据 -- 多文件读取只要有一个文件失败那这段请求就算失败
                auto ret = hxy_im::readFile(path,body);
                if(ret == false)
                {
                    LOG_ERROR("{} 请求读取多个文件失败！",request->request_id());
                    response->set_success(false);
                    response->set_errmsg("读取文件失败");
                    return;
                }
                //组织多个文件响应响应 -- 设计是map<string, FileDownloadData>类型 
                FileDownloadData fdd;
                fdd.set_file_id(fid);
                fdd.set_file_content(body);
                response->mutable_file_data()->insert({fid,fdd});
            }
            response->set_success(true);
        }
        virtual void PutSingleFile(google::protobuf::RpcController *controller,
                                   const ::hxy_im::PutSingleFileReq *request,
                                   ::hxy_im::PutSingleFileRsp *response,
                                   ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            //先给文件获取一个唯一的uuid
            response->set_request_id(request->request_id());
            std::string fid = hxy_im::uuid();
            std::string path = _storage_path + fid;
            //以组织的唯一id作为文件名将请求数据写入到服务器文件
            auto ret = hxy_im::writeFile(path,request->file_data().file_content());
            if(ret == false)
            {
                LOG_ERROR("{} 请求写入文件失败！",request->request_id());
                response->set_success(false);
                response->set_errmsg("写入文件失败");
                return;
            }
            //组织响应
            response->mutable_file_info()->set_file_id(fid);
            response->mutable_file_info()->set_file_size(request->file_data().file_size());
            response->mutable_file_info()->set_file_name(request->file_data().file_name());
            response->set_success(true);
        }
        virtual void PutMultiFile(google::protobuf::RpcController *controller,
                                   const ::hxy_im::PutMultiFileReq *request,
                                   ::hxy_im::PutMultiFileRsp *response,
                                   ::google::protobuf::Closure *done)
        {
            brpc::ClosureGuard rpc_guard(done);
            //先给文件获取一个唯一的uuid
            response->set_request_id(request->request_id());
            for(int i = 0;i<request->file_data_size();i++)
            {
                std::string fid = hxy_im::uuid();
                std::string path = _storage_path + fid;
                auto ret = hxy_im::writeFile(path,request->file_data(i).file_content());
                if(ret == false)
                {
                    LOG_ERROR("{} 请求写入文件失败！",request->request_id());
                    response->set_success(false);
                    response->set_errmsg("写入文件失败");
                    return;
                }
                hxy_im::FileMessageInfo* info = response->add_file_info();
                info->set_file_id(fid);
                info->set_file_size(request->file_data(i).file_size());
                info->set_file_name(request->file_data(i).file_name());
            }
            response->set_success(true);
        }
        private:
            std::string _storage_path;
    };

    class FileServer
    {
    public:
        using ptr = std::shared_ptr<FileServer>;
        FileServer(const Registry::ptr &rclient,
                const std::shared_ptr<brpc::Server> &brpc_server)
            :  _rclient(rclient), _brpc_server(brpc_server)
        {
        }
        ~FileServer() {}

        // 搭建rpc服务器，启动服务器
        void start()
        {
            _brpc_server->RunUntilAskedToQuit();
        }
    private:
        Registry::ptr _rclient;
        std::shared_ptr<brpc::Server> _brpc_server;
    };
    //文件上传下载服务器建造者模式 -- 建造服务器需要的对象，管理建造顺序
    class FileServerBuilder
    {
    public:
        FileServerBuilder() {}
        ~FileServerBuilder() {}
        // 构造服务注册客户端对象
        void make_reg_object(const std::string &reg_host,
                             const std::string &server_name,
                             const std::string &access_host)
        {
            _rclient = std::make_shared<Registry>(reg_host);
            _rclient->registry(server_name,access_host);
        }
        // 构建rpc服务器对象
        void make_rpc_object(uint16_t port, int32_t timeout, uint8_t num_threads,const std::string& path = "./data/")
        {
            _brpc_server = std::make_shared<brpc::Server>();
            //向rpc服务器添加心得服务处理对象
            FileServiceImpl* fileserver = new FileServiceImpl(path); 
            //业务逻辑处理对象添加到rpc调用的时候不能是在栈上的，在栈上会在执行完当前函数的时候自动释放了
            //所有在设置  AddService 的时候需要SERVER_OWNS_SERVICE，将这个业务对象交给服务器管理释放
            auto ret = _brpc_server->AddService(fileserver,brpc::ServiceOwnership::SERVER_OWNS_SERVICE);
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
        FileServer::ptr build()
        {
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
            std::shared_ptr<FileServer> server =std::make_shared<FileServer>(_rclient,_brpc_server);
            return server;
        }
    private:
        Registry::ptr _rclient;
        std::shared_ptr<brpc::Server> _brpc_server;
    };

}
