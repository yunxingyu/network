#pragma once
#include <nlohmann/json.hpp>
#include "param_monitor.h"

namespace DevModelStatus {

// 设备状态
enum class EU_DevModel {
    IDLE,           // 空闲
    PAUSE,          // 暂停
    CHARGE,         // 充电
    SLEEP,          // 休眠
    OTA,            // OTA
    POSITION,       // 定位
    GLOBAL_MOWING,  // 全局割草
    ZONE_MOWING,    // 区域割草
    POINT_MOWING,   // 定点割草
    MAPPING,        // 建图
    BACK_TO_DOCK,   // 回充
    RESUME_POINT,   // 返回断点
    SHUTDOWN,       // 关机
    REMOTE_CTRL,    // 远程控制
    FACTORY,        // 工厂模式
    DORMANT,        // 休眠模式
    CAMERA_CLEANING,    // 相机清洁
    GOTO_TARGET     // 定点到达
}

NLOHMANN_JSON_SERIALIZE_ENUM(DevModel, {
    {DevModel::IDLE, "idle"},
    {DevModel::PAUSE, "pause"},
    {DevModel::CHARGE, "charge"},
    {DevModel::SLEEP, "sleep"},
    {DevModel::OTA, "ota"},
    {DevModel::POSITION, "position"},
    {DevModel::GLOBAL_MOWING, "globalmowing"},
    {DevModel::ZONE_MOWING, "zonemowing"},
    {DevModel::POINT_MOWING, "pointmowing"},
    {DevModel::MAPPING, "mapping"},
    {DevModel::BACK_TO_DOCK, "backtodock"},
    {DevModel::RESUME_POINT, "resume_point"},
    {DevModel::SHUTDOWN, "shutdown"},
    {DevModel::REMOTE_CTRL, "remotectrl"},
    {DevModel::FACTORY, "factory"},
    {DevModel::DORMANT, "dormant"},
    {DevModel::CAMERA_CLEANING, "camera_cleaning"},
    {DevModel::GOTO_TARGET, "gototarget"}
})

// wait_download：等待下载
// downloading：下载中
// download_success：下载成功
// md5_error：固件校验失败
// upgrading：升级中
// failed：升级失败
// success：升级成功

enum class EU_OtaState {
    WAIT_DOWNLOAD,      // 等待下载
    DOWNLOADING,        // 下载中
    DOWNLOAD_SUCCESS,   // 下载成功
    MD5_ERROR,          // 固件校验失败
    UPGRADING,          // 升级中
    FAILED,             // 升级失败
    SUCCESS             // 升级成功
}
NLOHMANN_JSON_SERIALIZE_ENUM(DevModel, {
    {EU_OtaState::WAIT_DOWNLOAD, "wait_download"},
    {EU_OtaState::DOWNLOADING, "downloading"},
    {EU_OtaState::DOWNLOAD_SUCCESS, "download_success"},
    {EU_OtaState::MD5_ERROR, "md5_error"},
    {EU_OtaState::UPGRADING, "upgrading"},
    {EU_OtaState::FAILED, "failed"},
    {EU_OtaState::SUCCESS, "success"}
})

// OTA状态
struct OtaStatus {
    EU_OtaState ota_state;
    int ota_progress;
}
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(OtaStatus, ota_state, ota_progress);

void get_all_status(nlohmann::json& root_json) 
{
    iot_state.reset();
    wifi_state.reset();
    4g_state.reset();
    bt_state.reset();
    rtk_state.reset();

    nlohmann::json root_obj;
    get_ipaddr(root_json);

    root_obj.merge_patch({
        { "iot_state",  iot_state() },
        { "wifi_state", wifi_state() },
        { "4g_state",   4g_state() },
        { "bt_state",   bt_state() },
        { "rtk_state",  rtk_state() },
    });
}

void get_changed_status(nlohmann::json& root_json) 
{
    if(iot_state) {
        root_json.merge_patch({{"iot_state", iot_state()}});
        iot_state.reset();
    }

    if(wifi_state) {
        get_ipaddr(root_json);
        root_json.merge_patch({{"wifi_state", wifi_state()}});
        wifi_state.reset();
    }

    if(4g_state) {
        get_ipaddr(root_json);
        root_json.merge_patch({{"4g_state", 4g_state()}});
        4g_state.reset();
    }

    if(bt_state) {
        root_json.merge_patch({{"bt_state", bt_state()}});
        bt_state.reset();
    }

    if(rtk_state) {
        root_json.merge_patch({{"rtk_state", rtk_state()}});
        rtk_state.reset();
    }
}

static ParamMonitor<EU_DevModel> dev_model   {EU_DevModel::IDLE};

}