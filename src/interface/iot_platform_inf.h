/**
 * @file iot_platform_inf.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief Iot平台接口
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <string>
#include <memory>

class IotEnvironment;

class IotPlatformInf
{
public:

    IotPlatformInf(IotEnvironment* iot_env) : iot_env_ptr_(iot_env) {}

    virtual ~IotPlatformInf(){}

    virtual void OnInit() = 0;

    /**
     * @brief 开始连接
     */
    virtual void Start() = 0;

    /**
     * @brief 停止连接
     */
    virtual void Stop() = 0;

    /**
     * @brief 重置
     */
    virtual void Reset() = 0;

    /**
     * @brief 是否连接
     * @return true 
     * @return false 
     */
    virtual bool IsConnected() = 0;

protected:
    IotEnvironment* iot_env_ptr_    {nullptr};
};