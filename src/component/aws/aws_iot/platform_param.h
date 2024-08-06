#pragma once

/**
 * @file platform_param.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief平台相关参数
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <stdint.h>
#include <string>

namespace Aws
{
namespace Iot
{

class PlatFormParam
{
private:
    PlatFormParam(/* args */);
public:
    static PlatFormParam* GetInstance()
    {
        static PlatFormParam instance;
        return &instance;
    }

    ~PlatFormParam(){}

    void OnInit(); // 初始化参数

    void RequestAwsHost(std::string& user_id);

    std::string Sn(){
        return sn_;
    }

    std::string Host(){
        return host_url_;
    }

    std::string CertPath(){
        return cert_path_;
    }

    std::string KeyPath(){
        return key_path_;
    }

    std::string CaPath(){
        return ca_path_;
    }

    std::string UserId(){
        return user_id_;
    }

    std::string ReplyTopic(){
        return reply_topic_;
    }

    std::string PropertyTopic(){
        return property_topic_;
    }

    std::string ConfigTopic(){
        return config_topic_;
    }

private:
    std::string sn_; // 设备序列号
    std::string host_url_; // aws主机地址
    std::string cert_path_; // 证书路径
    std::string key_path_; // 密钥路径
    std::string ca_path_; // 根证书路径

    std::string user_id_; // 用户id
    std::string reply_topic_; // 服务主题
    std::string property_topic_; // 服务主题
    std::string config_topic_; // 服务主题
};


}
}