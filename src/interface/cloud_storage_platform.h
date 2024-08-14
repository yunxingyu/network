/**
 * @file iot_cloud_storage.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief Iot云存储接口
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <string>
#include <memory>
#include <functional>

class IotEnvironment;

/**
 * @brief 云存储服务接口对象
 */
class CloudStoragePlatFormInf
{
public:

    CloudStoragePlatFormInf(IotEnvironment* iot_env) : iot_env_ptr_(iot_env) {}

    virtual ~CloudStoragePlatFormInf(){}

    virtual int OnInit() = 0;

    /**
     * @brief 上传文件接口
     * @param param 
     * @return int 
     */
    virtual int UploadFile(const std::string& param) = 0;

    /**
     * @brief 下载文件接口
     * @param param 
     * @return int 
     */
    virtual int DownLoadFile(const std::string& param) = 0;

    /**
     * @brief 注册上传进度回调接口
     */
    virtual void RegisterUploadProgress(std::function<void(int)> call_back) = 0;

    /**
     * @brief 注册下载进度回调接口
     */
    virtual void RegisterDownLoadProgress(std::function<void(int)> call_back) = 0;

    /**
     * @brief 中断上传接口
     */
    virtual void Stop() = 0;

protected:
    IotEnvironment* iot_env_ptr_    {nullptr};
};

/**
 * @brief 创建云存储服务接口对象
 */
class CloudStoragePlatFormFactory
{
public:
    CloudStoragePlatFormFactory(IotEnvironment* iot_env) : iot_env_ptr_(iot_env) {}

    virtual ~CloudStoragePlatFormFactory() {}

    virtual std::shared_ptr<CloudStoragePlatFormInf> CreateObj() = 0;

protected:
    IotEnvironment* iot_env_ptr_    {nullptr};
};