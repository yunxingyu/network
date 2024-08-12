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

int exec_handle(void *obj, Protocol::MowConfig data);

int exec_handle(void *obj, Protocol::RainConfig data);

int exec_handle(void *obj, Protocol::AntiLossSwitch data);

int exec_handle(void *obj, Protocol::LogSwitch data);

int exec_handle(void *obj, Protocol::IndoorSwitch data);

int exec_handle(void *obj, Protocol::VoiceSet data);


int exec_handle(void *obj, Protocol::MowTaskGlobalStart data);

int exec_handle(void *obj, Protocol::MowTaskAreaStart data);

int exec_handle(void *obj, Protocol::MowTaskPause data);

int exec_handle(void *obj, Protocol::MowTaskContinue data);

int exec_handle(void *obj, Protocol::MowRegular data);

int exec_handle(void *obj, Protocol::MowPoint data);

int exec_handle(void *obj, Protocol::ReqAllPath data);

int exec_handle(void *obj, Protocol::ChargeStart data);

int exec_handle(void *obj, Protocol::ChargePause data);

int exec_handle(void *obj, Protocol::ChargeContinue data);


int exec_handle(void *obj, Protocol::MappingStart data);

int exec_handle(void *obj, Protocol::MappingSwitchModel data);

int exec_handle(void *obj, Protocol::MappingStop data);

int exec_handle(void *obj, Protocol::GetAllMappingPath data);

int exec_handle(void *obj, Protocol::AreaSet data);

int exec_handle(void *obj, Protocol::DeleteMap data);



int exec_handle(void *obj, Protocol::OtaStart data);

int exec_handle(void *obj, Protocol::PinInput data);

int exec_handle(void *obj, Protocol::PinCodeReset data);

int exec_handle(void *obj, Protocol::LocalTime data);

int exec_handle(void *obj, Protocol::FactoryReset data);

int exec_handle(void *obj, Protocol::FindDev data);

int exec_handle(void *obj, Protocol::RemoteControl data);

}