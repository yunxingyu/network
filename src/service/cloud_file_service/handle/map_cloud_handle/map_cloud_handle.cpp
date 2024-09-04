#include "map_cloud_handle.h"
#include "dev_param_info.h"
#include "date_time.h"
#include "path_util.h"

MapCloudHandle::MapCloudHandle()
{
    map_data_upload_ptr_ = std::make_shared<MapDataUploadThread>();
    map_forbid_upload_ptr_ = std::make_shared<MapForbidUploadThread>();
}

void MapCloudHandle::OnInit()
{
    map_data_upload_ptr_->OnInit();

    // PathUtil::Instance()->LoadMapEdgePathData();
    // DevParamInfo::MapTimeInfo map_time_info;
    // map_time_info.map_data_time = GetCurrentTickMs();
    // map_time_info.map_edge_path_time = GetCurrentTickMs();
    // DevParamInfo::cur_map_time = map_time_info;

    // LOGD("MapCloudHandle::OnInit, map_time_info.map_data_time:%llu, map_time_info.map_edge_path_time:%llu",map_time_info.map_data_time, map_time_info.map_edge_path_time);

    // PathUtil::Instance()->LoadRemoteForbidData();
    // DevParamInfo::cur_forbidden_time = GetCurrentTickMs();

    // LOGD("MapCloudHandle::OnInit, cur_forbidden_time:%llu",DevParamInfo::cur_forbidden_time());
}

void MapCloudHandle::StartUploadMapThread(uint64_t map_time,uint64_t his_path_time)
{
    std::lock_guard<std::mutex> lock(map_data_upload_mutex_);
    if(map_time == cur_map_time_ && his_path_time == cur_his_path_time_){

        //判断是否当前上传地图线程已结束
        if(map_data_upload_ptr_->IsThreadFinish()){
            if(map_data_upload_ptr_->SetUploadInfo(map_time, his_path_time)){
                map_data_upload_ptr_->StartUploadThread();
            }else{
                LOGD("cur map is not need upload, for has upload, map_time:%llu, his_path_time:%llu",map_time, his_path_time);
            }
        }
        return;
    }else{
        // 关闭正在上传的地图文件
        map_data_upload_ptr_->StopUploadThread();
        cur_map_time_ = map_time;
        cur_his_path_time_ = his_path_time;
    }
}

void MapCloudHandle::StartUploadForbidThread(uint64_t forbid_time)
{
    std::lock_guard<std::mutex> lock(map_forbid_upload_mutex_);
    if(forbid_time == cur_forbid_time_){

        if(map_forbid_upload_ptr_->IsThreadFinish()){
            if(map_forbid_upload_ptr_->SetUploadInfo(forbid_time)){
                map_forbid_upload_ptr_->StartUploadThread();
            }
            else{
                LOGD("cur forbid is not need upload, for has upload, forbid_time:%llu",forbid_time);
            }
        }
        return;
    }else{
        map_forbid_upload_ptr_->StopUploadThread();
        cur_forbid_time_ = forbid_time;
    }
}

void MapCloudHandle::StopUploadMapThread()
{
    std::lock_guard<std::mutex> lock(map_data_upload_mutex_);
    cur_map_time_ = 0;
    cur_his_path_time_ = 0;

    map_data_upload_ptr_->StopUploadThread();
}

void MapCloudHandle::StopUploadForbidThread()
{
    std::lock_guard<std::mutex> lock(map_forbid_upload_mutex_);
    cur_forbid_time_ = 0;

    map_forbid_upload_ptr_->StopUploadThread();
}
