#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_upload_inf.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class MapForbidUploadThread
{
public:
    MapForbidUploadThread();
    ~MapForbidUploadThread(){
        stop_write_thread_ = true;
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
    bool SetUploadInfo(int forbid_time);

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
    int forbid_time_;
    bool is_need_upload_forbid_   {false};

    std::atomic<bool> stop_thread_          {true};
    std::atomic<bool> stop_write_thread_    {false};
    std::atomic<bool> is_thread_finish_     {true};

    std::mutex map_mutex_;
    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
};