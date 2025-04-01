#pragma once
#include <cstdlib>
#include <iostream>
#include <alibabacloud/core/AlibabaCloud.h>
#include <alibabacloud/core/CommonRequest.h>
#include <alibabacloud/core/CommonClient.h>
#include <alibabacloud/core/CommonResponse.h>
#include "logger.hpp"

namespace hxy_im
{

    // 设计思想：直接调用阿里云验证码api提供的接口，将其封装，只需要提供一个发送验证码接口，传入手机号和验证码即可
    class DMSClient
    {
    public:
        using ptr = std::shared_ptr<DMSClient>;
        DMSClient(const std::string &accesskey_id,
                  const std::string &accesskey_secret)
        {
            AlibabaCloud::InitializeSdk();
            AlibabaCloud::ClientConfiguration configuration("cn-qingdao");
            configuration.setConnectTimeout(1500);
            configuration.setReadTimeout(4000);
            AlibabaCloud::Credentials credential(accesskey_id, accesskey_secret);
            _client = std::make_unique<AlibabaCloud::CommonClient>(credential, configuration);
        }

        ~DMSClient()
        {
            AlibabaCloud::ShutdownSdk();
        }
        // 发送验证码，需要传入手机号和对于的验证码
        bool send(const std::string &phone, const std::string &code)
        {
            AlibabaCloud::CommonRequest request(AlibabaCloud::CommonRequest::RequestPattern::RpcPattern);
            request.setHttpMethod(AlibabaCloud::HttpRequest::Method::Post);
            request.setDomain("dysmsapi.aliyuncs.com");
            request.setVersion("2017-05-25");
            request.setQueryParameter("Action", "SendSms");
            request.setQueryParameter("SignName", "阿里云短信测试");
            request.setQueryParameter("TemplateCode", "SMS_154950909");
            request.setQueryParameter("PhoneNumbers", phone);
            std::string param_code = "{\"code\":\"" + code + "\"}";
            request.setQueryParameter("TemplateParam", param_code);
            auto response = _client->commonResponse(request);
            if (!response.isSuccess())
            {
                LOG_ERROR("验证码发送失败：{}", response.error().errorMessage());
                return false;
            }
            return true;
        }

    private:
        std::unique_ptr<AlibabaCloud::CommonClient> _client;
    };

}