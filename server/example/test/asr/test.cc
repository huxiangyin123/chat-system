#include "../../../common/asr.hpp"
#include<gflags/gflags.h>


DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");

DEFINE_string(app_id,"118219723","语音平台应用ID");
DEFINE_string(api_key,"bI7vL3JUgCFzPhm4SJWeO39g","语音平台的apiID");
DEFINE_string(secret_key,"xENNNjGia30DKyB5dNUnutXxmzp8i33U","语言平台的api密钥");

int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    hxy_im::Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);

    hxy_im::ASRClient client(FLAGS_app_id,FLAGS_api_key,FLAGS_secret_key);
    std::string file_content;
    aip::get_file_content("./16k.pcm", &file_content);

    std::string err;
    std::string ret = client.recognize(file_content,err);
    std::cout<<ret<<std::endl;
    return 0;
}