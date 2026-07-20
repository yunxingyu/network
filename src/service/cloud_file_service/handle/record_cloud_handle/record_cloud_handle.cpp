#include "record_cloud_handle.h"
#include "file_param_info.h"
#include "file_utils.h"
#include "ld_log.h"
#include "path_util.h"
#include "platform_type.h"
#include "model_manager.h"
#include <ctime>
#include <filesystem>

#define MOW_RECORD_PATH_DIR "/mnt/UDISK/mow_record" // 割草记录文件存储位置

namespace fs = std::filesystem;

RecordCloudHandle::RecordCloudHandle() : record_file_manager_ptr_(std::make_shared<RecordFileManager>()), upload_inf_ptr_(std::make_shared<CloudUploadInf>()) {
    record_file_manager_ptr_->OnInit();
    upload_obj_ = ModelManager::Instance()->CreateCloudStorageModel();
    LOGW("upload_obj_:%p", upload_obj_.get());
}

void RecordCloudHandle::OnInit() {}

bool RecordCloudHandle::IsNeedUpload() {
    std::vector<std::string> file_list;
    int record_file_num = record_file_manager_ptr_->EntryRecordFile(file_list);

    if (record_file_num > 0) {
        return true;
    }

    return false;
}

void RecordCloudHandle::StartUploadThread() {
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (is_thread_finish_) {
        LOGD("RecordCloudHandle::StartUploadThread +++++ ");
        stop_thread_ = false;
        is_thread_finish_ = false;
        std::thread(&RecordCloudHandle::UploadThread, this).detach();
    }
}

void RecordCloudHandle::StopUploadThread() {
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (!stop_thread_) {
        stop_thread_ = true;
        LOGD("RecordCloudHandle::StopUploadThread +++++ ");
    }
}

void RecordCloudHandle::SaveMowRecord(const ModMowRecordFb &mow_record_fb) {
    LOGD("RecordCloudHandle::SaveMowRecord mow_type:%d, mow_time:%d, mow_area:%d, recharge_times:%d, start_reason:%d, end_reason:%d, start_time:%lld, end_time:%lld",
         mow_record_fb.mow_type, mow_record_fb.mow_time, mow_record_fb.mow_area, mow_record_fb.recharge_times, mow_record_fb.start_reason, mow_record_fb.end_reason, mow_record_fb.start_time, mow_record_fb.end_time);
    record_file_manager_ptr_->SaveRecordFile(mow_record_fb);
}

void RecordCloudHandle::DeleteMowRecord() {
    record_file_manager_ptr_->DeleteAllRecordFile();
}

void RecordCloudHandle::UploadThread() {
    LOGD("RecordCloudHandle::UploadThread Start===========");

    // 上传文件
    while (!stop_thread_) {
        std::vector<std::string> file_time_set;
        record_file_manager_ptr_->EntryRecordFile(file_time_set);

        for (auto it = file_time_set.rbegin(); it != file_time_set.rend(); ++it) {
            std::string file_path = std::string(MOW_RECORD_FILE_DIR) + "/" + *it;
            LOGD("RecordCloudHandle::UploadThread file_path:%s", file_path.c_str());
            UploadRecord(file_path);
        }

        SleepMs(100);
    }

    is_thread_finish_ = true;
    LOGD("RecordCloudHandle::UploadThread End===========");
}

int RecordCloudHandle::UploadRecord(std::string file_path) {
    std::string file_name = fs::path(file_path).filename().string();

    // 上传文件参数
    std::string upload_mow_record_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_mow_record_req; // 上传文件请求
        upload_mow_record_req.category = "record";
        upload_mow_record_req.sub_category = "record";
        upload_mow_record_req.file_name = "record/" + file_name;
        upload_mow_record_req.file_type = S3_FILE_TYPE_RECORD;
        upload_mow_record_req.auth_mode = S3Protocol::AUTH_MODE_STS;
        upload_mow_record_param = nlohmann::json(upload_mow_record_req).dump();
    }

    while (!stop_thread_) {
        LOGD("upload mow_record is start");
        // 上传report数据
        while (!stop_thread_) {
            if (!fs::exists(file_path)) {
                LOGW("upload mow_record is fail, file:[%s] not exists", file_path.c_str());
                break;
            }
            if (!upload_inf_ptr_->StartUpload(upload_mow_record_param, file_path)) {
                LOGE("upload mow_record is fail, file:[%s]  param:[%s]", file_path.c_str(), upload_mow_record_param.c_str());
                if (stop_thread_) {
                    LOGE("upload mow_record is fail, by other stop thread");
                    return -1;
                }
            } else {
                LOGD("upload mow_record is success, file:[%s] param:[%s]", file_path.c_str(), upload_mow_record_param.c_str());
                if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
                    ModelCloudStorage *rawPtr = upload_obj_.get();
                    AwsS3::AwsS3Platform *derivedPtr = dynamic_cast<AwsS3::AwsS3Platform *>(rawPtr);
                    if (derivedPtr) {
                        if (derivedPtr->SendMowRecordData(file_name)) {
                            LOGD("send mow_record is success, file:[%s]", file_name.c_str());
                            FileUtils::RemoveFile(file_path);
                        } else {
                            LOGE("send mow_record is fail, file:[%s]", file_name.c_str());
                        }
                    }
                }
                break;
            }
            SleepMs(100);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5000));
        return 0;
    }

    return 0;
}

bool RecordCloudHandle::IsOutTime(std::string time_str) {
    try {
        struct tm tmTime;
        tmTime.tm_year = std::stoi(time_str.substr(0, 4)) - 1900;
        tmTime.tm_mon = std::stoi(time_str.substr(4, 2)) - 1;
        tmTime.tm_mday = std::stoi(time_str.substr(6, 2));
        tmTime.tm_hour = std::stoi(time_str.substr(9, 2));
        tmTime.tm_min = std::stoi(time_str.substr(11, 2));
        tmTime.tm_sec = std::stoi(time_str.substr(13, 2));

        time_t file_time = mktime(&tmTime);

        if (file_time == -1) {
            return false;
        }
        time_t currentTime = time(NULL);

        if (currentTime - file_time < 0) {
            return true;
        }
        if (currentTime - file_time > (60 * 60 * 48)) {
            return true;
        }
    } catch (...) {
        LOGE("time_str is error");
        return true;
    }

    return false;
}
