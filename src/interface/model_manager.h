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

#include "model_remote_stream.h"
#include "model_iot_network.h"
#include "model_cloud_storage.h"
#include "model_ble.h"
#include "service_manager.h"
#include "ld_log.h"

class ModelManager
{
private:
    std::shared_ptr<ModelIotNetwork> iot_network_ptr_                   {nullptr};
    std::shared_ptr<CloudStorageFactory> cloud_storage_factory_ptr_     {nullptr};
    std::shared_ptr<ModelBle> ble_model_ptr_                            {nullptr};
    std::shared_ptr<IModelRemoteStream> remote_stream_ptr_              {nullptr};
    std::shared_ptr<ServiceManager> service_manager_ptr_                {nullptr};

private:
    ModelManager(/* args */){
        service_manager_ptr_ = std::make_shared<ServiceManager>();
    }

public:
    static ModelManager* Instance() {
        static ModelManager model_manager;
        return &model_manager;
    }

    ~ModelManager(){}

    /**
     * @brief 注册Iot平台接口
     */
    void SetIotNetWorkModel(std::shared_ptr<ModelIotNetwork> iot_network_ptr);

    /**
     * @brief 注册云存储接口
     */
    void SetCloudStorageFactory(std::shared_ptr<CloudStorageFactory> cloud_storage_factory_ptr);

    /**
     * @brief 注册蓝牙接口
     */
    void SetModelBle(std::shared_ptr<ModelBle> ble_model_ptr);

    void SetRemoteStreamModel(std::shared_ptr<IModelRemoteStream> rs_ptr);

    void OnInit();

    void Start();

    void Stop();

    // 获取Iot平台接口
    std::shared_ptr<ModelIotNetwork> IotNetWorkModel();

    // 获取云存储接口
    std::shared_ptr<ModelCloudStorage> CreateCloudStorageModel();

    // 获取蓝牙接口
    std::shared_ptr<ModelBle> BleModel();

    // 获取远端推流接口
    std::shared_ptr<IModelRemoteStream> RemoteStreamModel();
};
