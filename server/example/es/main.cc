#include"../common/icsearch.hpp"
#include<gflags/gflags.h>
#include<thread>

DEFINE_bool(mode,false,"这是日志测试选择模式 true为开发模式 false 为测试模式");
DEFINE_string(file,"","这是日志开发模式下选择输入的文件路径");
DEFINE_uint32(level,1,"这是日志的输出等级限定，默认为debug");

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    Init_logger(FLAGS_mode,FLAGS_file,FLAGS_level);
    //创建索引
    std::vector<std::string> url({"http://127.0.0.1:9200/"});
    std::shared_ptr<elasticlient::Client> client(std::make_shared<elasticlient::Client>(url));
    ESIndex index(client,"test_user","_doc");
    bool ret = index.append("nickname").append("phone","keyword","standard",true).create();
    if(ret == false)
    {
        LOG_ERROR("索引创建失败~");
    }else{
        LOG_ERROR("索引创建成功");
    }
    //数据的新增
    ret =ESInsert(client,"test_user")
        .append("nickname","张三")
        .append("phone","1234567")
        .insert("00001");
    if(ret == false)
    {
        LOG_DEBUG("新增数据失败！");
    }else{
        LOG_ERROR("新增索引成功");
    }
    // //数据的修改
    ret = ESInsert (client,"test_user")
        .append("nickname","张三")
        .append("phone","8901234")
        .insert("00001");
    if(ret == false)
    {
        LOG_DEBUG("修改数据失败！");
    }else{
        LOG_ERROR("修改数据成功");
    }

    //std::this_thread::sleep_for(std::chrono::seconds(3));

    //数据的搜索
    Json::Value user = ESSearch (client,"test_user")
        .append_should_match("phone.keyword","8901234")
        //.append_must_not_terms("nickname.keyword",{"张三"})
        .Search();
    if(user.empty() || user.isArray() == false)
    {
        LOG_DEBUG("数据为空或者数据不是数组类型");
        return -1;
    }else{
        LOG_ERROR("检索成功");
    }
    LOG_DEBUG("检索的条数为：{}",user.size());
    for(int i = 0;i<user.size();i++)
    {
        LOG_INFO("nickname:{}",user[i]["_source"]["nickname"].asString());
    }

    ESRmove remove(client,"test_user");
    ret = remove.remove("00001");
    if(ret == false)
    {
        LOG_DEBUG("删除数据失败");
    }else{
        LOG_ERROR("删除数据成功");
    }
    return 0;
}