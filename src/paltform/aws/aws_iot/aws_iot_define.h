
#pragma once

#include "platform_param.h"
#include "protocol_covert.h"
#include <map> 

#define PLATFORM_PARAM PlatFormParam::GetInstance()

namespace Aws{
namespace Iot{

const std::map<std::string, Protocol::EU_IotCmd> protocol_map = {
    {"volume_ctl", Protocol::EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET}
};

}
}
