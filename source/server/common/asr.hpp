#pragma once
#include <string>
#include "logger.hpp"
#include "aip-cpp-sdk/speech.h"
class ASRClient
{
public:
    ASRClient(std::string app_id,std::string api_key,std::string secret_key)
    :_client(app_id,api_key,secret_key)
    {}
    std::string recognize(const std::string& speek_data)
    {
        Json::Value result = _client.recognize(speek_data,"pcm",16000,aip::null);
        if(result["err_no"].asInt()!=0)
        {
            LOG_ERR("语言识别失败 {}",result["err_msg"].asString());
            return "";
        }
        return result["result"][0].asString();
    }
private:
    aip::Speech _client;
};