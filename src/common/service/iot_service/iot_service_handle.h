#pragma once

/**
 * 设备IOT服务处理接口
 */
#include "protocol_define.h"
#include "service_base.h"

namespace IotServiceHandle
{

int exec_handle(void *obj, Protocol::VolumeConfig data);
    
int exec_handle(void *obj, Protocol::DistributionNet data);

}