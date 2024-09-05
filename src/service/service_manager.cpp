#include "service_manager.h"

#include "business_service.h"
#include "cloud_file_service.h"
#include "event_service.h"
#include "status_manager_service.h"
#include "network_config.h"

#include <iostream>
#include <filesystem>

void ServiceManager::OnInit()
{
    std::string mow_record_dir = "/mnt/UDISK/mow_record";
    if(!std::filesystem::exists(mow_record_dir)){
        std::filesystem::create_directory(mow_record_dir);
    }
    
    NetworkConfig::Instance()->OnInit();
    EventBusService::Instance()->OnInit();
    StatusManagerService::Instance()->OnInit();
    BusinessService::Instance()->OnInit();
    CloudFileService::Instance()->OnInit();
}

void ServiceManager::Start()
{   
    StatusManagerService::Instance()->StartMonitor();
    NetworkConfig::Instance()->StartMonitor();
    EventBusService::Instance()->StartMonitor();
}