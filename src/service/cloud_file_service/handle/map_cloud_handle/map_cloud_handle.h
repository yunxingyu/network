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