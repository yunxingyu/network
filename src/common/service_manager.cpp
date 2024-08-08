#include "service_manager.h"
#include "service_global_defined.h"

void ServiceManager::OnInit()
{
    // 注册IOT服务
    std::shared_ptr<ServiceBase> iot_service = std::make_shared<IotService>(IOT_SERVICE_OBJ, this);
    iot_service->OnInit();

    service_map_[IOT_SERVICE_OBJ] = iot_service;

    //注册参数管理服务
    std::shared_ptr<ServiceBase> param_service = std::make_shared<ParamManager>(PARAM_MANAGER_OBJ, this);
    param_service->OnInit();

    service_map_[PARAM_MANAGER_OBJ] = param_service;
}

std::shared_ptr<ServiceBase> ServiceManager::GetService(const std::string& name)
{
    auto itor = service_map_.find(name);
    if(itor != service_map_.end()){
        return itor->second;
    }

    return nullptr;
}