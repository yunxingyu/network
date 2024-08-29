#pragma once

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
    MapDataUploadThread(int map_time,int his_path_time);
    ~MapDataUploadThread(){
        stop_write_thread_ = true;
        stop_thread_ = true;
    }

    void OnInit();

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

    std::atomic<bool> stop_thread_          {false};
    std::atomic<bool> stop_write_thread_    {false};
    std::atomic<bool> is_thread_finish_     {false};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
};