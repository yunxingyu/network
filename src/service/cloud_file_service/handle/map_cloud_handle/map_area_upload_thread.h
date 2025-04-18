#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include <map>
#include <nlohmann/json.hpp>
#include "cloud_upload_inf.h"

#if IOT_PLATFORM == AWS_IOT
#include "s3_protocol_define.h"
#endif

class MapAreaUploadThread
{
public:
    MapAreaUploadThread();
    ~MapAreaUploadThread(){
        stop_thread_ = true;
    }

    void OnInit();

    void StartUploadThread();

    void StopUploadThread();

    void StartUploadRidAreaThread();

    void StopUploadRidAreaThread();
    
private:
    /** 
     * @brief: 上传区域文件线程
    */
    void UploadThread();

    /**
     * @brief 载入禁区数据到文件
     * @return true 
     * @return false 
     */
    bool SaveDataToForbidFile();

    /**
     * @brief 清空所有数据
     */
    void ClearForbidFile();

    /**
     * @brief: 上传骑线区域文件线程
     */
    void UploadRidAreaThread();

private:
    std::string has_uploading_area_time_;

    std::atomic<bool> stop_thread_          {true};
    std::atomic<bool> is_thread_finish_     {true};

    std::atomic<bool> is_rid_uploading_     {false};

    std::mutex map_mutex_;
    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
};