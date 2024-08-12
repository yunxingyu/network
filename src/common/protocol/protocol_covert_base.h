#pragma once

#include "protocol_define.h"

namespace Protocol{

enum class EU_IotCmd: std::uint8_t
{
    IOT_CMD_NONE = 0,       // 无效命令

    IOT_CMD_CONFIG_DISTRIBUTE_NET,         // 网络配置
    IOT_CMD_CONFIG_VOLUME_SET,     // 音量设置
    IOT_CMD_CONFIG_MOW_CONFIG,     // 割草参数配置
    IOT_CMD_CONFIG_RAIN_CONFIG,    // 雨量回充配置
    IOT_CMD_CONFIG_ANTI_LOSS,      // 防丢开关
    IOT_CMD_CONFIG_LOG_SWITCH,     // 日志开关
    IOT_CMD_CONFIG_INDOOR_SWITCH,  // 室内开关
    IOT_CMD_CONFIG_VOICE_SET,      // 语音设置

    IOT_CMD_TASK_MOW_GLOBAL_START,    // 开始全局割草任务
    IOT_CMD_TASK_MOW_AREA_START,      // 开始区域割草任务
    IOT_CMD_TASK_MOW_PAUSE,      // 暂停割草任务
    IOT_CMD_TASK_MOW_CONTINUE,   // 继续割草任务
    IOT_CMD_TASK_MOW_REGULAR,    // 发布预约割草任务
    IOT_CMD_TASK_MOW_POINT,      // 定点导航
    IOT_CMD_TASK_REQ_ALL_PATH,   // 请求所有路径
    IOT_CMD_TASK_CHARGE_START,        // 开始回充
    IOT_CMD_TASK_CHARGE_PAUSE,        // 停止回充
    IOT_CMD_TASK_CHARGE_CONTINUE,     // 继续回充

    IOT_CMD_MAPPING_START,      // 开始建图
    IOT_CMD_MAPPING_STOP,       // 停止建图
    IOT_CMD_MAPPING_SWITCH,     // 切换建图模式
    IOT_CMD_MAPPING_ALL_PATH,   // 同步建图路径数据
    IOT_CMD_MAP_AREA_SET,       // 设置地图区域
    IOT_CMD_MAP_DELETE_MAP,     // 删除地图

    IOT_CMD_CTRL_OTA_START,     // 开始固件升级
    IOT_CMD_CTRL_PIN_INPUT,     // PIN码验证
    IOT_CMD_CTRL_PIN_RESET,     // PIN码重置
    IOT_CMD_CTRL_LOCAL_TIME,    // 校正时钟
    IOT_CMD_CTRL_FACTORY_RESET,     // 恢复出厂设置
    IOT_CMD_CTRL_FIND_DEV,          // 查找设备
    IOT_CMD_CTRL_REMOTE_CTRL       // 远程控制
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

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, VolumeConfig& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowConfig& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, RainConfig& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, AntiLossSwitch& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, LogSwitch& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, IndoorSwitch& protocol_data) = 0;
   
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, VoiceSet& protocol_data) = 0;

    // 任务
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskGlobalStart& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskAreaStart& protocol_data) = 0;
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskPause& protocol_data) = 0;
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowTaskContinue& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowRegular& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MowPoint& protocol_data) = 0;
    
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ReqAllPath& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ChargeStart& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ChargePause& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, ChargeContinue& protocol_data) = 0;

    // 地图
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MappingStart& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MappingSwitchModel& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, MappingStop& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, GetAllMappingPath& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, AreaSet& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, DeleteMap& protocol_data) = 0;

    // 其他
    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, OtaStart& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinInput& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, PinCodeReset& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, LocalTime& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FactoryReset& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, FindDev& protocol_data) = 0;

    virtual bool covert_to_protocol(EU_IotCmd cmd, const char* data, int len, RemoteControl& protocol_data) = 0;

};

}
