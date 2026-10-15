#include "service_manager.h"

#include "business_service.h"
#include "cloud_file_service.h"
#include "event_service.h"
#include "status_manager_service.h"
#include "network_config.h"
#include "remote_map_manager.h"
#include "remote_stream_service.h"

#include <iostream>
#include <filesystem>

void ServiceManager::OnInit()
{
    RemoteMapManager::Instance()->OnInit();
    CloudFileService::Instance()->OnInit();
    NetworkConfig::Instance()->OnInit();
    EventBusService::Instance()->OnInit();
    StatusManagerService::Instance()->OnInit();
    BusinessService::Instance()->OnInit();
    RemoteStreamService::Instance()->OnInit();
}

void ServiceManager::Start()
{   
    StatusManagerService::Instance()->StartMonitor();
    NetworkConfig::Instance()->StartMonitor();
    EventBusService::Instance()->StartMonitor();
    RemoteStreamService::Instance()->StartMonitor();
}