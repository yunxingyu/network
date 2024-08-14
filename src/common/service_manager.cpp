#include "service_manager.h"

void ServiceManager::OnInit()
{
    // 注册IOT服务
    std::shared_ptr<ServiceBase> iot_service = std::make_shared<IotService>(EU_ServiceType::IOT_SERVICE, this);
    service_map_[EU_ServiceType::IOT_SERVICE] = iot_service;

    // //注册参数管理服务
    std::shared_ptr<ServiceBase> status_service = std::make_shared<StatusManager>(EU_ServiceType::STATUS_MANAGER, this);
    service_map_[EU_ServiceType::STATUS_MANAGER] = status_service;

    //注册文件管理服务
    std::shared_ptr<ServiceBase> file_service = std::make_shared<FileManager>(EU_ServiceType::FILE_MANAGER, this);
    service_map_[EU_ServiceType::FILE_MANAGER] = file_service;

    iot_service->OnInit();
    status_service->OnInit();
    file_service->OnInit();
}

void ServiceManager::Start()
{
    auto status_mgr_obj = GetService<StatusManager>();
    if(status_mgr_obj)
    {
        status_mgr_obj->StartMonitor();
    }
}

void ServiceManager::RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback)
{
    auto status_mgr_obj = GetService<StatusManager>();
    if(status_mgr_obj)
        status_mgr_obj->RegisterStatusReportCallback(platform_type, callback);
}