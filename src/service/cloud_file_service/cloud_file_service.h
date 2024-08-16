#pragma once

#include <memory>
#include <thread>
#include <chrono>
#include <functional>
#include <nlohmann/json.hpp>

#include "log_cloud_handle.h"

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

private:
    std::shared_ptr<LogCloudHandle> log_cloud_handle_ptr_   {nullptr};
};