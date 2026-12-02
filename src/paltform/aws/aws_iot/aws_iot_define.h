/**
 * @file aws_iot_define.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief AWS IoT协议映射定义，将AWS IoT的字符串命令转换为内部协议枚举
 * @note iRobot IoT也使用此映射以保持协议一致性
 * @version 0.2
 * @date 2025-08-12
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */
#pragma once

#include "protocol_covert.h"
#include <map>

using namespace LDCtrlCmd;

namespace Protocol {

    const std::map<std::string, Protocol::EU_IotCmd> protocol_map = {
        {"distribute_net",          Protocol::EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET},
        {"volume_ctl",              Protocol::EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET},
        {"param_set",               Protocol::EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG},
        {"ctl_rainer",              Protocol::EU_IotCmd::IOT_CMD_CONFIG_RAIN_CONFIG},
        {"anti_loss_switch",        Protocol::EU_IotCmd::IOT_CMD_CONFIG_ANTI_LOSS},
        {"log_switch",              Protocol::EU_IotCmd::IOT_CMD_CONFIG_LOG_SWITCH},
        {"indoor_switch",           Protocol::EU_IotCmd::IOT_CMD_CONFIG_INDOOR_SWITCH},
        {"voice_set",               Protocol::EU_IotCmd::IOT_CMD_CONFIG_VOICE_SET},
        {"drc_switch",              Protocol::EU_IotCmd::IOT_CMD_CONFIG_DRC_SWITCH},
        {"get_all_props",           Protocol::EU_IotCmd::IOT_CMD_CONFIG_REQ_ALL},
        {"mow_start",               Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START},
        {"custom_area_mow_start",   Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_AREA_START},
        {"custom_area_mow_stop",    Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_AREA_STOP},
        {"mow_pause",               Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_PAUSE},
        {"mow_continue",            Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_CONTINUE},
        {"mow_stop",                Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_STOP},
        {"mow_regular",             Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_REGULAR},
        {"mow_point",               Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_POINT},
        {"mow_point_stop",          Protocol::EU_IotCmd::IOT_CMD_TASK_STOP_MOW_POINT},
        {"req_all_path",            Protocol::EU_IotCmd::IOT_CMD_TASK_REQ_ALL_PATH},
        {"charge_start",            Protocol::EU_IotCmd::IOT_CMD_TASK_CHARGE_START},
        {"charge_pause",            Protocol::EU_IotCmd::IOT_CMD_TASK_CHARGE_PAUSE},
        {"stop_all_tasks",          Protocol::EU_IotCmd::IOT_CMD_TASK_STOP_ALL_TASKS},
        {"ridable_mow_start",       Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_RID_START},
        {"start_dump",              Protocol::EU_IotCmd::IOT_CMD_TASK_START_DUMP_GRASS},
        {"stop_dump",               Protocol::EU_IotCmd::IOT_CMD_TASK_STOP_DUMP_GRASS},
        {"area_set",                Protocol::EU_IotCmd::IOT_CMD_MAP_AREA_SET},
        {"delete_map",              Protocol::EU_IotCmd::IOT_CMD_MAP_DELETE_MAP},
        {"req_all_map_path",        Protocol::EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH},
        {"ctl_mapping",             Protocol::EU_IotCmd::IOT_CMD_MAPPING},
        {"ctl_building_forbid",     Protocol::EU_IotCmd::IOT_CMD_FORBID_MAPPING},
        {"stop_mapping",            Protocol::EU_IotCmd::IOT_CMD_MAPPING_STOP},
        {"ctl_building_dump",       Protocol::EU_IotCmd::IOT_CMD_MAPPING_DUMP},
        {"ctl_building_bridge",     Protocol::EU_IotCmd::IOT_CMD_ECEL_BRIGE},
        {"ctl_building_border",     Protocol::EU_IotCmd::IOT_CMD_MAPPING_BORDER},
        {"clean_mode_cmd",          Protocol::EU_IotCmd::IOT_CMD_CLEAN_MODE},
        {"delete_sub_map",          Protocol::EU_IotCmd::IOT_CMD_MAP_DELETE_SUB_MAP},
        {"multi_map_ctl",           Protocol::EU_IotCmd::IOT_CMD_MULTI_MAP_CTL},
        {"ota_start",               Protocol::EU_IotCmd::IOT_CMD_CTRL_OTA_START},
        {"silent_ota",              Protocol::EU_IotCmd::IOT_CMD_CTRL_SILENT_OTA},
        {"factory_reset",           Protocol::EU_IotCmd::IOT_CMD_CTRL_FACTORY_RESET},
        {"find_robot",              Protocol::EU_IotCmd::IOT_CMD_CTRL_FIND_DEV},
        {"remote_ctl",              Protocol::EU_IotCmd::IOT_CMD_CTRL_REMOTE_CTRL},
        {"local_time",              Protocol::EU_IotCmd::IOT_CMD_CTRL_LOCAL_TIME},
        {"user_unbind",             Protocol::EU_IotCmd::IOT_CMD_CTRL_USER_UNBIND},
        {"clear_rtk_move",          Protocol::EU_IotCmd::IOT_CMD_CTRL_CLEAR_RTK_MOVE},
        {"clear_err_code",          Protocol::EU_IotCmd::IOT_CMD_CTRL_CLEAR_ERR_CODE},
        {"clear_eve_code",          Protocol::EU_IotCmd::IOT_CMD_CTRL_CLEAR_EVE_CODE},
        {"algorithm_factory_test",  Protocol::EU_IotCmd::IOT_CMD_CTRL_ALGORITHM_FACTORY_TEST},
        {"anti_loss_radius",        Protocol::EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS},
        {"exit_remote",             Protocol::EU_IotCmd::IOT_CMD_CTRL_EXIT_REMOTE},
        {"mow_remote",              Protocol::EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE},
        {"nest_param_set",          Protocol::EU_IotCmd::IOT_CMD_CONFIG_NEST_MOW_CONFIG},
        {"device_config",           Protocol::EU_IotCmd::IOT_CMD_CTRL_DEVICE_CONFIG},
        {"net_config",              Protocol::EU_IotCmd::IOT_CMD_CONFIG_NET_CONFIG},
        {"region_mow_start",        Protocol::EU_IotCmd::IOT_CMD_START_REGION_MOW},
        {"region_mow_stop",         Protocol::EU_IotCmd::IOT_CMD_STOP_REGION_MOW},
        {"nest_mow_start",          Protocol::EU_IotCmd::IOT_CMD_NEST_MOW_START},
        {"nest_mow_stop",           Protocol::EU_IotCmd::IOT_CMD_NEST_MOW_STOP},
        {"ctl_rtk_base",            Protocol::EU_IotCmd::IOT_CMD_CTL_RTK_BASE_SET},
        {"req_rtk_base_info",       Protocol::EU_IotCmd::IOT_CMD_REQ_RTK_BASE_INFO},
        {"sync_position",           Protocol::EU_IotCmd::IOT_CMD_CONFIG_SYNC_POSITION},
        {"light_switch",            Protocol::EU_IotCmd::IOT_CMD_SET_OPEN_LIGHT_INFO},
        {"edge_cut_ctl",            Protocol::EU_IotCmd::IOT_CMD_CTRL_EDGE_CUT},
        {"remote_stream",           Protocol::EU_IotCmd::IOT_CMD_CTRL_REMOTE_STREAM},
        {"maintenance_switch",       Protocol::EU_IotCmd::IOT_CMD_MAINTENANCE_SWITCH},
        {"maintenance_check",        Protocol::EU_IotCmd::IOT_CMD_MAINTENANCE_CHECK},
        {"maintenance_ctrl",         Protocol::EU_IotCmd::IOT_CMD_MAINTENANCE_CTRL},
        {"req_mp_data_list",        Protocol::EU_IotCmd::IOT_CMD_REQ_MP_DATA_LIST},
        {"upload_mp_data_file",     Protocol::EU_IotCmd::IOT_CMD_UPLOAD_MP_DATA_FILE},
    };
}
