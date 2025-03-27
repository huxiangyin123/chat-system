#include <ev.h>
#include <amqpcpp.h>
#include <amqpcpp/libev.h>
#include <openssl/ssl.h>
#include <openssl/opensslv.h>

int main()
{
    //1. 实例化底层网络通讯框架的I/O事件监控句柄
    auto *loop = EV_DEFAULT;
    //2. 实例化libEvHandler句柄 -- 将AMQP框架跟事件绑定起来
    AMQP::LibEvHandler handler(loop);
    //3. 实例化连接对象
    AMQP::Address address("amqp://root:123456@127.0.0.1:5672/");
    AMQP::TcpConnection connection(&handler, address);
    //4. 实例化信道对象
    AMQP::TcpChannel channel(&connection);
    //5. 声明交换机
    channel.declareExchange("test-exchange",AMQP::ExchangeType::direct)
        .onError([](const char* message){
            std::cout<<"声明交换机失败 ："<<message<<std::endl;
        })
        .onSuccess([](){
            std::cout<<"声明交换机成功\n";
        });
    //6. 声明队列
    channel.declareQueue("test-queue")
        .onError([](const char* message){
            std::cout<<"声明队列失败 ："<<message<<std::endl;
        })
        .onSuccess([](){
            std::cout<<"声明队列成功\n";
        });
    //7. 针对队列和交换机进行绑定
    channel.bindQueue("test-exchange","test-queue","test-queue-key")
        .onError([](const char* message){
            std::cout<<"绑定交换机和队列失败 ："<<message<<std::endl;
        })
        .onSuccess([](){
            std::cout<<"绑定交换机和队列成功\n";
        });
    //7. 订阅队列消息 
    channel.consume("test-queue","consume-tag")
        .onReceived([&channel](const AMQP::Message &message, uint64_t deliveryTag, bool redelivered){
            std::string msg;
            msg.assign(message.body(),message.bodySize());
            std::cout<<msg<<std::endl;
            channel.ack(deliveryTag);
        })
        .onError([](const char* message){
            std::cout<<"订阅消息失败 ："<<message<<std::endl;
        });
    //8. 启动网络底层网络通讯框架 -- 开启I/O
    ev_run(loop, 0);
    return 0;
}