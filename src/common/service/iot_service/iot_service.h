#pragma once

#include <string>
#include "service_base.h"
#include "iot_service_handle.h"

class IotService : public ServiceBase
{
public:
    IotService(EU_ServiceType service_type, ServiceManager *service_manager_ptr) : ServiceBase(service_type, service_manager_ptr) {}
    ~IotService(){}

    virtual void OnInit() override;

    template<typename T>
    int exec_handle(T data){
        return IotServiceHandle::exec_handle(service_manager_ptr_, data);
    }
private:
    // TODO: implement
};