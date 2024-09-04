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

    /**
     * @brief 设置上传文件，判断是否需要开启上传进程
     * @param map_time 
     * @param his_path_time 
     * @return true 
     * @return false 
     */
    bool SetUploadInfo(int map_time, int his_path_time);

    /**
     * @brief 开始上传地图等数据，先stop再start
     * @param map_time ==0 无需上传地图数据
     * @param his_path_time  ==0 无需上传地图数据
     * @param forbid_time   ==0 无需上传地图数据
     */
    void StartUploadThread();

    void StopUploadThread();

    bool IsThreadFinish()
    {
        return is_thread_finish_;
    }

private:
    /** 
     * @brief: 上传日志线程
    */
    void UploadThread();

    /**
     * @brief 上传地图数据
     */
    int UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len);

private:
    int map_time_;
    int his_path_time_;
    bool is_need_upload_map_        {false};
    bool is_need_upload_his_path_   {false};

    std::atomic<bool> stop_thread_          {true};
    std::atomic<bool> is_thread_finish_     {true};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
    std::mutex map_mutex_;
};