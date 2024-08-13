#include "iot_service_handle.h"
#include "service_manager.h"

#include "distribute_net.h"

namespace IotServiceHandle
{

int exec_handle(void *obj, Protocol::VolumeConfig data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::DistributionNet data)
{
    ServiceManager *service_obj = static_cast<ServiceManager*>(obj);
    DistributeNet::exec_handle(service_obj, data);
    return 0;
}

int exec_handle(void *obj, Protocol::MowConfig data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::RainConfig data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::AntiLossSwitch data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::LogSwitch data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::IndoorSwitch data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::VoiceSet data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}


int exec_handle(void *obj, Protocol::MowTaskGlobalStart data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::MowTaskAreaStart data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::MowTaskPause data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::MowTaskContinue data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::MowRegular data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::MowPoint data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::ReqAllPath data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::ChargeStart data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);
    return 0;
}

int exec_handle(void *obj, Protocol::ChargePause data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);
    return 0;
}

int exec_handle(void *obj, Protocol::ChargeContinue data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);
    return 0;
}


int exec_handle(void *obj, Protocol::MappingStart data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;   
}

int exec_handle(void *obj, Protocol::MappingSwitchModel data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::MappingStop data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::GetAllMappingPath data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::AreaSet data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::DeleteMap data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}



int exec_handle(void *obj, Protocol::OtaStart data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::PinInput data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);
    
    return 0;
}

int exec_handle(void *obj, Protocol::PinCodeReset data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::LocalTime data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::FactoryReset data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::FindDev data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}

int exec_handle(void *obj, Protocol::RemoteControl data)
{
    // ServiceManager *service_obj = static_cast<ServiceManager*>(obj);

    return 0;
}
}