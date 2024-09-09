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
    void StartUploadMapThread();

    void StartUploadForbidThread();

    void StopUploadMapThread();

    void StopUploadForbidThread();

    void SaveForbidData();

    void SaveMapData();

    void DeleteMap();//删除地图

private:
    std::shared_ptr<MapDataUploadThread> map_data_upload_ptr_   {nullptr};
    std::shared_ptr<MapForbidUploadThread> map_forbid_upload_ptr_ {nullptr};
};