#pragma once

/**
 * @file upload_inf.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 上传文件接口；执行上传操作
 * @version 0.1
 * @date 2024-08-15
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include <stdint.h>
#include <functional>
#include <map>
#include "model_cloud_storage.h"

class CloudUploadInf
{
public:
    CloudUploadInf();

    virtual ~CloudUploadInf() {}

    bool StartUpload(const std::string& upload_param, const std::string& file_path, int timeout = 0);

    bool StartUpload(const std::string& upload_param, const char* file_data, uint64_t len, int timeout = 0);

    void StopUpload();

    bool IsUploadFinished(bool& is_success);
   
    void RegisterUploadProgressCallback(std::function<void(int)> callback);

    void RegisterFinishCallBack(std::function<void()> callback); // 上传完成

private:
    std::atomic<bool> is_upload_finish_     {true};
    std::atomic<bool> is_upload_success_    {false};
    std::mutex upload_mutex_;

    std::shared_ptr<ModelCloudStorage> upload_obj_     {nullptr};
    std::function<void(int)> upload_progress_callback_;
    std::function<void()> finish_callback_;
};