#include "service_manager.h"

void ServiceManager::OnInit()
{
    // 注册IOT服务
    std::shared_ptr<ServiceBase> iot_service = std::make_shared<IotService>(EU_ServiceType::IOT_SERVICE, this);
    service_map_[EU_ServiceType::IOT_SERVICE] = iot_service;

    //注册参数管理服务
    std::shared_ptr<ServiceBase> status_service = std::make_shared<StatusManager>(EU_ServiceType::STATUS_MANAGER, this);
    service_map_[EU_ServiceType::STATUS_MANAGER] = status_service;

    //注册文件管理服务
    std::shared_ptr<ServiceBase> file_service = std::make_shared<FileManager>(EU_ServiceType::FILE_MANAGER, this);
    service_map_[EU_ServiceType::FILE_MANAGER] = file_service;

    iot_service->OnInit();
    status_service->OnInit();
    file_service->OnInit();
}

std::shared_ptr<ServiceBase> ServiceManager::GetService(EU_ServiceType service_type)
{
    auto itor = service_map_.find(service_type);
    if(itor != service_map_.end()){
        return itor->second;
    }

    return nullptr;
}

void ServiceManager::RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback)
{
    auto iot_obj = GetService(EU_ServiceType::STATUS_MANAGER);
    if(iot_obj)
        static_cast<StatusManager*>(iot_obj.get())->RegisterStatusReportCallback(platform_type, callback);
}