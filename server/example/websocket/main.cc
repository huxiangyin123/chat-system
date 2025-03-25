#include<websocketpp/config/asio_no_tls.hpp>
#include<websocketpp/server.hpp>

typedef websocketpp::server<websocketpp::config::asio> server_t;
typedef server_t::message_ptr message_ptr;

using websocketpp::lib::placeholders::_1;

// websocket 连接成功的回调函数
void OnOpen(websocketpp::connection_hdl hdl)
{
    std::cout<<"连接成功"<<std::endl;
} 
// websocket 连接成功的回调函数
void OnClose(websocketpp::connection_hdl hdl)
{
    std::cout<<"连接关闭"<<std::endl;
} 
// websocket 连接收到消息的回调函数
void OnMessage(server_t *server,websocketpp::connection_hdl hdl,message_ptr msg)
{
    //1. 获得消息荷载，进行业务处理
    std::string body = msg->get_payload();
    std::cout<<"收到一条信息："<<body<<std::endl;
    //2. 对客户端进行响应
        //获得通讯连接
    auto conn = server->get_con_from_hdl(hdl);
    //发送数据
    conn->send(body + "-Hello !",websocketpp::frame::opcode::value::text);
}
int main()
{
    //1. 实例化服务对象
    server_t server;
    //2. 初始化日志输出 -- 关闭日志输出
    server.set_access_channels(websocketpp::log::alevel::none);
    //3. 初始化asio框架 -- asio框架是boost库中的网络io库
    server.init_asio();
    //4. 设置 消息处理/连接握手成功/连接关闭成功 回调函数
    server.set_open_handler(OnOpen);
    server.set_close_handler(OnClose);
    server.set_message_handler(std::bind(OnMessage,&server,std::placeholders::_1,std::placeholders::_2));
    //5. 启动地址复用
    server.set_reuse_addr(true);
    //6. 设置监听端口
    server.listen(8888);
    //7. 开始监听
    server.start_accept();
    //8. 启动服务器
    server.run();
    return 0;
}