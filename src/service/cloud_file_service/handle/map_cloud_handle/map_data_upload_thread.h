#pragma once

/**
 * @file map_data_upload_thread.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 上传地图数据以及地图边界数据
 * @version 0.1
 * @date 2024-09-04
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_upload_inf.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class MapDataUploadThread
{
public:
    MapDataUploadThread();
    ~MapDataUploadThread(){
        stop_thread_ = true;
    }

    void OnInit();

    void StartUploadThread();

    void StopUploadThread();

    void SaveMapData();

    void DeleteMapData();

private:
    /** 
     * @brief: 上传日志线程
    */
    void UploadThread();

    /**
     * @brief 上传地图数据
     */
    int UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len);

    int UploadDataToCloud(const std::string& upload_param, const std::string& file_path);

    bool MapInfoIsChanged();
private:
    std::string has_uploading_path_id_;
    std::string has_uploading_map_id_;

    std::atomic<bool> stop_thread_          {true};
    std::atomic<bool> is_thread_finish_     {true};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
    std::mutex map_mutex_;
};