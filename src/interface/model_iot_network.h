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

class ModelIotNetwork {
public:
    ModelIotNetwork() {}

    virtual ~ModelIotNetwork() {}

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
     * @brief 推送数据
     * @param data
     * @param len
     */
    virtual void PushData(const char *data, int len) = 0;

    /**
     * @brief 推送服务主题应答数据（指令应答通道，默认空实现）
     * @param data
     * @param len
     */
    virtual void PushServiceData(const char *data, int len) {}

    /**
     * @brief 是否连接
     * @return true
     * @return false
     */
    virtual bool IsConnected() = 0;
};