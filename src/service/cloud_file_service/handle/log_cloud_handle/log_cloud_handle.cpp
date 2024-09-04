#include "log_cloud_handle.h"
#include <future>
#include <nlohmann/json.hpp>
#include "ld_log.h"
#include "date_time.h"
#include "file_utils.h"
#include "log_data_defined.h"
#include "dev_param_info.h"
#include <filesystem>

namespace fs = std::filesystem;

LogCloudHandle::LogCloudHandle()
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
    log_writer_ptr_ = std::make_shared<LogWriter>();
    closed_data_writer_ptr_ = std::make_shared<ClosedDataWriter>();

    // upload_inf_ptr_->RegisterUploadProgressCallback([](int progress){
    //     LOGE("upload progress callback %d", progress);
    // });
}

void LogCloudHandle::OnInit()
{
    log_writer_ptr_->OnInit();
    closed_data_writer_ptr_->OnInit();

    std::thread(&LogCloudHandle::WriteThread, this).detach();

    // StartUploadThread();
}

void LogCloudHandle::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(log_mutex_);
    if (is_thread_finish_)
    {
        LOGD("start LogUploadThread------------------------");
        stop_thread_ = false;
        is_thread_finish_ = false;
        std::thread(&LogCloudHandle::UploadThread, this).detach();
    }
}

void LogCloudHandle::StopUploadThread()
{
    LOGD("stop LogUploadThread------------------------");
    std::lock_guard<std::mutex> lock(log_mutex_);
    if (!stop_thread_)
    {
        stop_thread_ = true;
    }
}

void LogCloudHandle::UploadThread()
{
    LOGE("start LogUploadThread------------------------");
    std::string log_root_dir = DEVICE_TEXT_LOG_FILE_PATH;
    std::string closed_data_root_dir = CLOSED_LOOP_FILE_DIR;
    std::string drc_root_dir = DRC_FILE_DIR;

    while (!stop_thread_)
    {
        if(upload_inf_ptr_ == nullptr){
            is_thread_finish_ = true;
            return;
        }
        
        SendAllFile(0, log_root_dir);
        if(stop_thread_){
            is_thread_finish_ = true;
            break;
        }

        SendAllFile(1, closed_data_root_dir);
        if(stop_thread_){
            is_thread_finish_ = true;
            break;
        }

        if(DevParamInfo::drc_switch() == 1){
            SendOneFile(drc_root_dir);
            if(stop_thread_){
                is_thread_finish_ = true;
                break;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    is_thread_finish_ = true;

    LOGD("LogUploadThread finish------------------------");
}

void LogCloudHandle::WriteThread()
{
    LOGE("start LogWriteThread------------------------");
    int32_t last_write_log_file_time = GetCurrentTickMs();
    int32_t last_write_closed_loop_data_time = GetCurrentTickMs();
    while(!stop_write_thread_)
    {
         if (GetCurrentTickMs() - last_write_log_file_time > 1000) {
            log_writer_ptr_->WriteLogData();
            last_write_log_file_time = GetCurrentTickMs();
        }

        if (GetCurrentTickMs() - last_write_closed_loop_data_time > 1000) {
            closed_data_writer_ptr_->WriteClosedData();
            last_write_closed_loop_data_time = GetCurrentTickMs();
        }
        // 写日志
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

void LogCloudHandle::SendAllFile(int file_type, const std::string& root_dir)
{
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(root_dir, file);
    int lennn = file.size();
    for( int i = 0; i < lennn; i++){
       LOGE("LogCloudHandle::SendAllFile file name: %s", file.at(i).c_str());
    }

    int index = 0;
    bool bFirst = true;
    int cnt = file.size();
    std::string err_msg;
    std::string upload_file_path;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
#endif

    while (!stop_thread_)
    {
        if(bFirst){
            upload_file_path = root_dir + "/" + file.at(index);
            if(!GetUploadLogInfo(file_type, root_dir, file.at(index), upload_req, err_msg)){
                LOGE("upload log file %s error: %s", file.at(index).c_str(), err_msg.c_str());
                index++;
                if(index == cnt){
                    break;
                }
                continue;
            }else{
                bFirst = false;
            }
        }
        else{
            bool upload_result = false; // 上传结果
            if(upload_inf_ptr_->IsUploadFinished(upload_result)){
                std::string str_result  = upload_result ? "true" : "false";

                if(upload_result){
                    FileUtils::RemoveFile(upload_file_path);
                    LOGD("upload log file %s success", upload_req.file_name.c_str());
                }else{
                    LOGD("upload log file %s fail", upload_req.file_name.c_str());
                }

                if(index == cnt){
                    break;
                }

                upload_file_path = root_dir + "/" + file.at(index);
                if(!GetUploadLogInfo(file_type, root_dir, file.at(index), upload_req, err_msg)){
                    LOGE("upload log file %s error: %s", file.at(index).c_str(), err_msg.c_str());
                    index++;
                    if(index == cnt){
                        break;
                    }
                    continue;
                }
            }else{
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                continue;
            }
        }

        std::string upload_param = nlohmann::json(upload_req).dump();
        upload_inf_ptr_->StartUpload(upload_param, upload_file_path);

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
    }
}

void LogCloudHandle::SendOneFile(const std::string& root_dir)
{
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(root_dir, file);

    int cnt = file.size();
    std::string err_msg;
    std::string upload_file_path;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_req; // 上传文件请求
#endif

    if(cnt >= 2){
        // 获取可用文件
        for(int index = 0; index < cnt; index++){

            upload_file_path = root_dir + "/" + file.at(index);
            if(!GetUploadLogInfo(2, root_dir, file.at(index), upload_req, err_msg)){
                LOGE("upload log file %s error: %s", file.at(index).c_str(), err_msg.c_str());
                index++;
                if(index == cnt){
                    break;
                }
                continue;
            }
        }

        std::string upload_param = nlohmann::json(upload_req).dump();
        upload_inf_ptr_->StartUpload(upload_param, upload_file_path);

        bool upload_result = false; // 上传结果
        while (!stop_thread_)
        {
            if(upload_inf_ptr_->IsUploadFinished(upload_result)){
                std::string str_result  = upload_result ? "true" : "false";
                LOGI("upload log file %s result: %s", upload_req.file_name.c_str(), str_result.c_str());

                if(upload_result){
                    FileUtils::RemoveFile(upload_file_path);
                    LOGD("upload log file %s success", upload_req.file_name.c_str());
                }else{
                    LOGD("upload log file %s fail", upload_req.file_name.c_str());
                }
                break;
            }

            if(stop_thread_){
                upload_inf_ptr_->StopUpload();
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }else{
        LOGE("drc file count is %d", cnt);
    }
}

bool LogCloudHandle::GetUploadLogInfo(int file_type, const std::string& root_dir, const std::string& filename, S3Protocol::UploadFileRequest& upload_request, std::string& err_msg)
{
    std::string file_path = root_dir + "/" + filename;
    fs::path path(file_path);
    if(!fs::exists(file_path) || !fs::is_regular_file(file_path)){
        err_msg = "file not exist or not a regular file";
        return false;
    }

    std::string file_extension = path.extension().string();
    if(file_extension != ".zip"){
        err_msg = "file is not a zip file";
        return false;
    }

    char name_[256] = {0};
    uint64_t now = GetSystemTick();
    struct tm *t = GetSystemLocalTime(now);
    std::string system_version = DevParamInfo::fw_version.system_version;
    // 日志文件
    if(file_type == 0){
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/txt_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
    }
    else if(file_type == 1){
        // 图片文件
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "picture";
    }else if(file_type == 2){
        //drc文件
        snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/drc_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
        upload_request.sub_category = "device";
    }
    snprintf(name_, sizeof(name_), "%s/%02d%02d%02d/txt_log/%s", system_version.c_str(), t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, filename.c_str());
            
    upload_request.category = "log";
    upload_request.file_name = name_;

    return true;
}