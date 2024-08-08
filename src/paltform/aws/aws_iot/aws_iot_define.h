
#pragma once

#include "platform_param.h"
#include "protocol_covert.h"
#include <map> 

#define PLATFORM_PARAM PlatFormParam::GetInstance()

namespace Aws{
namespace Iot{

const std::map<std::string, Protocol::IotCmd> protocol_map = {
    {"volume_ctl", Protocol::IotCmd::IOT_CMD_VOLUME_SET}
};

}
}
/**
{
    "generation": 2,
    "mow_count": 1,
    "mow_mode": 0,
    "cutter_height": 50,
    "volume": 50,
    "music_package": 1,
    "rain_continue_time": 180,
    "log_switch": 1,
    "indoor_switch": 1,
    "anti_loss_switch": 1,
    "rain_switch": 1,
    "fw_version": {
        "system_version": "0.0.1",
        "main_board": 0,
        "exten_board": 0,
        "rtk_base": 0
    }
}
**/