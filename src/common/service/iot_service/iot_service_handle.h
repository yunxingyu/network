#pragma once

/**
 * 设备IOT服务处理接口
 */
#include "service_protocol.h"
#include "service_base.h"

namespace IotServiceHandle
{

int exec_handle(void *obj, ServiceProtocol::VolumeConfig data);
    
int exec_handle(void *obj, ServiceProtocol::DistributionNet data);

}