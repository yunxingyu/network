#pragma once

#include "service_protocol.h"
#include "service_base.h"

namespace IotServiceHandle
{

int exec_handle(void *obj, ServiceProtocol::VolumeConfig volume_config);
    
}