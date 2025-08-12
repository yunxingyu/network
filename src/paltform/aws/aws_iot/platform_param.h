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

#define PLATFORM_PARAM PlatFormParam::GetInstance()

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

    IOT_PROPERTY(std::string, WillTopic, will_topic_)
    IOT_PROPERTY(std::string, ServiceTopic, service_topic_)
    IOT_PROPERTY(std::string, DocumentsTopic, documents_topic_)
    IOT_PROPERTY(std::string, ReplyTopic, reply_topic_)
    IOT_PROPERTY(std::string, PropertyTopic, property_topic_)

    void OnInit(); // 初始化参数
    
private:
    std::string will_topic_;
    std::string service_topic_;
    std::string documents_topic_;
    std::string reply_topic_;
    std::string property_topic_;
};


}
}