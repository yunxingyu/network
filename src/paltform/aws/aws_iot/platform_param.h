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

#define IOT_PROPERTY(Type, FunName, variable) \
    Type FunName() \
    { \
        return variable; \
    } \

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

    IOT_PROPERTY(std::string, Sn, sn_)
    IOT_PROPERTY(std::string, CertPath, cert_path_)
    IOT_PROPERTY(std::string, KeyPath, key_path_)
    IOT_PROPERTY(std::string, CaPath, ca_path_)
    IOT_PROPERTY(std::string, Host, host_url_)
    IOT_PROPERTY(std::string, UserId, user_id_)

    IOT_PROPERTY(std::string, WillTopic, will_topic_)
    IOT_PROPERTY(std::string, ServiceTopic, service_topic_)
    IOT_PROPERTY(std::string, ReplyTopic, reply_topic_)
    IOT_PROPERTY(std::string, PropertyTopic, property_topic_)

    void OnInit(); // 初始化参数

    void RequestAwsHost(std::string& user_id);

private:
    std::string sn_; // 设备序列号
    std::string host_url_; // aws主机地址
    std::string cert_path_; // 证书路径
    std::string key_path_; // 密钥路径
    std::string ca_path_; // 根证书路径
    std::string user_id_; // 用户id

    std::string will_topic_;
    std::string service_topic_;
    std::string reply_topic_;
    std::string property_topic_;
};


}
}