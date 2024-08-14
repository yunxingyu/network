/**
 * @file iot_environment.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief IOT环境管理器。注册各个子模块，提供统一接口
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <iostream>
#include <memory>

#include "iot_platform_inf.h"
#include "iot_cloud_storage.h"
#include "iot_ble_inf.h"
#include "service_manager.h"
#include "ld_log.h"

class IotEnvironment
{
private:
    std::shared_ptr<IotPlatformInf> iot_platform_inf_ptr_                   {nullptr};
    std::shared_ptr<IotCloudStorageFactory> iot_cloud_storage_factory_ptr_  {nullptr};
    std::shared_ptr<IotBleInf> iot_ble_inf_ptr_                             {nullptr};
    std::shared_ptr<ServiceManager> service_manager_ptr_                    {nullptr};

public:
    IotEnvironment(/* args */){
        service_manager_ptr_ = std::make_shared<ServiceManager>(this);
    }
    ~IotEnvironment(){}

    /**
     * @brief 注册Iot平台接口
     */
    template<class T, class = typename std::enable_if<std::is_base_of<IotPlatformInf,T>::value>::type>
    void SetIotPlatformInfPtr()
    {
        iot_platform_inf_ptr_ = std::make_shared<T>(this);
    }

    /**
     * @brief 注册云存储接口
     */
    template<class T, class = typename std::enable_if<std::is_base_of<IotCloudStorageFactory,T>::value>::type>
    void SetIotCloudStorageFactory()
    {
        iot_cloud_storage_factory_ptr_ = std::make_shared<T>(this);
    }

    /**
     * @brief 注册蓝牙接口
     */
    template<class T, class = typename std::enable_if<std::is_base_of<IotBleInf,T>::value>::type>
    void setBleInfPtr() {
        iot_ble_inf_ptr_ = std::make_shared<T>(this);
    }

    void OnInit() {
        // if (service_manager_ptr_) {
        //     service_manager_ptr_->OnInit();
        // }

        // if(iot_platform_inf_ptr_){
        //     iot_platform_inf_ptr_->OnInit();
        // }

        if(iot_ble_inf_ptr_) {
            iot_ble_inf_ptr_->OnInit();
        }
    }

    void Start() {
        if (iot_ble_inf_ptr_) {
            iot_ble_inf_ptr_->Start();
        }
    }

    std::shared_ptr<IotPlatformInf> GetIotPlatformInfPtr()
    {
        return iot_platform_inf_ptr_;
    }

    std::shared_ptr<IotCloudStorageFactory> GetIotCloudStorageFactoryPtr()
    {
        return iot_cloud_storage_factory_ptr_;
    }

    std::shared_ptr<IotBleInf> GetIotBleInfPtr()
    {
        return iot_ble_inf_ptr_;
    }

    std::shared_ptr<ServiceManager> GetServiceManagerPtr(){
        return service_manager_ptr_;
    }
};
