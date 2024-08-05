#pragma once

#include <iostream>
#include <string>

class ServiceManager;

class ServiceBase {

public:
    ServiceBase(std::string name, ServiceManager *service_manager_ptr) : service_name_(name), service_manager_ptr_(service_manager_ptr) {}

    virtual ~ServiceBase() {}

    virtual void OnInit() = 0;

protected:
    std::string service_name_;
    ServiceManager *service_manager_ptr_    {nullptr};
};