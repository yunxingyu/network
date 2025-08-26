#pragma once

#include <memory>
#include <thread>
#include <atomic>
#include <mutex>

#include "map_data_upload_thread.h"
#include "map_area_upload_thread.h"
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
     * @param map_tar_time =="" 无需上传地图数据
     * @param his_path_time  =="" 无需上传地图数据
     * @param area_time   =="" 无需上传地图数据
     */
    void StartUploadMapThread();

    void StartUploadMapAreaThread();

    void StartUploadMapRidAreaThread();

    void StopUploadMapThread();

    void StopUploadMapAreaThread();

    void StopUploadMapRidAreaThread();

private:
    std::shared_ptr<MapDataUploadThread> map_data_upload_ptr_   {nullptr};
    std::shared_ptr<MapAreaUploadThread> map_forbid_upload_ptr_ {nullptr};
};