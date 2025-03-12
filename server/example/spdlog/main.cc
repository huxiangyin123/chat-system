#include <gflags/gflags.h>
#include "./logger.hpp"

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");


int main(int argc,char*argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);
    LOG_TRACE("你好，{}","世界");
    LOG_INFO("你好，{}","世界");
    LOG_DEBUG("你好，{}","世界");
    LOG_WARN("你好，{}","世界");
    LOG_ERROR("你好，{}","世界");
    LOG_FATAL("你好，{}","世界");
    return 0;
}