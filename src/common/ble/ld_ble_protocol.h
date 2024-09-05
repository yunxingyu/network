#pragma once

/**
 * @file ld_ble_protocol.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief LD蓝牙协议
 * @version 1.0
 * @date 2024-08-13
 * @copyright Copyright (c) 2024
 * 
 */

#include "protocol_covert_base.h"
#include <inttypes.h>
#include <string.h>
#include <map>

#pragma pack(push, 1)

#define MAX_PACKAGE_DATA_LEN    (144)
#define HEAD_DATA_LEN           (10)
#define CRC_DATA_LEN            (2)
#define SEND_BUF_LEN            (HEAD_DATA_LEN + MAX_PACKAGE_DATA_LEN + CRC_DATA_LEN)
#define RECV_BUF_LEN            (50 * SEND_BUF_LEN)
#define AES_MIN_DATA_LEN        (16)
#define AES_KEY                 0x1a9e0c97, 0xe922c847, 0xd934f781, 0x1e9c0215

typedef enum {
// enum class LdBleByteCmd : uint8_t {
    LD_BLE_CMD_NONE                         = 0,        // 无效命令
    
    LD_BLE_CMD_PIN_VERIFICATION             = 0x01,     // 蓝牙PIN码校验指令
    LD_BLE_CMD_DISTRIBUTION_NETWORK         = 0x02,     // 蓝牙配网指令

    LD_BLE_CMD_MAPPING_START                = 0x03,     // 开始建图
    LD_BLE_CMD_MAPPING_SWITCH               = 0x04,     // 切换建图模式
    LD_BLE_CMD_MAPPING_CTRL                 = 0x05,     // 切换建图模式
    LD_BLE_CMD_MAPPING_STOP                 = 0x06,     // 结束建图
    LD_BLE_CMD_MAPPING_ALL_PATH             = 0x07,     // 建图历史路径数据
    LD_BLE_CMD_MAPPING_CUR_PATH             = 0x08,     // 建图实时路径数据

    LD_BLE_CMD_SET_LOCAL_TIME               = 0x09,     // APP校时
    LD_BLE_CMD_CHECK_ONLINE_HEARTBEAT       = 0x10,     // 心跳包
    LD_BLE_CMD_RESET_PIN                    = 0x11,     // 修改PIN码

    LD_BLE_CMD_MAPPING_PATH_CLOSE           = 0x12,     // 路径闭合
} LdBleByteCmd;

#define BLE_PACKAGE_PROTOCOL_HEAD1   0x55
#define BLE_PACKAGE_PROTOCOL_HEAD2   0xaa

#define PACKAGE_TYPE_CMD_CTL        0x01    // 指令控制包
#define PACKAGE_TYPE_ACK_CTL        0x02    // ACK应答包

const std::map<LdBleByteCmd, Protocol::EU_IotCmd> ble_protocol_map = {
    {LdBleByteCmd::LD_BLE_CMD_PIN_VERIFICATION,         Protocol::EU_IotCmd::IOT_CMD_CTRL_PIN_INPUT},
    {LdBleByteCmd::LD_BLE_CMD_DISTRIBUTION_NETWORK,     Protocol::EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET},
    {LdBleByteCmd::LD_BLE_CMD_RESET_PIN,                Protocol::EU_IotCmd::IOT_CMD_CTRL_PIN_RESET},
    {LdBleByteCmd::LD_BLE_CMD_SET_LOCAL_TIME,           Protocol::EU_IotCmd::IOT_CMD_CTRL_LOCAL_TIME},
    {LdBleByteCmd::LD_BLE_CMD_MAPPING_CTRL,             Protocol::EU_IotCmd::IOT_CMD_CTRL_REMOTE_CTRL},
    {LdBleByteCmd::LD_BLE_CMD_MAPPING_START,            Protocol::EU_IotCmd::IOT_CMD_MAPPING_START},
    {LdBleByteCmd::LD_BLE_CMD_MAPPING_STOP,             Protocol::EU_IotCmd::IOT_CMD_MAPPING_STOP},
    {LdBleByteCmd::LD_BLE_CMD_MAPPING_SWITCH,           Protocol::EU_IotCmd::IOT_CMD_MAPPING_SWITCH},
    {LdBleByteCmd::LD_BLE_CMD_MAPPING_ALL_PATH,         Protocol::EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH}
};

#pragma pack(pop)