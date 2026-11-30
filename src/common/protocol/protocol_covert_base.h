/**
 * @file protocol_covert_base.h
 * @author zhoukanghua(zhoukanghua@ldrobot.com)
 * @brief 乐动Iot内部通用协议
 * @version 0.2
 * @date 2025-08-27
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#pragma once

#include "ld_ctrl_cmd_define.h"

using namespace LDCtrlCmd;
namespace Protocol{

/**
 * @brief 乐动Iot内部通用协议
 * id 1~128:基础控制指令 129~256：任务控制指令
 */
enum class EU_IotCmd: std::uint8_t {
    IOT_CMD_NONE = 0,                       // 无效命令

    IOT_CMD_CTRL_PIN_INPUT = 1,             // PIN码验证
    IOT_CMD_CONFIG_DISTRIBUTE_NET,          // 网络配置
    IOT_CMD_CTRL_LOCAL_TIME,                // 校正时钟
    IOT_CMD_CTRL_PIN_RESET,                 // PIN码重置
    IOT_CMD_TASK_MOW_REGULAR,               // 预约勿扰
    IOT_CMD_CTRL_FACTORY_RESET,             // 恢复出厂设置
    IOT_CMD_CTRL_FIND_DEV,                  // 查找设备
    IOT_CMD_CONFIG_VOLUME_SET,              // 音量设置
    IOT_CMD_CONFIG_MOW_CONFIG,              // 割草参数配置
    IOT_CMD_CONFIG_RAIN_CONFIG,             // 雨量回充配置
    IOT_CMD_CONFIG_ANTI_LOSS,               // 防丢开关
    IOT_CMD_CONFIG_LOG_SWITCH,              // 日志开关
    IOT_CMD_CONFIG_INDOOR_SWITCH,           // 室内开关
    IOT_CMD_CONFIG_VOICE_SET,               // 语音设置
    IOT_CMD_CONFIG_DRC_SWITCH,              // DRC上传开关
    IOT_CMD_CONFIG_REQ_ALL,                 // 请求全量属性
    IOT_CMD_CTRL_USER_UNBIND,               // 解绑
    IOT_CMD_CTRL_CLEAR_RTK_MOVE,            // 清除RTK被移动状态
    IOT_CMD_CTRL_CLEAR_ERR_CODE,            // 清除错误码
    IOT_CMD_CTRL_CLEAR_EVE_CODE,            // 清除事件码
    IOT_CMD_CTRL_ALGORITHM_FACTORY_TEST,    // 算法产测
    IOT_CMD_CTRL_ANTO_LOSS_RADIUS,          // 安全栅栏
    IOT_CMD_CONFIG_NEST_MOW_CONFIG,         // 窝边割草参数配置
    IOT_CMD_CTRL_DEVICE_CONFIG,             // 设备参数配置
    IOT_CMD_CONFIG_NET_CONFIG,              // 网络参数配置
    IOT_CMD_CTL_RTK_BASE_SET,               // RTK基站设置
    IOT_CMD_REQ_RTK_BASE_INFO,              // 请求RTK基站信息
    IOT_CMD_CONFIG_SYNC_POSITION,           // 校准位置信息
    IOT_CMD_SET_OPEN_LIGHT_INFO,            // 设置补光灯开关
    IOT_CMD_CTRL_EDGE_CUT,                  // 打边结构伸缩控制
    IOT_CMD_MAINTENANCE_SWITCH,         // 设备维护功能开关
    IOT_CMD_MAINTENANCE_CHECK,          // 设备维护功能检查
    IOT_CMD_MAINTENANCE_CTRL,           // 设备维护功能控制
    IOT_CMD_REQ_MP_DATA_LIST,               // 查询mp_data文件列表
    IOT_CMD_UPLOAD_MP_DATA_FILE,            // 上传指定mp_data文件

    IOT_CMD_TASK_MOW_GLOBAL_START = 129,    // 开始全局割草任务
    IOT_CMD_TASK_MOW_AREA_START,            // 开始区域割草任务
    IOT_CMD_TASK_MOW_AREA_STOP,             // 停止区域割草任务
    IOT_CMD_TASK_MOW_PAUSE,                 // 暂停割草任务
    IOT_CMD_TASK_MOW_STOP,                  // 停止割草任务
    IOT_CMD_TASK_MOW_CONTINUE,              // 继续割草任务
    IOT_CMD_TASK_MOW_POINT,                 // 定点导航
    IOT_CMD_TASK_REQ_ALL_PATH,              // 请求所有路径
    IOT_CMD_TASK_CHARGE_START,              // 开始回充
    IOT_CMD_TASK_CHARGE_PAUSE,              // 停止回充
    IOT_CMD_TASK_STOP_ALL_TASKS,            // 结束当前任务
    IOT_CMD_TASK_STOP_MOW_POINT,            // 结束定点导航
    IOT_CMD_TASK_MOW_RID_START,             // 开始骑线割草
    IOT_CMD_MAPPING,                        // 建图指令
    IOT_CMD_FORBID_MAPPING,                 // 禁区指令
    IOT_CMD_MAPPING_STOP,                   // 停止建图
    IOT_CMD_MAPPING_SWITCH,                 // 切换建图模式
    IOT_CMD_MAPPING_ALL_PATH,               // 同步建图路径数据
    IOT_CMD_MAP_AREA_SET,                   // 设置地图区域
    IOT_CMD_MAP_DELETE_MAP,                 // 删除地图
    IOT_CMD_CTRL_OTA_START,                 // 开始固件升级
    IOT_CMD_CTRL_SILENT_OTA,                // 开始静默升级
    IOT_CMD_CTRL_REMOTE_CTRL,               // 远程控制
    IOT_CMD_CTRL_EXIT_REMOTE,               // 退出遥控模式
    IOT_CMD_CTRL_MOW_REMOTE,                // 遥控割草
    IOT_CMD_CTRL_MOW_NEST,                  // 窝边割草
    IOT_CMD_MAPPING_DUMP,                   // 创建倒草区域
    IOT_CMD_TASK_START_DUMP_GRASS,          // 开始倒草
    IOT_CMD_TASK_STOP_DUMP_GRASS,           // 结束倒草
    IOT_CMD_ECEL_BRIGE,                     // 电子桥编辑
    IOT_CMD_MAPPING_BORDER,                 // 地图边界编辑
    IOT_CMD_CLEAN_MODE,                     // 清洁模式
    IOT_CMD_START_REGION_MOW,               // 开启自动分区割草
    IOT_CMD_STOP_REGION_MOW,                // 停止自动分区割草
    IOT_CMD_MAP_DELETE_SUB_MAP,             // 删除子地图
    IOT_CMD_MULTI_MAP_CTL,                  // 多地图控制
    IOT_CMD_NEST_MOW_START,                 // 启动窝边草
    IOT_CMD_NEST_MOW_STOP,                  // 停止窝边草
    IOT_CMD_CTRL_REMOTE_STREAM,             // 远程推流控制（switch/start/stop/query）
};

class ProtocolCovertBase
{
public:
    virtual ~ProtocolCovertBase() {}

    /**
     * @brief 
     * @param cmd  协议指令名称
     * @param data 原始数据
     * @param len  原始数据长度
     * @param protocol_data 转换后协议数据
     * @return true 
     * @return false 
     */
    // 配置
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, DistributionNet& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ParamSet& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, NestParamSet& protocol_data) = 0;
   
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, VoiceSet& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, GetAllProperty& protocol_data) = 0;

    // 任务
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskCtrl& protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ReqAllPath& protocol_data) = 0; // xcy add.
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, StopAllTasks& protocol_data) = 0; // xcy add.

    // 地图
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MappingCtrl& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ForbidMappingCtrl &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, AreaSetCtrl& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, DeleteMap& protocol_data) = 0;

    // 其他
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, OtaStart& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinInput& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinCodeReset& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, LocalTime& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FactoryReset& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FindDev& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, RemoteControl& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, UserUnbind &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ClearRTKMove &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ClearErrCode &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ClearEveCode &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, AlgorithmFactoryTest &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, AntiLossRadius &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ExitRemote &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ReqAllMappingPath &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, CleanMode &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MowRemote &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, DeviceConfig &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, NetConfig &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, DumpMappingCtrl &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, BridgeMappingCtrl &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, BorderMappingCtrl &protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, NestMowStart &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, NestMowStop &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MowRegularCtrl &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MultiMapCtl &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, CtlRtkBaseSet &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ReqRtkBaseInfo &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, SyncPosition &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, SetOpenLightInfo &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, RemoteStream &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, EdgeCutCtrl &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MaintenanceSwitchData &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MaintenanceCheckData &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, MaintenanceCtrlData &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, ReqMpDataList &protocol_data) = 0;
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char *data, int len, UploadMpDataFile &protocol_data) = 0;
};

}
