
#pragma once

#include <memory>
#include <map>
#include <string>
#include <type_traits>
#include <nlohmann/json.hpp>

#include "service_base.h"
#include "iot_service.h"
#include "status_manager.h"
#include "file_manager.h"

class IotEnvironment;

class ServiceManager
{

public:
    ServiceManager(IotEnvironment* iot_env) : iot_env_ptr_(iot_env) {}
    ~ServiceManager(){}

    void OnInit();
    
    std::shared_ptr<ServiceBase> GetService(EU_ServiceType service_type);

    IotEnvironment* getIotEnv() { return iot_env_ptr_; }

    /**
     * @brief 对外接口，执行服务
     * @param data 
     * @return int 
     */
    template<typename T>
    int exec_service(T data)
    {
        int ret = 0;

        auto iot_obj = GetService(EU_ServiceType::IOT_SERVICE);
        if(iot_obj)
            ret = static_cast<IotService*>(iot_obj.get())->exec_handle(data);
        return ret;
    }

    /**
     * @brief 注册参数更改回调（IOT）
     * @param callback 
     */
    void RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback);

private:
    std::map<EU_ServiceType, std::shared_ptr<ServiceBase>> service_map_;
    IotEnvironment* iot_env_ptr_;
};
