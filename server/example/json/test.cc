#include<jsoncpp/json/json.h>
#include<iostream>
#include<sstream>
#include<memory>

bool serialization(const Json::Value& value,std::string& dst)
{
    Json::StreamWriterBuilder swb;
    std::unique_ptr<Json::StreamWriter> sw(swb.newStreamWriter());
    std::stringstream ss;
    int ret = sw->write(value,&ss);
    if(ret != 0)
    {
        std::cout<<"序列化失败！"<<std::endl;
        return false;
    }
    dst = ss.str();
    return true;
}

bool deserialization(const std::string& ser,Json::Value* val)
{
    Json::CharReaderBuilder crb;
    std::unique_ptr<Json::CharReader> cr(crb.newCharReader());
    std::string err;
    bool ret = cr->parse(ser.c_str(),ser.c_str()+ser.size(),val,&err);
    if(ret == false)
    {
        std::cout<<"反序列化失败！原因："<<err<<std::endl;
        return false;
    }
    return true;
}

int main()
{
    Json::Value stu;
    stu["姓名"] = "张三";
    stu["年龄"] = 18;
    std::vector<double> score = {90,80.5,88.5};
    stu["成绩"].append(score[0]);
    stu["成绩"].append(score[1]);
    stu["成绩"].append(score[2]);

    std::string ser;
    serialization(stu,ser);
    std::cout<<ser<<std::endl;

    Json::Value reser;
    deserialization(ser,&reser);
    std::cout<<reser["姓名"].asString()<<std::endl;
    std::cout<<reser["年龄"].asInt()<<std::endl;
    int n = reser["成绩"].size();
    for(int i = 0;i<n;++i)
    {
        std::cout<<reser["成绩"][i].asFloat()<<std::endl;
    }
    return 0;
}