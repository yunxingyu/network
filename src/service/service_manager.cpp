#include "service_manager.h"

#include "business_service.h"
#include "cloud_file_service.h"
#include "event_service.h"
#include "status_manager_service.h"

void ServiceManager::OnInit()
{
    EventBusService::Instance()->OnInit();
    StatusManagerService::Instance()->OnInit();
    BusinessService::Instance()->OnInit();
    CloudFileService::Instance()->OnInit();
}

void ServiceManager::Start()
{
    StatusManagerService::Instance()->StartMonitor();
    EventBusService::Instance()->StartMonitor();
}