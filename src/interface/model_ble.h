/**
 * @file iot_ble_inf.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 蓝牙接口类
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <string>
#include <memory>

class ModelBle
{
public:

    ModelBle(){}
    virtual ~ModelBle(){}

    virtual void OnInit() = 0;

    /**
     * @brief 开始蓝牙服务
     */
    virtual void Start() = 0;

    /**
     * @brief 停止蓝牙服务
     */
    virtual void Stop() = 0;

    /**
     * @brief 发布建图实时路径
     * @param path 
     * @param len 
     */
    virtual void PubData(uint8_t cmd, const char* data, uint32_t len) = 0;

};
