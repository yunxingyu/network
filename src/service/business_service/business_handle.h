#pragma once

/**
 * 设备IOT服务处理接口
 */
#include "protocol_define.h"

namespace BusinessHandle
{

int exec_handle(Protocol::VolumeConfig data);
    
int exec_handle(Protocol::DistributionNet data);

int exec_handle(Protocol::MowConfig data);

int exec_handle(Protocol::RainConfig data);

int exec_handle(Protocol::AntiLossSwitch data);

int exec_handle(Protocol::LogSwitch data);

int exec_handle(Protocol::IndoorSwitch data);

int exec_handle(Protocol::VoiceSet data);


int exec_handle(Protocol::MowTaskGlobalStart data);

int exec_handle(Protocol::MowTaskAreaStart data);

int exec_handle(Protocol::MowTaskPause data);

int exec_handle(Protocol::MowTaskContinue data);

int exec_handle(Protocol::MowRegular data);

int exec_handle(Protocol::MowPoint data);

int exec_handle(Protocol::ReqAllPath data);

int exec_handle(Protocol::ChargeStart data);

int exec_handle(Protocol::ChargePause data);

int exec_handle(Protocol::ChargeContinue data);


int exec_handle(Protocol::MappingStart data);

int exec_handle(Protocol::MappingSwitchModel data);

int exec_handle(Protocol::MappingStop data);

int exec_handle(Protocol::GetAllMappingPath data);

int exec_handle(Protocol::AreaSet data);

int exec_handle(Protocol::DeleteMap data);



int exec_handle(Protocol::OtaStart data);

int exec_handle(Protocol::PinInput data);

int exec_handle(Protocol::PinCodeReset data);

int exec_handle(Protocol::LocalTime data);

int exec_handle(Protocol::FactoryReset data);

int exec_handle(Protocol::FindDev data);

int exec_handle(Protocol::RemoteControl data);

}