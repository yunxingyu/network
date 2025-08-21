/**
 * @file platform_type.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief IoT平台类型定义和工具函数
 * @version 0.1
 * @date 2025-08-20
 * @copyright Copyright (c) {2025} 深圳乐动机器人版权所有
 */
#pragma once

#include "ld_log.h"

enum class PlatformType : int
{
    IOT_NULL = 0,
    AWS_IOT = 1,
    IROBOT_IOT = 2,
};

class PlatformUtils
{
public:
    /**
     * @brief 获取当前平台类型
     * @return PlatformType 当前平台类型
     */
    static inline PlatformType GetCurrentPlatformType()
    {
#ifdef IOT_PLATFORM_NAME
        switch (IOT_PLATFORM_NAME) {
            case 1:
                return PlatformType::AWS_IOT;
            case 2:
                return PlatformType::IROBOT_IOT;
            default:
                LOGW("Unknown IOT_PLATFORM_NAME: %d, defaulting to AWS IoT", IOT_PLATFORM_NAME);
                return PlatformType::AWS_IOT;
        }
#else
        LOGI("No IOT_PLATFORM_NAME defined, defaulting to AWS IoT");
        return PlatformType::AWS_IOT;
#endif
    }
    
    /**
     * @brief 判断是否为AWS IoT平台
     * @return true 是AWS IoT平台
     * @return false 不是AWS IoT平台
     */
    static inline bool IsAwsPlatform()
    {
        return GetCurrentPlatformType() == PlatformType::AWS_IOT;
    }
    
    /**
     * @brief 判断是否为iRobot IoT平台
     * @return true 是iRobot IoT平台
     * @return false 不是iRobot IoT平台
     */
    static inline bool IsIRobotPlatform()
    {
        return GetCurrentPlatformType() == PlatformType::IROBOT_IOT;
    }
};
