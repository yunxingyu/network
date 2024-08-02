
#pragma once

#include <memory>

class IotEnvironment;

class ServiceManager
{

public:
    ServiceManager(IotEnvironment* iot_env) : iot_env_ptr_(iot_env) {}
    ~ServiceManager(){}

    void OnInit();
    
private:
    IotEnvironment* iot_env_ptr_;
};
