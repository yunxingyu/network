#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>

#include "map_data_upload_thread.h"
#include "map_forbid_upload_thread.h"
#include <tuple>

class MapCloudHandle
{
public:
    MapCloudHandle();
    ~MapCloudHandle(){
    }

    void OnInit();

    /**
     * @brief 开始上传地图等数据，先stop再start
     * @param map_time ==0 无需上传地图数据
     * @param his_path_time  ==0 无需上传地图数据
     * @param forbid_time   ==0 无需上传地图数据
     */
    void StartUploadMapThread(uint64_t map_time,uint64_t his_path_time);

    void StartUploadForbidThread(uint64_t forbid_time);

    void StopUploadMapThread();

    void StopUploadForbidThread();

private:
    std::atomic<uint64_t> cur_map_time_;
    std::atomic<uint64_t> cur_his_path_time_;
    std::atomic<uint64_t> cur_forbid_time_;

    std::mutex map_data_upload_mutex_;
    std::mutex map_forbid_upload_mutex_;

    std::map<std::tuple<uint64_t, uint64_t>, std::shared_ptr<MapDataUploadThread>> map_data_upload_threads_;
    std::map<uint64_t, std::shared_ptr<MapForbidUploadThread>> map_forbid_upload_threads_;
};