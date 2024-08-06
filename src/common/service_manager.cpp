#include "service_manager.h"
#include "iot_service.h"

#if IOT_PLATFORM == AWS_IOT
#include "distribution_network.h"
#endif

#include "service_global_defined.h"

void ServiceManager::OnInit()
{
    // 注册IOT服务
    std::shared_ptr<ServiceBase> iot_service = std::make_shared<IotService>(IOT_SERVICE_OBJ, this);
    iot_service->OnInit();

    service_map_[IOT_SERVICE_OBJ] = iot_service;

    // 注册蓝牙配网服务
#if IOT_PLATFORM == AWS_IOT
    std::shared_ptr<ServiceBase> distribution_network = std::make_shared<DistributionNetwork>(DISTRIBUTION_NETWORK_OBJ, this);
    distribution_network->OnInit();

    service_map_[DISTRIBUTION_NETWORK_OBJ] = distribution_network;
#endif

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