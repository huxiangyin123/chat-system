#include <cstdlib>
#include <iostream>
#include <alibabacloud/core/AlibabaCloud.h>
#include <alibabacloud/core/CommonRequest.h>
#include <alibabacloud/core/CommonClient.h>
#include <alibabacloud/core/CommonResponse.h>

using namespace std;
using namespace AlibabaCloud;

int main( int argc, char** argv )
{
    AlibabaCloud::InitializeSdk();
    AlibabaCloud::ClientConfiguration configuration( "cn-qingdao" );
    // specify timeout when create client.
    configuration.setConnectTimeout(1500);
    configuration.setReadTimeout(4000);
    std::string accesskey_id = "LTAI5tNVTJDiaC7ZTxyrrDJN";
    std::string accesskey_secret = "68UOUwcUNodPQ4wrOsoL3LbHp4J67U";
    AlibabaCloud::Credentials credential(accesskey_id, accesskey_secret);
    /* use STS Token
    credential.setSessionToken( getenv("ALIBABA_CLOUD_SECURITY_TOKEN") );
    */
    AlibabaCloud::CommonClient client( credential, configuration );
    AlibabaCloud::CommonRequest request(AlibabaCloud::CommonRequest::RequestPattern::RpcPattern);
    request.setHttpMethod(AlibabaCloud::HttpRequest::Method::Post);
    request.setDomain("dysmsapi.aliyuncs.com");
    request.setVersion("2017-05-25");
    //request.setQueryParameter("Action", "CreateSmsSign");
    request.setQueryParameter("Action", "SendSms");
    request.setQueryParameter("SignName", "阿里云短信测试");
    request.setQueryParameter("TemplateCode", "SMS_154950909");
    request.setQueryParameter("PhoneNumbers", "13178723413");
    request.setQueryParameter("TemplateParam", "{\"code\":\"987655\"}");


    auto response = client.commonResponse(request);
    if (response.isSuccess()) {
        printf("request success.\n");
        printf("result: %s\n", response.result().payload().c_str());
    } else {
        printf("error: %s\n", response.error().errorMessage().c_str());
        printf("request id: %s\n", response.error().requestId().c_str());
    }

    AlibabaCloud::ShutdownSdk();
    return 0;
}