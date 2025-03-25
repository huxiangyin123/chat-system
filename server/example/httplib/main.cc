#include"../common/httplib.h"

int main()
{
    //初始化实例化对象
    httplib::Server server;
    //注册回调函数
    server.Get("/hi",[](const httplib::Request& req,httplib::Response& resp){
        std::cout<<req.method<<std::endl;
        std::cout<<req.path<<std::endl;
        for(auto& head : req.headers)
        {   
            std::cout<<head.first<<" : "<<head.second<<std::endl;
        }
        std::string body = "<html><body><h1>hello world</h1></body></html>";
        resp.set_content(body,"text/html");
        resp.status = 200;
    });
    //启动服务器
    server.listen("0.0.0.0",8888);
    return 0;
}