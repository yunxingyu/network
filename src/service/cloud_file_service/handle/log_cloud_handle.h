#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "cloud_upload_inf.h"

class LogCloudHandle
{
public:
    LogCloudHandle();
    ~LogCloudHandle(){
        stop_thread_ = true;
    }

    void OnInit();

    void StartUploadThread();

    void StopUploadThread();

    bool IsThreadFinish()
    {
        return is_thread_finish_;
    }

private:

    void UploadThread();

private:
    std::atomic<bool> stop_thread_          {false};
    std::atomic<bool> is_thread_finish_     {false};

    std::shared_ptr<CloudUploadInf> upload_inf_ptr_   {nullptr};
};
