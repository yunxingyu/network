#include "service_manager.h"

#include "business_service.h"
#include "cloud_file_service.h"
#include "event_service.h"
#include "status_manager_service.h"

#include <iostream>

void ServiceManager::OnInit()
{
    std::cout << "=======ServiceManager::OnInit()" << std::endl;
    EventBusService::Instance()->OnInit();
    std::cout << "=======StatusManagerService::OnInit()" << std::endl;
    StatusManagerService::Instance()->OnInit();
    std::cout << "=======BusinessService::OnInit()" << std::endl;
    BusinessService::Instance()->OnInit();
    CloudFileService::Instance()->OnInit();
}

void ServiceManager::Start()
{
    StatusManagerService::Instance()->StartMonitor();
    EventBusService::Instance()->StartMonitor();
}