#include "service_manager.h"
#include "service_global_defined.h"

void ServiceManager::OnInit()
{
    // 注册IOT服务
    std::shared_ptr<ServiceBase> iot_service = std::make_shared<IotService>(EU_ServiceType::IOT_SERVICE, this);
    iot_service->OnInit();

    service_map_[EU_ServiceType::IOT_SERVICE] = iot_service;

    //注册参数管理服务
    std::shared_ptr<ServiceBase> status_service = std::make_shared<StatusManager>(EU_ServiceType::STATUS_MANAGER, this);
    status_service->OnInit();

    service_map_[EU_ServiceType::STATUS_MANAGER] = status_service;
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