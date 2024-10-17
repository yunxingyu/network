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

/**
 * @brief 云存储服务接口对象
 */
class ModelCloudStorage
{
public:

    ModelCloudStorage(){}

    virtual ~ModelCloudStorage(){}

    virtual int OnInit() = 0;

    /**
     * @brief 上传文件接口
     * @param param 
     * @return int 
     */
    virtual int UploadFile(const std::string& param, const std::string& file_path, int timeout = 0) = 0;

    /**
     * @brief 上传文件接口
     * @param param 参数列表
     * @param data 上传数据
     * @param len 数据长度
     * @return int 
     */
    virtual int UploadFile(const std::string& param, const char* data, long len, int timeout = 0) = 0;

    /**
     * @brief 下载文件接口
     * @param param 
     * @return int 
     */
    virtual int DownLoadFile(const std::string& param, int timeout = 0) = 0;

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

};

/**
 * @brief 创建云存储服务接口对象
 */
class CloudStorageFactory
{
public:
    CloudStorageFactory(){}

    virtual ~CloudStorageFactory() {}

    virtual std::shared_ptr<ModelCloudStorage> CreateObj() = 0;

};