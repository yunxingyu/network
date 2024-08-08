#include "iot_service_handle.h"
#include "service_manager.h"

#include "distribute_net.h"

namespace IotServiceHandle
{

int exec_handle(void *obj, ServiceProtocol::VolumeConfig data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, ServiceProtocol::DistributionNet data)
{
    ServiceManager *service_obj = static_cast<ServiceManager*>(obj);
    DistributeNet::exec_handle(service_obj, data);

    
    return 0;
}

}