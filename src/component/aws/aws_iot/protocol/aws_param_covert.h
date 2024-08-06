#pragma once

/**
 * @file param_covert.h
 * @author {zhangshuaifeng} (zhangshuaifeng@ldrobot.com)
 * @brief 参数转换
 * @version 0.1
 * @date 2024-08-06
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */

#include "service_protocol.h"
#include <nlohmann/json.hpp>

namespace Aws
{

namespace Iot
{

namespace ParamCovert
{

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

nlohmann::json to_json(ParamProtocol::ParamVolume& param)
{
    return nlohmann::json{
        {"volume", param.data},
    };
}

nlohmann::json to_json(ParamProtocol::ParamMusicPackage& param)
{
    return nlohmann::json{
        {"music_package", param.data},
    };
}

nlohmann::json to_json(ParamProtocol::ParamLogSwitch& param)
{
    return nlohmann::json{
        {"log_switch", param.data},
    };
}

nlohmann::json to_json(ParamProtocol::ParamInDoorSwitch& param)
{
    return nlohmann::json{
        {"indoor_switch", param.data},
    };
}

nlohmann::json to_json(ParamProtocol::ParamAntiLossSwitch& param)
{
    return nlohmann::json{
        {"anti_loss_switch", param.data},
    };
}

nlohmann::json to_json(ParamProtocol::ParamRainConfig& param)
{
    return nlohmann::json{
        {"rain_switch", param.data.rain_switch},
        {"rain_continue_time", param.data.rain_continue_time},
    };
}

nlohmann::json to_json(ParamProtocol::ParamMowConfig& param)
{
    return nlohmann::json{
        {"mow_count", param.data.mow_count},
        {"mow_mode", param.data.mow_mode},
        {"cutter_height", param.data.cutter_height},
    };
}

nlohmann::json to_json(ParamProtocol::ParamFwConfig& param)
{
    return nlohmann::json{
        {"fw_version", {
            {"system_version", param.data.system_version},
            {"main_board", param.data.main_board},
            {"exten_board", param.data.exten_board},
            {"rtk_base", param.data.rtk_base},
        }},
    };
}

}
} // namespace Iot
} // namespace Aws
