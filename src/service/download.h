#ifndef _DOWN_LOAD_H
#define _DOWN_LOAD_H

#include "http_request.h"
#include "event_bus.h"
#include "event_def.h"
#include "file_utils.h"
#include <thread>

class DownLoad {
public:
    static DownLoad *GetInstance();
    ~DownLoad();
    DownLoad(const DownLoad &DownLoad) = delete;
    DownLoad &operator=(const DownLoad &DownLoad) = delete;

    void StartDownLoad(const std::string &url, const std::string &file_dest_path, const std::string &flag_str, int timeout_sec = 60);
    void StopDownLoad();
    bool GetThreadStatus();
private:
    static DownLoad * instance_;
    static std::mutex instance_mutex_;

    DownLoad();
    void DownLoadThread(const std::string &url, const std::string &file_dest_path, const std::string &flag_str, int timeout_sec);
    std::thread thread_;
    bool thread_status_{false};
    EventBus evb_;
};

#define DOWNLOAD DownLoad::GetInstance()
#endif //_DOWN_LOAD_H