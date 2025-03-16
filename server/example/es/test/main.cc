#include<elasticlient/client.h>
#include<cpr/response.h>
#include<iostream>

int main()
{
    //1.构造es客户端
    elasticlient::Client client({"http://127.0.0.1:9200/"});   //请求url不要忘记最后最后的/根目录
    //2.发起搜索请求
    //请求失败不能让整个程序退出，需要进行捕获异常
    try{
        auto rsp = client.search("user","_doc",R"({"query": { "match_all":{} } })");
        std::cout<<rsp.status_code<<std::endl;
        std::cout<<rsp.text<<std::endl;
    }
    catch(const std::exception& e)
    {
        std::cout<<"捕获的异常 : "<<e.what()<<std::endl;
    }
    //3.打印响应状态码和响应正文
    return 0;
}