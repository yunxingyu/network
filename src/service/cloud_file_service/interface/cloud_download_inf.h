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
#include <functional>
#include "model_cloud_storage.h"

class CloudDownloadInf
{
public:
    CloudDownloadInf();

    virtual ~CloudDownloadInf() {}

    bool StartDownLoad(const std::string& download_url, const std::string& save_path, std::function<void(int)> callback);

    bool StartDownLoad(const std::string& download_url, const std::string& save_path);

    void StopDownload();

    bool IsDownloadFinished(bool& is_success);
   
    void RegisterDownloadProgressCallback(std::function<void(int)> callback);

private:
    std::atomic<bool> is_download_finish_     {true};
    std::atomic<bool> is_download_success_    {false};
    std::mutex download_mutex_;

    std::shared_ptr<ModelCloudStorage> download_obj_     {nullptr};
    std::function<void(int)> download_progress_callback_;
};