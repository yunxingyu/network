/**
 * @file iot_cloud_storage.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief Iot云存储接口
 * @version 0.1
 * @date 2024-08-01
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include <functional>
#include <memory>
#include <string>

/**
 * @brief 云存储服务接口对象
 */
class ModelCloudStorage {
public:
    ModelCloudStorage() {}

    virtual ~ModelCloudStorage() {}

    virtual int OnInit() = 0;

    /**
     * @brief 上传文件接口
     * @param param
     * @param call_back 上传进度回调（百分比0~99），可为空
     * @param s3_key 输出参数（可为空）：上传成功后回填完整S3对象key
     * @return int
     */
    virtual int UploadFile(const std::string &param, const std::string &file_path, int timeout = 0, std::function<void(int)> call_back = std::function<void(int)>(), std::string *s3_key = nullptr) = 0;

    /**
     * @brief 上传文件接口
     * @param param 参数列表
     * @param data 上传数据
     * @param len 数据长度
     * @return int
     */
    virtual int UploadFile(const std::string &param, const char *data, long len, int timeout = 0) = 0;

    /**
     * @brief 下载文件接口
     * @param param
     * @return int
     */
    virtual int DownLoadFile(const std::string &param, int timeout = 0, std::function<void(int)> call_back = std::function<void(int)>()) = 0;

    /**
     * @brief 结束当前传输任务
     */
    virtual void StopCurrentTask() = 0;

    /**
     * @brief 接触传输限制
     */
    virtual void ResetCurlTask() = 0;
};

/**
 * @brief 创建云存储服务接口对象
 */
class CloudStorageFactory {
public:
    CloudStorageFactory() {}

    virtual ~CloudStorageFactory() {}

    virtual std::shared_ptr<ModelCloudStorage> CreateObj() = 0;
};