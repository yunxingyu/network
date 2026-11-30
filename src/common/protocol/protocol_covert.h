#pragma once

#include "protocol_covert_base.h"
#include "protocol_covert_json.h"
#include <memory>

using namespace LDCtrlCmd;

namespace Protocol
{

enum class EU_ProtocolCovertType: std::uint8_t
{
    COVERT_TYPE_NONE = 0,  // 无效协议
    COVERT_TYPE_JSON       // JSON协议
};

#define COVERT_FUN(T) [](std::shared_ptr<ProtocolCovertBase> covert_base, EU_IotCmd cmd, ProtocolAnyType& protocol_data, const char* data, int len) { \
    T stru_data; \
    if(!covert_base->covert_to_protocol(cmd, data, len, stru_data)) { \
        return false; \
    } \
    \
    protocol_data = stru_data; \
    return true; \
} \

class ProtocolCovert
{
public:
    ProtocolCovert() {
        covert_map_ = {
            {EU_IotCmd::IOT_CMD_CONFIG_DISTRIBUTE_NET, COVERT_FUN(DistributionNet)},
            {EU_IotCmd::IOT_CMD_CONFIG_VOLUME_SET, COVERT_FUN(ParamSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_MOW_CONFIG, COVERT_FUN(ParamSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_RAIN_CONFIG, COVERT_FUN(ParamSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_ANTI_LOSS, COVERT_FUN(ParamSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_LOG_SWITCH, COVERT_FUN(ParamSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_INDOOR_SWITCH, COVERT_FUN(ParamSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_VOICE_SET, COVERT_FUN(VoiceSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_DRC_SWITCH, COVERT_FUN(ParamSet)},
            {EU_IotCmd::IOT_CMD_CONFIG_REQ_ALL, COVERT_FUN(GetAllProperty)},
            {EU_IotCmd::IOT_CMD_CONFIG_NEST_MOW_CONFIG, COVERT_FUN(NestParamSet)},
            {EU_IotCmd::IOT_CMD_CTL_RTK_BASE_SET, COVERT_FUN(CtlRtkBaseSet)},
            {EU_IotCmd::IOT_CMD_REQ_RTK_BASE_INFO, COVERT_FUN(ReqRtkBaseInfo)},
            {EU_IotCmd::IOT_CMD_CONFIG_SYNC_POSITION, COVERT_FUN(SyncPosition)},
            {EU_IotCmd::IOT_CMD_SET_OPEN_LIGHT_INFO, COVERT_FUN(SetOpenLightInfo)},
            {EU_IotCmd::IOT_CMD_CTRL_EDGE_CUT, COVERT_FUN(EdgeCutCtrl)},
            {EU_IotCmd::IOT_CMD_REQ_MP_DATA_LIST, COVERT_FUN(ReqMpDataList)},
            {EU_IotCmd::IOT_CMD_UPLOAD_MP_DATA_FILE, COVERT_FUN(UploadMpDataFile)},

            {EU_IotCmd::IOT_CMD_TASK_MOW_GLOBAL_START, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_AREA_START, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_AREA_STOP, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_PAUSE, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_CONTINUE, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_STOP, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_POINT, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_REQ_ALL_PATH, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_CHARGE_START, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_CHARGE_PAUSE, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_STOP_MOW_POINT, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_RID_START, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_START_DUMP_GRASS, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_STOP_DUMP_GRASS, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_START_REGION_MOW, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_STOP_REGION_MOW, COVERT_FUN(MowTaskCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_STOP_ALL_TASKS, COVERT_FUN(StopAllTasks)},
            {EU_IotCmd::IOT_CMD_MAP_DELETE_SUB_MAP, COVERT_FUN(MowTaskCtrl)},

            {EU_IotCmd::IOT_CMD_MAPPING, COVERT_FUN(MappingCtrl)},
            {EU_IotCmd::IOT_CMD_MAPPING_DUMP, COVERT_FUN(DumpMappingCtrl)},
            {EU_IotCmd::IOT_CMD_CLEAN_MODE, COVERT_FUN(CleanMode)},
            {EU_IotCmd::IOT_CMD_FORBID_MAPPING, COVERT_FUN(ForbidMappingCtrl)},
            {EU_IotCmd::IOT_CMD_MAPPING_STOP, COVERT_FUN(MappingCtrl)},
            {EU_IotCmd::IOT_CMD_MAPPING_SWITCH, COVERT_FUN(MappingCtrl)},
            {EU_IotCmd::IOT_CMD_MAPPING_ALL_PATH, COVERT_FUN(ReqAllMappingPath)},
            {EU_IotCmd::IOT_CMD_MAP_AREA_SET, COVERT_FUN(AreaSetCtrl)},
            {EU_IotCmd::IOT_CMD_MAP_DELETE_MAP, COVERT_FUN(DeleteMap)},
            {EU_IotCmd::IOT_CMD_ECEL_BRIGE, COVERT_FUN(BridgeMappingCtrl)},
            {EU_IotCmd::IOT_CMD_MAPPING_BORDER, COVERT_FUN(BorderMappingCtrl)},
            {EU_IotCmd::IOT_CMD_TASK_MOW_REGULAR, COVERT_FUN(MowRegularCtrl)},
            {EU_IotCmd::IOT_CMD_MULTI_MAP_CTL, COVERT_FUN(MultiMapCtl)},

            {EU_IotCmd::IOT_CMD_CTRL_OTA_START, COVERT_FUN(OtaStart)},
            {EU_IotCmd::IOT_CMD_CTRL_SILENT_OTA, COVERT_FUN(OtaStart)},
            {EU_IotCmd::IOT_CMD_CTRL_PIN_INPUT, COVERT_FUN(PinInput)},
            {EU_IotCmd::IOT_CMD_CTRL_PIN_RESET, COVERT_FUN(PinCodeReset)},
            {EU_IotCmd::IOT_CMD_CTRL_LOCAL_TIME, COVERT_FUN(LocalTime)},
            {EU_IotCmd::IOT_CMD_CTRL_FACTORY_RESET, COVERT_FUN(FactoryReset)},
            {EU_IotCmd::IOT_CMD_CTRL_FIND_DEV, COVERT_FUN(FindDev)},
            {EU_IotCmd::IOT_CMD_CTRL_REMOTE_CTRL, COVERT_FUN(RemoteControl)},

            {EU_IotCmd::IOT_CMD_CTRL_USER_UNBIND, COVERT_FUN(UserUnbind)},
            {EU_IotCmd::IOT_CMD_CTRL_CLEAR_RTK_MOVE, COVERT_FUN(ClearRTKMove)},
            {EU_IotCmd::IOT_CMD_CTRL_CLEAR_ERR_CODE, COVERT_FUN(ClearErrCode)},
            {EU_IotCmd::IOT_CMD_CTRL_CLEAR_EVE_CODE, COVERT_FUN(ClearEveCode)},
            {EU_IotCmd::IOT_CMD_CTRL_ALGORITHM_FACTORY_TEST, COVERT_FUN(AlgorithmFactoryTest)},
            {EU_IotCmd::IOT_CMD_CTRL_ANTO_LOSS_RADIUS, COVERT_FUN(AntiLossRadius)},
            {EU_IotCmd::IOT_CMD_CTRL_EXIT_REMOTE, COVERT_FUN(ExitRemote)},

            {EU_IotCmd::IOT_CMD_CTRL_MOW_REMOTE, COVERT_FUN(MowRemote)},
            {EU_IotCmd::IOT_CMD_CTRL_DEVICE_CONFIG, COVERT_FUN(DeviceConfig)},
            {EU_IotCmd::IOT_CMD_CONFIG_NET_CONFIG, COVERT_FUN(NetConfig)},

            {EU_IotCmd::IOT_CMD_NEST_MOW_START, COVERT_FUN(NestMowStart)},
            {EU_IotCmd::IOT_CMD_NEST_MOW_STOP, COVERT_FUN(NestMowStop)},
            {EU_IotCmd::IOT_CMD_CTRL_REMOTE_STREAM, COVERT_FUN(RemoteStream)},

            {EU_IotCmd::IOT_CMD_MAINTENANCE_SWITCH, COVERT_FUN(MaintenanceSwitchData)},
            {EU_IotCmd::IOT_CMD_MAINTENANCE_CHECK, COVERT_FUN(MaintenanceCheckData)},
            {EU_IotCmd::IOT_CMD_MAINTENANCE_CTRL, COVERT_FUN(MaintenanceCtrlData)},
        };
    }


    /**
     * @brief 协议转换接口
     * @param iot_cmd 指令类型
     * @param covert_type 指令数据格式（json,byte）
     * @param data 数据
     * @param len 数据长度
     * @param protocol_data ProtocolAnyType(std::variant 聚合体) 协议转换后数据
     * @return true 
     * @return false 
     */
    bool CovertToProtocolData(const EU_IotCmd &iot_cmd, const EU_ProtocolCovertType &covert_type, const char *data, std::uint32_t len, ProtocolAnyType &protocol_data) {
        std::shared_ptr<ProtocolCovertBase> covert_base_ptr = CreateCovertObj(covert_type);
        if (covert_base_ptr == nullptr) {
            return false;
        }

        auto itor = covert_map_.find(iot_cmd);
        if (itor != covert_map_.end()) {
            return itor->second(covert_base_ptr, iot_cmd, protocol_data, data, len);
        }

        return false;
    }

private:
    std::shared_ptr<ProtocolCovertBase> CreateCovertObj(const EU_ProtocolCovertType &covert_type) {
        if (covert_type == EU_ProtocolCovertType::COVERT_TYPE_JSON) {
            return std::make_shared<ProtocolCovertJson>();
        }

        return nullptr;
    }

private:
    std::map<EU_IotCmd, std::function<bool(std::shared_ptr<ProtocolCovertBase>, EU_IotCmd, ProtocolAnyType&, const char*, int)> > covert_map_;
};

}
