#include<iostream>
#include<gflags/gflags.h>

DEFINE_string(ip,"127.0.0.1","这是服务端的监听ip地址，格式为127.0.0.1");
DEFINE_uint32(port,8080,"这是服务端的端口，默认为8080");
DEFINE_bool(debug_enable,false,"是否启用调试");

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);

    std::cout<<FLAGS_ip<<std::endl;
    std::cout<<FLAGS_port<<std::endl;
    std::cout<<FLAGS_debug_enable<<std::endl;
    return 0;
}