#include "../../common/dms.hpp"
#include<gflags/gflags.h>


DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");

DEFINE_string(key_id,"LTAI5tNVTJDiaC7ZTxyrrDJN","短信发送的id");
DEFINE_string(key_secret,"68UOUwcUNodPQ4wrOsoL3LbHp4J67U","短信发送的平台验证密钥");

void callback(const char* ch,size_t sz)
{
    std::string str;
    str.assign(ch,sz);
    std::cout<<str<<std::endl;
}

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    DMSClient client(FLAGS_key_id,FLAGS_key_secret);
    client.send("13178723413","556600");

    return 0;   
}