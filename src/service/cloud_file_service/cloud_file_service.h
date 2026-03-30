#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <nlohmann/json.hpp>

#include "log_cloud_handle.h"
#include "map_cloud_handle.h"
#include "record_cloud_handle.h"
#include "data_point_cloud_handle.h"
#include "rtk_cloud_handle.h"

class CloudFileService
{
private:
    CloudFileService();
public:
    ~CloudFileService() {}

    static CloudFileService* Instance()
    {
        static CloudFileService instance;
        return &instance;
    }

    void OnInit();

    std::shared_ptr<LogCloudHandle> GetLogCloudHandle();

    std::shared_ptr<MapCloudHandle> GetMapCloudHandle();

    std::shared_ptr<RecordCloudHandle> GetRecordCloudHandle();

    std::shared_ptr<DataPointCloudHandle> GetDataPointCloudHandle();

    std::shared_ptr<RtkCloudHandle> GetRtkCloudHandle();
private:
    std::shared_ptr<LogCloudHandle> log_cloud_handle_ptr_   {nullptr};
    std::shared_ptr<MapCloudHandle> map_cloud_handle_ptr_    {nullptr};
    std::shared_ptr<RecordCloudHandle> record_cloud_handle_ptr_    {nullptr};
    std::shared_ptr<DataPointCloudHandle> data_point_cloud_handle_ptr_    {nullptr};
    std::shared_ptr<RtkCloudHandle> rtk_cloud_handle_ptr_    {nullptr};
};