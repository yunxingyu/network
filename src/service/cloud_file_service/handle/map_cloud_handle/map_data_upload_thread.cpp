#include "map_data_upload_thread.h"
#include "path_util.h"
#include "dev_param_info.h"
#include "dev_data_status.h"
#include "date_time.h"

MapDataUploadThread::MapDataUploadThread() 
{
    upload_inf_ptr_ = std::make_shared<CloudUploadInf>();
}

void MapDataUploadThread::OnInit()
{

}

bool MapDataUploadThread::SetUploadInfo(int map_time, int his_path_time)
{
    // 判断是否需要上传地图数据
    // 已上传的文件名是否也需要上传的相同
    if(DevParamInfo::uploaded_map_time().map_data_time != map_time){
        is_need_upload_map_ = true;
        map_time_ = map_time;
    }

    // 判断是否需要上传地图边界数据
    // 已上传的文件名是否也需要上传的相同
    if(DevParamInfo::uploaded_map_time().map_edge_path_time != his_path_time){
        is_need_upload_his_path_ = true;
        his_path_time_ = his_path_time;
    }

    if(is_need_upload_map_ || is_need_upload_his_path_){
        return true;
    }
    return false;
}

void MapDataUploadThread::StartUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    if(is_thread_finish_){
        is_thread_finish_ = false;
        stop_thread_ = false;
    }
    std::thread(&MapDataUploadThread::UploadThread, this).detach();
}

void MapDataUploadThread::StopUploadThread()
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    stop_thread_ = true;
}

void MapDataUploadThread::UploadThread()
{
    LOGI("MapDataUploadThread::UploadThread Start");
    if(upload_inf_ptr_ == nullptr){
        is_thread_finish_ = true;
        stop_thread_ = true;
        LOGI("MapDataUploadThread::UploadThread End");
        return;
    }

    uint64_t map_data_len = 0;
    std::vector<char> map_data_buffer;
    std::string str_border_data;

    // 获取地图数据
    if(is_need_upload_map_){
        if(!PathUtil::Instance()->GetRemoteMapData(map_data_buffer, map_data_len)){
            LOGE("read map data is fail");
            is_thread_finish_ = true;
            LOGI("MapDataUploadThread::UploadThread End");
            return;
        }

        LOGD("read map data len %llu", map_data_len);
        if(map_data_len == 0){
            LOGE("read map data len is 0");
            is_thread_finish_ = true;
            LOGI("MapDataUploadThread::UploadThread End");
            return;
        }
    }

    // 获取地图边线数据
    if(is_need_upload_his_path_){
        LOGD("read map edge data");
        PathUtil::Instance()->GetMapEdgePathData(str_border_data);
        if(str_border_data.length() == 0){
            LOGE("read map edge data len is 0");
            is_thread_finish_ = true;
        }
    }

    std::string map_data_upload_param;
    std::string map_border_path_upload_param;

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::UploadFileRequest map_data_upload_req; // 上传文件请求
    map_data_upload_req.category = "device";
    map_data_upload_req.sub_category = "map";
    map_data_upload_req.file_name = "map_" + DevParamInfo::dev_sn+".txt";
    map_data_upload_param = nlohmann::json(map_data_upload_req).dump();

    S3Protocol::UploadFileRequest map_border_path_upload_req; // 上传文件请求
    map_border_path_upload_req.category = "device";
    map_border_path_upload_req.sub_category = "path";
    map_border_path_upload_req.file_name = "path_" + DevParamInfo::dev_sn+".txt";
    map_border_path_upload_param = nlohmann::json(map_border_path_upload_req).dump();
#endif

    DevParamInfo::MapTimeInfo map_time_info {0, 0};

    // 上传直到成功，或者被外界中断
    if(is_need_upload_map_){
        while(!stop_thread_){
            // 上传地图数据
            std::string test_data = "12345";

            if(!UploadDataToCloud(map_data_upload_param, map_data_buffer.data(), map_data_len) != 0){
                LOGE("upload map data is fail");
                if(stop_thread_){
                    LOGI("upload map data is fail, by other stop thread");
                    is_thread_finish_ = true;
                    LOGI("MapDataUploadThread::UploadThread End");
                    return;
                    break;;
                }
                continue;
            }else{
                DevDataStatus::map_time = GetCurrentTickMs();
                map_time_info.map_data_time = map_time_;

                break;
            }
        }
    }
    
    if(is_need_upload_his_path_){
        while(!stop_thread_){
            // 上传地图边线数据
            if(!UploadDataToCloud(map_border_path_upload_param, str_border_data.c_str(), str_border_data.length()) != 0){
                LOGE("upload map border path is fail");
                if(stop_thread_){
                    LOGE("upload map border path is fail, by other stop thread");
                    break;
                }else{
                    continue;
                }
            }else{
                DevDataStatus::path_time = GetCurrentTickMs();
                map_time_info.map_edge_path_time = his_path_time_;
                break;
            }
        }
    }

    if(map_time_info.map_data_time != 0){
        DevParamInfo::uploaded_map_time = map_time_info;
    }
    
    is_thread_finish_ = true;
    LOGI("MapDataUploadThread::UploadThread End");
}


int MapDataUploadThread::UploadDataToCloud(const std::string& upload_param, const char* data, uint64_t len)
{
    bool upload_result = false; // 上传结果
    LOGD("MapDataUploadThread::UploadDataToCloud Start %s", upload_param.c_str());
    upload_inf_ptr_->StartUpload(upload_param, data, len);
    while(!stop_thread_)
    {
        if(upload_inf_ptr_->IsUploadFinished(upload_result))
        {
            if(upload_result){
                LOGD("MapDataUploadThread::UploadDataToCloud Success");
                return -1;
            }else{
                LOGE("MapDataUploadThread::UploadDataToCloud Fail");
                return 0;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    if(stop_thread_){
        upload_inf_ptr_->StopUpload();
        return -1;
    }

    return -1;
}