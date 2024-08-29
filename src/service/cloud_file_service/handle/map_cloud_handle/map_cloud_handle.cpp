#include "map_cloud_handle.h"

MapCloudHandle::MapCloudHandle()
{
    
}

void MapCloudHandle::OnInit()
{

}

void MapCloudHandle::StartUploadMapThread(uint64_t map_time,uint64_t his_path_time)
{
    std::lock_guard<std::mutex> lock(map_data_upload_mutex_);
    if(map_time == cur_map_time_ && his_path_time == cur_his_path_time_){
        return;
    }
     for(auto itor : map_data_upload_threads_){
        itor.second->StopUploadThread();
    }
    map_data_upload_threads_.clear();

    cur_map_time_ = map_time;
    cur_his_path_time_ = his_path_time;
    auto map_obj = std::make_shared<MapDataUploadThread>(map_time, his_path_time);
    std::tuple<uint64_t, uint64_t> key{map_time, his_path_time};
    map_data_upload_threads_.emplace(key, map_obj);
    map_obj->StartUploadThread();
}

void MapCloudHandle::StartUploadForbidThread(uint64_t forbid_time)
{
    std::lock_guard<std::mutex> lock(map_data_upload_mutex_);
    if(forbid_time == cur_forbid_time_){
        return;
    }
    for(auto itor : map_forbid_upload_threads_){
        itor.second->StopUploadThread();
    }
    map_forbid_upload_threads_.clear();

    cur_forbid_time_ = forbid_time;
    auto forbid_obj = std::make_shared<MapForbidUploadThread>(forbid_time);
    map_forbid_upload_threads_.emplace(forbid_time, forbid_obj);
    forbid_obj->StartUploadThread();
}

void MapCloudHandle::StopUploadMapThread()
{
    std::lock_guard<std::mutex> lock(map_data_upload_mutex_);
    cur_map_time_ = 0;
    cur_his_path_time_ = 0;

    for(auto itor : map_data_upload_threads_){
        itor.second->StopUploadThread();
    }
    map_data_upload_threads_.clear();
}

void MapCloudHandle::StopUploadForbidThread()
{
    std::lock_guard<std::mutex> lock(map_forbid_upload_mutex_);
    cur_forbid_time_ = 0;
    for(auto itor : map_forbid_upload_threads_){
        itor.second->StopUploadThread();
    }
    map_forbid_upload_threads_.clear();
}
