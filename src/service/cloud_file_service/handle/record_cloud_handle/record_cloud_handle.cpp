#include "record_cloud_handle.h"
#include "ld_log.h"
#include "path_util.h"
#include "dev_data_status.h"
#include "file_utils.h"
#include "file_param_info.h"
#include <ctime>
#include <filesystem>
#include "platform_type.h"

#define  MOW_RECORD_PATH_DIR "/mnt/UDISK/mow_record"  //割草记录文件存储位置

namespace fs = std::filesystem;

RecordCloudHandle::RecordCloudHandle()
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();

    record_file_manager_ptr_ = std::make_shared<RecordFileManager>();
    record_file_manager_ptr_->OnInit();
}

void RecordCloudHandle::OnInit()
{

}

bool RecordCloudHandle::IsNeedUpload()
{
    std::set<std::string> file_time_set;
    record_file_manager_ptr_->EntryRecordFile(file_time_set);

    if(file_time_set.size() > 0){
        return true;
    }

    return false;
}

void RecordCloudHandle::StartUploadThread()
{
    LOGD("RecordCloudHandle::StartUploadThread +++++ ");
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (is_thread_finish_)
    {
        stop_thread_ = false;
        is_thread_finish_ = false;
        std::thread(&RecordCloudHandle::UploadThread, this).detach();
    }
}

void RecordCloudHandle::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    if (!stop_thread_)
    {
        stop_thread_ = true;
        LOGD("RecordCloudHandle::StopUploadThread +++++ ");
    }
}


void RecordCloudHandle::SaveMowRecord(int mode)
{
    LOGD("RecordCloudHandle::SaveMowRecord +++++ mode:%d", mode);
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    char mow_report_time[128] = {0};
    snprintf(mow_report_time, sizeof(mow_report_time), "%02d%02d%02d_%02d%02d%02d",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    
    record_file_manager_ptr_->SaveRecordFile(mow_report_time, mode);
    LOGD("RecordCloudHandle::SaveMowRecord ----- mow_report_time:[%s]", mow_report_time);
}

void RecordCloudHandle::DeleteMowRecord()
{
    record_file_manager_ptr_->DeleteAllRecordFile();
}

void RecordCloudHandle::UploadThread()
{
    LOGD("RecordCloudHandle::UploadThread Start===========");

    // 上传文件
    while (!stop_thread_)
    {
        std::set<std::string> file_time_set;
        record_file_manager_ptr_->EntryRecordFile(file_time_set);

        for (auto it = file_time_set.rbegin(); it != file_time_set.rend(); ++it) {
            UploadRecord(*it);
        }
    }

    is_thread_finish_ = true;
    LOGD("RecordCloudHandle::UploadThread End===========");
}

int RecordCloudHandle::UploadRecord(std::string file_path)
{
    std::string file_name = fs::path(file_path).filename().string();

    // 上传文件参数
    std::string upload_mow_record_param;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::UploadFileRequest upload_mow_record_req; // 上传文件请求
        upload_mow_record_req.category = "record";
        upload_mow_record_req.sub_category = "record";
        upload_mow_record_req.file_name = file_name;
        upload_mow_record_req.file_type = S3_FILE_TYPE_RECORD;
        upload_mow_record_param = nlohmann::json(upload_mow_record_req).dump();
    }

    while(!stop_thread_)
    {
        LOGE("upload mow_record is start");
        // 上传report数据
        while(!stop_thread_){
            if(!fs::exists(file_path)){
                break;
            }
            if(UploadDataToCloud(upload_mow_record_param, file_path) != 0){
                LOGE("upload mow_record is fail, file:[%s]  param:[%s]", file_path.c_str(), upload_mow_record_param.c_str());
                if(stop_thread_){
                    LOGE("upload mow_record is fail, by other stop thread");
                    return -1;
                }
            }else{
                LOGD("upload mow_record is success, file:[%s] param:[%s]", file_path.c_str(), upload_mow_record_param.c_str());
                FileUtils::RemoveFile(file_path);
                break;
            }
        }  

        uint64_t now = GetSystemTick();
        tm *t = GetSystemLocalTime(now);
        char mow_report_time[128] = {0};
        snprintf(mow_report_time, sizeof(mow_report_time), "%02d%02d%02d_%02d%02d%02d",
                    t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);

        // 获取
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        return 0;
    }

    return 0;
}

int RecordCloudHandle::UploadDataToCloud(const std::string& upload_param,  const std::string& file_name)
{
    bool upload_result = false; // 上传结果
    LOGD("RecordCloudHandle::UploadDataToCloud Start %s", upload_param.c_str());

    if(!upload_inf_ptr_->StartUpload(upload_param, file_name)){
        LOGE("RecordCloudHandle::UploadDataToCloud start FAIL");
    }
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                LOGD("RecordCloudHandle::UploadDataToCloud Success");
                return 0;
            }else{
                return -1;
                LOGD("RecordCloudHandle::UploadDataToCloud Success");
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    return -1;
}

bool RecordCloudHandle::IsOutTime(std::string time_str)
{
    try{
        struct tm tmTime;
        tmTime.tm_year = std::stoi(time_str.substr(0, 4)) -1900;
        tmTime.tm_mon = std::stoi(time_str.substr(4, 2)) - 1;
        tmTime.tm_mday = std::stoi(time_str.substr(6, 2));
        tmTime.tm_hour = std::stoi(time_str.substr(9, 2));
        tmTime.tm_min = std::stoi(time_str.substr(11, 2));
        tmTime.tm_sec = std::stoi(time_str.substr(13, 2));
    
        time_t file_time = mktime(&tmTime);

        if(file_time == -1){
            return false;
        }
        time_t currentTime = time(NULL);

        if(currentTime - file_time < 0){
            return true;
        }
        if(currentTime - file_time > (60 * 60 * 48)){
            return true;
        }
    }catch(...)
    {
        LOGE("time_str is error");
        return true;
    }

    return false;
}
