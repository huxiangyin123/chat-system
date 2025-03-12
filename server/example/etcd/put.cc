#include<iostream>
#include<etcd/Client.hpp>
#include<etcd/KeepAlive.hpp>
#include<etcd/Response.hpp>
#include<thread>

int main(int argc ,char* argv[])
{
    //设置注册主机地址
    std::string registry_host = "http://127.0.0.1:2379";
    //设置键值对信息
    std::string server_key = "/service/user/instance1";
    //设置服务主机地址
    std::string server_host = "http://127.0.0.1:8080";

    //实例化etcd对象
    etcd::Client etcd(registry_host);
    //设置租借时间
    //etcd::Response resp = etcd.leasegrant(3).get();
    //获取租约id
    //auto least_id = resp.value().lease();
    //创建客户端前，设置一个存活三秒的保活对象
    auto keepalive = etcd.leasekeepalive(3).get();
    auto lease_id = keepalive->Lease(); //获取保活对象id
    //创建客户端 进行注册服务
    auto resp_task1 = etcd.put(server_key,server_host,lease_id);
    auto resp1 = resp_task1.get();
    if(resp1.is_ok() == false)
    {
        std::cout<<"客户端创建失败，原因为："<<resp1.error_message()<<std::endl;
        return -1;
    }
    auto resp_task2 = etcd.put("/service/user/instance2","http://127.0.0.1:9090");
    auto resp2 = resp_task2.get();
    if(resp2.is_ok() == false)
    {
        std::cout<<"客户端创建失败，原因为："<<resp2.error_message()<<std::endl;
        return -1;
    }
    std::this_thread::sleep_for(std::chrono::seconds(10));
    return 0;
}