
#pragma once

#include <memory>
#include <map>
#include <string>
#include <type_traits>
#include <nlohmann/json.hpp>

class ServiceManager
{

public:
    ServiceManager() {}
    ~ServiceManager(){}

    void OnInit();
    
    void Start();

    // /**
    //  * @brief 对外接口，执行服务
    //  * @param data 
    //  * @return int 
    //  */
    // template<typename T>
    // int exec_service(T data)
    // {
    //     int ret = 0;

    //     auto iot_obj = GetService<IotService>();
    //     if(iot_obj)
    //         ret = iot_obj->exec_handle(data);
    //     return ret;
    // }

    // /**
    //  * @brief 注册参数更改回调（IOT）
    //  * @param callback 
    //  */
    // void RegisterStatusReportCallback(EU_PlatformType platform_type, std::function<void(nlohmann::json&)> callback);

private:
    
};
