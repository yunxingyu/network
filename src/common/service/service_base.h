#pragma once

#include <iostream>
#include <string>

class ServiceManager;

enum class EU_ServiceType : std::uint8_t{
    IOT_SERVICE,
    STATUS_MANAGER,
    FILE_MANAGER,
    UNKNOWN
};

class ServiceBase {

public:
    ServiceBase(EU_ServiceType service_type, ServiceManager *service_manager_ptr) : service_type_(service_type), service_manager_ptr_(service_manager_ptr) {}

    virtual ~ServiceBase() {}

    virtual void OnInit() = 0;

protected:
    EU_ServiceType service_type_;
    ServiceManager *service_manager_ptr_    {nullptr};
};