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

#define MAX_PACK_DATA_LEN       (144)
#define PACK_HEARD_LEN          (10)
#define CRC_DATA_LEN            (2)
#define MAX_PACK_LEN            (PACK_HEARD_LEN + MAX_PACK_DATA_LEN + CRC_DATA_LEN)
#define MIN_PACK_LEN            (12)
#define RECV_BUF_LEN            (50 * SEND_BUF_LEN)
#define AES_MIN_DATA_LEN        (16)
#define AES_KEY                 0x1a9e0c97, 0xe922c847, 0xd934f781, 0x1e9c0215

#define BLE_PACKAGE_PROTOCOL_HEAD1   0x55
#define BLE_PACKAGE_PROTOCOL_HEAD2   0xaa

#define PACKAGE_TYPE_CMD_CTL        0x01    // 指令控制包
#define PACKAGE_TYPE_ACK_CTL        0x02    // ACK应答包

// 蓝牙协议版本号：作为广播 manufacturer data 第二段（{SN}_<版本>），App 扫描阶段据此判断安全模式。
//   版本 1 (LEGACY)：应用层 AES-128-ECB（mr527 及未启用链路加密的设备）
//   版本 2 (SECURE)：应用层明文，仅依赖链路层 AES-CCM（rk3576 安全连接）
// rk3576 SDK 把 manufacturer data 硬限 16 字节，SN(16 字符) 占满后只够 1 字符后缀，"_2" 放得下，"_sec=1" 会被截断。
#define BLE_PROTOCOL_VERSION_LEGACY     1
#define BLE_PROTOCOL_VERSION_SECURE     2
#define BLE_PROTOCOL_VERSION            BLE_PROTOCOL_VERSION_LEGACY   // 默认值，向后兼容(factory 等旧引用)

/**
 * @brief 乐动蓝牙协议
 * 指令ID 0x01~0x2F:基础功能协议指令 0x30~0x3F:建图指令 0x40~0x4F:割草指令 其余预留
 */
typedef enum {
    LD_BLE_CMD_NONE                         = 0,        // 无效命令
    
    LD_BLE_CMD_PIN_VERIFICATION             = 0x01,     // 蓝牙PIN码校验指令
    LD_BLE_CMD_DISTRIBUTION_NETWORK         = 0x02,     // 蓝牙配网指令
    LD_BLE_CMD_SET_LOCAL_TIME               = 0x03,     // APP校时
    LD_BLE_CMD_CHECK_ONLINE_HEARTBEAT       = 0x04,     // 心跳包
    LD_BLE_CMD_PIN_RESET                    = 0x05,     // 修改PIN码
    LD_BLE_CMD_SET_REGULAR                  = 0x06,     // 预约勿扰
    LD_BLE_CMD_FACTORY_RESET                = 0x07,     // 恢复出厂
    LD_BLE_CMD_FIND_ROBOT                   = 0x08,     // 查找机器人
    LD_BLE_CMD_FIRMWARE_UPGRADE             = 0x09,     // ota升级
    LD_BLE_CMD_CTL_RAINER                   = 0x0A,     // 雨水开关
    LD_BLE_CMD_CTL_VOLUME                   = 0x0B,     // 音量调节
    LD_BLE_CMD_CTL_VOICE                    = 0x0C,     // 切换语音包
    LD_BLE_CMD_CTL_PARAM                    = 0x0D,     // 割草参数调节
    LD_BLE_CMD_GET_ALL_GROPS                = 0x0E,     // 请求全量属性
    LD_BLE_CMD_SWICH_ANTI_LOSS              = 0x0F,     // 防丢模式
    LD_BLE_CMD_SWICH_LOG                    = 0x10,     // 文本日志
    LD_BLE_CMD_SWICH_DRC                    = 0x11,     // drc日志
    LD_BLE_CMD_SWICH_INDOOR                 = 0x12,     // 室内模式
    LD_BLE_CMD_CTL_REMOTE                   = 0X13,     // 遥控小车
    LD_BLE_CMD_CTL_CLEAR_RTK_MOVE           = 0x14,     // 清除RTK基站移动标志位
    LD_BLE_CMD_CTL_SAFETY_FENCE_SET         = 0x15,     // 安全栅栏距离设置
    LD_BLE_CMD_CTL_REMOTE_EXIT              = 0x16,     // 退出遥控模式
    LD_BLE_CMD_CTL_CLEAR_ERR_CODE           = 0x17,     // 清除错误码
    LD_BLE_CMD_CTL_CLEAR_EVE_CODE           = 0x18,     // 清除事件码
    LD_BLE_CMD_REQ_CERT                     = 0x1A,     // 请求cert证书,app做绑定校验
    LD_BLE_CMD_PERCEPTION_OBSTACLE          = 0x1B,     // 感知障碍物配置
    LD_BLE_CMD_CTL_NEST_PARAM               = 0x1C,     // 窝边草参数调节
    LD_BLE_CMD_CTL_DEVICE_CONFIG            = 0x1D,     // 设备配置
    LD_BLE_CMD_SET_SYNC_POSITION            = 0x1E,     // APP校准位置信息
    LD_BLE_CMD_REQ_RTK_BASE_INFO            = 0x1F,     // 请求RTK基站信息
    LD_BLE_CMD_CTL_RTK_BASE_SET             = 0x20,     // RTK基站设置
    LD_BLE_CMD_CTL_OPEN_LIGHT_SET           = 0x21,     // 补光灯开关设置
    LD_BLE_CMD_CTL_EDGE_CUT                 = 0x22,     // 打边摆臂伸缩控制

    LD_BLE_CMD_BUILD_MAPPING                = 0x30,     // 建图指令
    LD_BLE_CMD_BUILD_FORBID                 = 0x31,     // 禁区指令
    LD_BLE_CMD_MAPPING_REQ_ALL_PATH         = 0x32,     // 请求建图历史路径
    LD_BLE_CMD_MAPPING_CUR_PATH             = 0x33,     // 建图实时路径数据
    LD_BLE_CMD_DELETE_MAP                   = 0x34,     // 删除地图
    LD_BLE_CMD_ECEL_BRIGE                   = 0x35,     // 电子桥相关
    LD_BLE_CMD_BUILD_BORDER                 = 0x36,     // 边界编辑
    LD_BLE_CMD_MULTI_MAP                    = 0x37,     // 多地图操作
    LD_BLE_CMD_BUILD_DUMP                   = 0x38,     // 创建倒草区域
    LD_BLE_CMD_DELETE_SUB_MAP               = 0x39,     // 删除子地图
    LD_BLE_CMD_SET_AREA                     = 0x3A,     // 区域设置

    LD_BLE_CMD_MOW_START                    = 0x40,     // 开始割草
    LD_BLE_CMD_MOW_PAUSE                    = 0x41,     // 暂停割草
    LD_BLE_CMD_MOW_CONTINUE                 = 0x42,     // 继续割草
    LD_BLE_CMD_MOW_STOP                     = 0x43,     // 结束割草
    LD_BLE_CMD_CHARGE_START                 = 0x44,     // 开始回充
    LD_BLE_CMD_CHARGE_PAUSE                 = 0x45,     // 暂停回充
    LD_BLE_CMD_START_CUSTOM_AREA_MOW        = 0x46,     // 开始划区割草
    LD_BLE_CMD_STOP_CUSTOM_AREA_MOW         = 0x47,     // 结束划区割草
    LD_BLE_CMD_START_GO_TARGET_POINT        = 0x48,     // 定点到达
    LD_BLE_CMD_STOP_GO_TARGET_POINT         = 0x49,     // 结束定点到达
    LD_BLE_CMD_STOP_ALL_TASKS               = 0x4A,     // 结束当前任务
    LD_BLE_CMD_ALGORITHM_FACTORY_TEST       = 0x4B,     // 算法跑机测试
    LD_BLE_CMD_MOW_REMOTE                   = 0x4C,     // 遥控割草指令
    LD_BLE_CMD_MOW_CUR_PATH                 = 0x4D,     // 割草实时路径
    LD_BLE_CMD_MOW_RID_START                = 0x4E,     // 开始骑线割草
    LD_BLE_CMD_START_REGION_MOW             = 0x4F,     // 开始自动分区割草
    LD_BLE_CMD_STOP_REGION_MOW              = 0x50,     // 结束自动分区割草
    LD_BLE_CMD_CLEAN_MODE_CMD               = 0x51,     // 进入清洁模式
    LD_BLE_CMD_NEST_MOW_START               = 0x52,     // 开始窝边草
    LD_BLE_CMD_NEST_MOW_STOP                = 0x53,     // 结束窝边草
    LD_BLE_CMD_SEND_FILE                    = 0x54,     // 蓝牙文件上传
    LD_BLE_CMD_REQ_SEND_FILE                = 0x55,     // 请求传输指定文件指令(仅蓝牙指令)
    LD_BLE_CMD_START_DUMP_GRASS             = 0x56,     // 开始倒草
    LD_BLE_CMD_STOP_DUMP_GRASS              = 0x57,     // 结束倒草
    LD_BLE_CMD_MAINTENANCE_SWITCH           = 0x59,     // 设备维护功能开关
    LD_BLE_CMD_MAINTENANCE_CHECK            = 0x5A,     // 设备维护功能检查
    LD_BLE_CMD_MAINTENANCE_CTRL             = 0x5B,     // 自检控制指令
    LD_BLE_CMD_STATUS_REPORTED              = 0xFF      // 设备状态上报

} LdBleByteCmd;

#define BLE_PACKAGE_PROTOCOL_HEAD1   0x55
#define BLE_PACKAGE_PROTOCOL_HEAD2   0xaa

#define PACKAGE_TYPE_CMD_CTL        0x01    // 指令控制包
#define PACKAGE_TYPE_ACK_CTL        0x02    // ACK应答包

const std::map<LdBleByteCmd, Protocol::EU_IotCmd> ble_protocol_map = {
    {LdBleByteCmd::LD_BLE_CMD_PIN_VERIFICATION,         Protocol::EU_IotCmd::IOT_CMD_CTRL_PIN_INPUT},
    {LdBleByteCmd::LD_BLE_CMD_DISTRIBUTION_NETWORK,     Protocol::EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET},
    {LdBleByteCmd::LD_BLE_CMD_PIN_RESET,                Protocol::EU_IotCmd::IOT_CMD_CTRL_PIN_RESET},
    {LdBleByteCmd::LD_BLE_CMD_SET_LOCAL_TIME,           Protocol::EU_IotCmd::IOT_CMD_CTRL_LOCAL_TIME},
    {LdBleByteCmd::LD_BLE_CMD_FACTORY_RESET,            Protocol::EU_IotCmd::IOT_CMD_CTRL_FACTORY_RESET},
    {LdBleByteCmd::LD_BLE_CMD_FIND_ROBOT,               Protocol::EU_IotCmd::IOT_CMD_CTRL_FIND_DEV},
    {LdBleByteCmd::LD_BLE_CMD_FIRMWARE_UPGRADE,         Protocol::EU_IotCmd::IOT_CMD_CTRL_OTA_START},
    {LdBleByteCmd::LD_BLE_CMD_CTL_RAINER,               Protocol::EU_IotCmd::IOT_CMD_CONFIG_RAIN_CONFIG},
    {LdBleByteCmd::LD_BLE_CMD_CTL_VOLUME,               Protocol::EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET},
    {LdBleByteCmd::LD_BLE_CMD_CTL_VOICE,                Protocol::EU_IotCmd::IOT_CMD_CONFIG_VOICE_SET},
    {LdBleByteCmd::LD_BLE_CMD_CTL_PARAM,                Protocol::EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG},
    {LdBleByteCmd::LD_BLE_CMD_SWICH_ANTI_LOSS,          Protocol::EU_IotCmd::IOT_CMD_CONFIG_ANTI_LOSS},
    {LdBleByteCmd::LD_BLE_CMD_SWICH_LOG,                Protocol::EU_IotCmd::IOT_CMD_CONFIG_LOG_SWITCH},
    {LdBleByteCmd::LD_BLE_CMD_SWICH_DRC,                Protocol::EU_IotCmd::IOT_CMD_CONFIG_DRC_SWITCH},
    {LdBleByteCmd::LD_BLE_CMD_SWICH_INDOOR,             Protocol::EU_IotCmd::IOT_CMD_CONFIG_INDOOR_SWITCH},
    {LdBleByteCmd::LD_BLE_CMD_CTL_REMOTE,               Protocol::EU_IotCmd::IOT_CMD_CTRL_REMOTE_CTRL},
    {LdBleByteCmd::LD_BLE_CMD_BUILD_MAPPING,            Protocol::EU_IotCmd::IOT_CMD_MAPPING},
    {LdBleByteCmd::LD_BLE_CMD_BUILD_FORBID,             Protocol::EU_IotCmd::IOT_CMD_FORBID_MAPPING},
    {LdBleByteCmd::LD_BLE_CMD_MAPPING_REQ_ALL_PATH,     Protocol::EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH},
    {LdBleByteCmd::LD_BLE_CMD_DELETE_MAP,               Protocol::EU_IotCmd::IOT_CMD_MAP_DELETE_MAP},
    {LdBleByteCmd::LD_BLE_CMD_MOW_START,                Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START},
    {LdBleByteCmd::LD_BLE_CMD_MOW_PAUSE,                Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_PAUSE},
    {LdBleByteCmd::LD_BLE_CMD_MOW_CONTINUE,             Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_CONTINUE},
    {LdBleByteCmd::LD_BLE_CMD_MOW_STOP,                 Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_STOP},
    {LdBleByteCmd::LD_BLE_CMD_CHARGE_START,             Protocol::EU_IotCmd::IOT_CMD_TASK_CHARGE_START},
    {LdBleByteCmd::LD_BLE_CMD_CHARGE_PAUSE,             Protocol::EU_IotCmd::IOT_CMD_TASK_CHARGE_PAUSE},
    {LdBleByteCmd::LD_BLE_CMD_START_CUSTOM_AREA_MOW,    Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_AREA_START},
    {LdBleByteCmd::LD_BLE_CMD_STOP_CUSTOM_AREA_MOW,     Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_AREA_STOP},
    {LdBleByteCmd::LD_BLE_CMD_START_GO_TARGET_POINT,    Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_POINT},
    {LdBleByteCmd::LD_BLE_CMD_STOP_GO_TARGET_POINT,     Protocol::EU_IotCmd::IOT_CMD_TASK_STOP_MOW_POINT},
    {LdBleByteCmd::LD_BLE_CMD_STOP_ALL_TASKS,           Protocol::EU_IotCmd::IOT_CMD_TASK_STOP_ALL_TASKS},
    {LdBleByteCmd::LD_BLE_CMD_ALGORITHM_FACTORY_TEST,   Protocol::EU_IotCmd::IOT_CMD_CTRL_ALGORITHM_FACTORY_TEST},
    {LdBleByteCmd::LD_BLE_CMD_CTL_CLEAR_RTK_MOVE,       Protocol::EU_IotCmd::IOT_CMD_CTRL_CLEAR_RTK_MOVE},
    {LdBleByteCmd::LD_BLE_CMD_CTL_SAFETY_FENCE_SET,     Protocol::EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS},
    {LdBleByteCmd::LD_BLE_CMD_CTL_CLEAR_ERR_CODE,       Protocol::EU_IotCmd::IOT_CMD_CTRL_CLEAR_ERR_CODE},
    {LdBleByteCmd::LD_BLE_CMD_CTL_CLEAR_EVE_CODE,       Protocol::EU_IotCmd::IOT_CMD_CTRL_CLEAR_EVE_CODE},
    {LdBleByteCmd::LD_BLE_CMD_MOW_REMOTE,               Protocol::EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE},
    {LdBleByteCmd::LD_BLE_CMD_MOW_RID_START,            Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_RID_START},
    {LdBleByteCmd::LD_BLE_CMD_BUILD_DUMP,               Protocol::EU_IotCmd::IOT_CMD_MAPPING_DUMP},
    {LdBleByteCmd::LD_BLE_CMD_START_DUMP_GRASS,         Protocol::EU_IotCmd::IOT_CMD_TASK_START_DUMP_GRASS},
    {LdBleByteCmd::LD_BLE_CMD_STOP_DUMP_GRASS,          Protocol::EU_IotCmd::IOT_CMD_TASK_STOP_DUMP_GRASS},
    {LdBleByteCmd::LD_BLE_CMD_GET_ALL_GROPS,            Protocol::EU_IotCmd::IOT_CMD_CONFIG_REQ_ALL},
    {LdBleByteCmd::LD_BLE_CMD_CLEAN_MODE_CMD,           Protocol::EU_IotCmd::IOT_CMD_CLEAN_MODE},          // 清洁模式
    {LdBleByteCmd::LD_BLE_CMD_CTL_REMOTE_EXIT,          Protocol::EU_IotCmd::IOT_CMD_CTRL_EXIT_REMOTE},
    {LdBleByteCmd::LD_BLE_CMD_ECEL_BRIGE,               Protocol::EU_IotCmd::IOT_CMD_ECEL_BRIGE},
    {LdBleByteCmd::LD_BLE_CMD_BUILD_BORDER,             Protocol::EU_IotCmd::IOT_CMD_MAPPING_BORDER},
    {LdBleByteCmd::LD_BLE_CMD_CTL_DEVICE_CONFIG,        Protocol::EU_IotCmd::IOT_CMD_CTRL_DEVICE_CONFIG},
    {LdBleByteCmd::LD_BLE_CMD_SET_SYNC_POSITION,        Protocol::EU_IotCmd::IOT_CMD_CONFIG_SYNC_POSITION},
    {LdBleByteCmd::LD_BLE_CMD_START_REGION_MOW,         Protocol::EU_IotCmd::IOT_CMD_START_REGION_MOW},
    {LdBleByteCmd::LD_BLE_CMD_STOP_REGION_MOW,          Protocol::EU_IotCmd::IOT_CMD_STOP_REGION_MOW},
    {LdBleByteCmd::LD_BLE_CMD_DELETE_SUB_MAP,           Protocol::EU_IotCmd::IOT_CMD_MAP_DELETE_SUB_MAP},
    {LdBleByteCmd::LD_BLE_CMD_CTL_NEST_PARAM,           Protocol::EU_IotCmd::IOT_CMD_CONFIG_NEST_MOW_CONFIG},
    {LdBleByteCmd::LD_BLE_CMD_NEST_MOW_START,           Protocol::EU_IotCmd::IOT_CMD_NEST_MOW_START},
    {LdBleByteCmd::LD_BLE_CMD_NEST_MOW_STOP,            Protocol::EU_IotCmd::IOT_CMD_NEST_MOW_STOP},
    {LdBleByteCmd::LD_BLE_CMD_SET_AREA,                 Protocol::EU_IotCmd::IOT_CMD_MAP_AREA_SET},
    {LdBleByteCmd::LD_BLE_CMD_SET_REGULAR,              Protocol::EU_IotCmd::IOT_CMD_TASK_MOW_REGULAR},
    {LdBleByteCmd::LD_BLE_CMD_MULTI_MAP,                Protocol::EU_IotCmd::IOT_CMD_MULTI_MAP_CTL},
    {LdBleByteCmd::LD_BLE_CMD_CTL_RTK_BASE_SET,         Protocol::EU_IotCmd::IOT_CMD_CTL_RTK_BASE_SET},
    {LdBleByteCmd::LD_BLE_CMD_REQ_RTK_BASE_INFO,        Protocol::EU_IotCmd::IOT_CMD_REQ_RTK_BASE_INFO},
    {LdBleByteCmd::LD_BLE_CMD_CTL_OPEN_LIGHT_SET,       Protocol::EU_IotCmd::IOT_CMD_SET_OPEN_LIGHT_INFO},
    {LdBleByteCmd::LD_BLE_CMD_CTL_EDGE_CUT,             Protocol::EU_IotCmd::IOT_CMD_CTRL_EDGE_CUT},
    {LdBleByteCmd::LD_BLE_CMD_MAINTENANCE_SWITCH,       Protocol::EU_IotCmd::IOT_CMD_MAINTENANCE_SWITCH},
    {LdBleByteCmd::LD_BLE_CMD_MAINTENANCE_CHECK,        Protocol::EU_IotCmd::IOT_CMD_MAINTENANCE_CHECK},
    {LdBleByteCmd::LD_BLE_CMD_MAINTENANCE_CTRL,         Protocol::EU_IotCmd::IOT_CMD_MAINTENANCE_CTRL}
};

struct LDBleData {
    char data[MAX_PACK_DATA_LEN];
    int data_len;
};

struct LDBleHeader {
    uint8_t pack_type;          // 包类型 0x01[指令包],0x02[ACK应答包]
    uint8_t pack_cmd;           // LdBleByteCmd
    uint8_t pack_total;         // 总包个数
    uint8_t pack_id;            // 包序号
};

// 单包数据
struct LDBleSubPackage {
    LDBleHeader pack_header;
    LDBleData pack_data;
};

struct LDBleTotalPackage {
    uint8_t pack_total = 0; // 总包数
    uint8_t pack_cmd = 0;   // 指令ID
    uint8_t pack_type = 0;  // 包类型 0x01:指令包， 0x02:数据包
    std::map<uint8_t, LDBleData> data_map;
};

struct LDBleSendPackage {
    char data[MAX_PACK_LEN];
    int data_len;
};

#pragma pack(pop)