#include "download.h"
#include "ld_log.h"
#include "event_data_define.h"

DownLoad *DownLoad::instance_ = nullptr;

DownLoad::DownLoad() {}

DownLoad *DownLoad::GetInstance() {
    if (instance_ == nullptr) {
        instance_ = new DownLoad();
    }
    return instance_;
}

DownLoad::~DownLoad() {}

void DownLoad::StartDownLoad(const std::string &url, const std::string &file_dest_path, const std::string &flag_str, int timeout_sec) {
    if (url == "" || file_dest_path == "") {
        return;
    }
    if (thread_status_ == false) {
        LOGD("Start download %s to %s, timeout_sec[%d], flag_str[%s]", url.c_str(), file_dest_path.c_str(), timeout_sec, flag_str.c_str());
        thread_status_ = true;
        thread_ = std::thread(&DownLoad::DownLoadThread, this, url, file_dest_path, flag_str, timeout_sec);
        if (thread_.joinable()) {
            thread_.join();
        }
    }
}

void DownLoad::StopDownLoad() {
    if (thread_status_ == true) {
        thread_status_ = false;
        if (thread_.joinable()) {
            thread_.join();
        }
    }
}

void DownLoad::DownLoadThread(const std::string &url, const std::string &file_dest_path, const std::string &flag_str, int timeout_sec) {
    LOGD("url:%s, file_dest_path:%s", url.c_str(),file_dest_path.c_str());

    HttpRequest http_request;
    http_request.SetTimeout(timeout_sec);
    int download_progress = 0;
    int32_t ret = http_request.DownloadFile((const char *)url.c_str(), (const char *)file_dest_path.c_str(), [&](curl_off_t total, curl_off_t now) -> void {
        if (thread_status_ == false) {
            LOGD("Stop download file %s", url.c_str());
            return;
        }
        
        if (total == 0) {
            return;
        }

        int progress = (now * 100) / total;
        progress = progress >= 100 ? 100 : progress;
        if (progress % 2 == 0 && progress != download_progress) {
            LOGD("download package progress [%d]/[%d], progress = %d%%", (int)now, (int)total, progress);
            download_progress = progress;
            evb_.SendEvent(EV_DEBUGER_FIRMWARE_DOWNLOAD_PROGRESS, &download_progress, sizeof(download_progress));
        }
    });
    
    if (ret == 0) {
        LOGD("Download success");
        evb_.SendEvent(EV_DEBUGER_FIRMWARE_DOWNLOAD_SUCCESS, flag_str.c_str(), flag_str.size());
    } else {
        LOGD("Download fail");
        evb_.SendEvent(EV_DEBUGER_FIRMWARE_DOWNLOAD_FAIL, flag_str.c_str(), flag_str.size());
    }
    thread_status_ = false;
    LOGD("----------------DownLoad::DownLoadThread Finished-----------------------");
}

bool DownLoad::GetThreadStatus() {
    return thread_status_;
}