#include "record_cloud_handle.h"
#include "ld_log.h"
#include "path_util.h"
#include "dev_data_status.h"

RecordCloudHandle::RecordCloudHandle()
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
}

void RecordCloudHandle::OnInit()
{

}

void RecordCloudHandle::StartUploadThread()
{
    if (stop_thread_ && is_thread_finish_)
    {
        stop_thread_ = false;
        is_thread_finish_ = false;
        std::thread(&RecordCloudHandle::UploadThread, this).detach();
    }
}

void RecordCloudHandle::StopUploadThread()
{
    if (!stop_thread_)
    {
        stop_thread_ = true;
    }
}

void RecordCloudHandle::UploadThread()
{
    std::string report_time = DevDataStatus::mow_report_time;

    // 上传文件名称
    std::string cur_upload_report_name = "record_data_" + report_time + ".txt";
    std::string cur_upload_map_name = report_time + "_map.txt";;
    std::string cur_upload_path_name = report_time + "_path.txt";;

    std::string str_report_data;
    std::vector<char> map_buffer; 
    uint64_t map_len;
    std::string str_path_data;
    // 获取数据
    if(uploaded_report_name_ != cur_upload_report_name){
        nlohmann::json root_json;
        if(!PathUtil::Instance()->GetMowRecordData(root_json, report_time))
        {
            LOGE("GetMowRecordData failed");
            return;
        }
        if(root_json.is_null() || root_json.empty())
        {
            LOGE("GetMowRecordData is null");
            return;
        }
        str_report_data = root_json.dump();
    }

    // 获取地图
    if(uploaded_map_name_ != cur_upload_map_name){
        if(!PathUtil::Instance()->GetRemoteMapData(map_buffer, map_len))
        {
            LOGE("GetRemoteMapData failed");
        }
    }

    // 获取路径
    if(uploaded_path_name_ != cur_upload_path_name){
        if(!PathUtil::Instance()->GetTaskPathData(0,str_path_data))
        {
            LOGE("GetTaskPathData failed");
        }
    }

    // 上传文件参数
    std::string upload_mow_record_param;
    std::string upload_record_map_param;
    std::string upload_record_path_param;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest upload_mow_record_req; // 上传文件请求
    upload_mow_record_req.category = "record";
    upload_mow_record_req.sub_category = "record";
    upload_mow_record_req.file_name = cur_upload_report_name;

    upload_mow_record_param = nlohmann::json(upload_mow_record_req).dump();

    S3Protocol::UploadFileRequest upload_record_map_req; // 上传文件请求
    upload_record_map_req.category = "device";
    upload_record_map_req.sub_category = "map";
    upload_record_map_req.file_name = cur_upload_map_name;

    upload_record_map_param = nlohmann::json(upload_mow_record_req).dump();

    S3Protocol::UploadFileRequest upload_record_path_req; // 上传文件请求
    upload_record_path_req.category = "device";
    upload_record_path_req.sub_category = "path";
    upload_record_path_req.file_name = cur_upload_path_name;

    upload_record_path_param = nlohmann::json(upload_record_path_req).dump();
#endif


    while(!stop_thread_)
    {
        // 上传report数据
        if(uploaded_report_name_ != cur_upload_report_name && str_report_data.length() != 0){

            while(!stop_thread_){
                if(!UploadDataToCloud(upload_mow_record_param, str_report_data.c_str(), str_report_data.length()) != 0){
                    LOGE("upload mow_record is fail");
                    if(stop_thread_){
                        LOGE("upload mow_record is fail, by other stop thread");
                        return;
                    }
                }else{
                    uploaded_report_name_ = cur_upload_report_name;
                    DevDataStatus::record_file_name = cur_upload_report_name;
                    break;
                }
            }  
        }

        // 上传地图数据
        if(uploaded_map_name_ != cur_upload_map_name && map_buffer.size() != 0){
            while(!stop_thread_){
                if(!UploadDataToCloud(upload_record_map_param, map_buffer.data(), map_buffer.size()) != 0){
                    LOGE("upload record_map is fail");
                    if(stop_thread_){
                        LOGE("upload record_map is fail, by other stop thread");
                        return;
                    }
                }else{
                    uploaded_map_name_ = cur_upload_map_name;
                    DevDataStatus::map_time = GetCurrentTickMs();
                    break;
                }
            }  
        }

        // 上传路径数据
        if(uploaded_path_name_ != cur_upload_path_name && str_path_data.length() != 0){
            while(!stop_thread_){
                if(!UploadDataToCloud(upload_record_path_param, str_path_data.c_str(), str_path_data.length()) != 0){
                    LOGE("upload record_path is fail");
                    if(stop_thread_){
                        LOGE("upload record_path is fail, by other stop thread");
                        return;
                    }
                }else{
                    uploaded_map_name_ = cur_upload_map_name;
                    DevDataStatus::path_time = GetCurrentTickMs();
                    return;
                }
            }  
        }

        finish_report_time_ = report_time; // 上传完成时间

        // 获取
        std::this_thread::sleep_for(std::chrono::seconds(200));
    }

    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
    }
}

int RecordCloudHandle::UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len)
{
    bool upload_result = false; // 上传结果
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                return 0;
            }else{
                return -1;
            }
        }

        upload_inf_ptr_->StartUpload(upload_param, data, len);
        std::this_thread::sleep_for(std::chrono::seconds(200));
    }
    
    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
        return -1;
    }

    return -1;
}
