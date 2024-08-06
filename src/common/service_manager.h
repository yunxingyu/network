
#pragma once

#include <memory>
#include <map>
#include <string>
#include <type_traits>

#include "service_base.h"
#include "service_global_defined.h"
#include "iot_service.h"
#include "param_manager.h"

#if IOT_PLATFORM == AWS_IOT
#include "distribution_network.h"
#endif

class IotEnvironment;

class ServiceManager
{

public:
    ServiceManager(IotEnvironment* iot_env) : iot_env_ptr_(iot_env) {}
    ~ServiceManager(){}

    void OnInit();
    
    std::shared_ptr<ServiceBase> GetService(const std::string& name);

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
    #if IOT_PLATFORM == AWS_IOT
        // 配网
        if constexpr(std::is_same_v<T, ServiceProtocol::DistributionNet>){
            auto dist_obj = GetService(DISTRIBUTION_NETWORK_OBJ);
            if(dist_obj)
                ret = static_cast<DistributionNetwork*>(dist_obj.get())->exec_handle(data);
            return ret;
        }
    #endif

        auto iot_obj = GetService(IOT_SERVICE_OBJ);
        if(iot_obj)
            ret = static_cast<IotService*>(iot_obj.get())->exec_handle(data);
        return ret;
    }

    /**
     * @brief 注册参数更改回调（IOT）
     * @param callback 
     */
    void RegisterParamChangedCallback(std::function<void(std::list<ParamProtocol::ParamAnyType>&)> callback)
    {
        auto param_obj = GetService(PARAM_MANAGER_OBJ);
        if(param_obj)
            static_cast<ParamManager*>(param_obj.get())->RegisterParamChangedCallback(callback);
    }

private:
    std::map<std::string, std::shared_ptr<ServiceBase>> service_map_;
    IotEnvironment* iot_env_ptr_;
};
