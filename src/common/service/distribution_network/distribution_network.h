#pragma once

#include "service_base.h"
#include "service_protocol.h"

class DistributionNetwork : public ServiceBase
{
private:
    /* data */
public:
    DistributionNetwork(std::string name, ServiceManager *service_manager_ptr) : ServiceBase(name, service_manager_ptr) {}
    ~DistributionNetwork() {}

    virtual void OnInit() override;

    int exec_handle(ServiceProtocol::DistributionNet data);
};
