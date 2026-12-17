#include "dev_param_info.h"
#include "event_service.h"

#include "date_time.h"
#include "param_handle.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <file_utils.h>
#include <data_protocol.h>
#include <default_config.h>
#include <filesystem>
#include <vector>
#include <array>
#include "dev_shm.h"
#include "comm_version.h"
#include "carrier_io.h"
#include "data_common.h"
#include "model_info.h"

namespace fs = std::filesystem;
namespace DevParamInfo
{
ParamMonitor<int> dev_pin       {0};
ParamMonitor<int> mow_count     {1};
ParamMonitor<int> mow_mode      {0};
ParamMonitor<int> cutter_height {50};
ParamMonitor<int> mow_head      {0};
ParamMonitor<int> rid_switch    {0};
ParamMonitor<int> pobctl_switch {1};
ParamMonitor<int> pobctl_level  {1};
ParamMonitor<int> enable_adaptive_head {1};
ParamMonitor<int> nest_switch   {0};
ParamMonitor<int> volume        {0};
ParamMonitor<int> camera_switch {0};
ParamMonitor<int> child_lock_switch {0};
ParamMonitor<int> work_mode     {0};
ParamMonitor<int> music_package {0};
ParamMonitor<int> rain_continue_time {0};
ParamMonitor<int> log_switch    {0};
ParamMonitor<int> indoor_switch {0};
ParamMonitor<int> anti_loss_switch  {0};
ParamMonitor<int> anti_loss_radius  {50};
ParamMonitor<int> rain_switch           {0};
ParamMonitor<int> nest_mow_count        {1};
ParamMonitor<int> nest_cutter_height    {50};
ParamMonitor<int> nest_pobctl_switch    {1};
ParamMonitor<int> nest_pobctl_level     {1};
ParamMonitor<int> nest_cutter_level     {2};
ParamMonitor<int> ui_lock_key           {0};
ParamMonitor<int> grass_bag_in_position         {0};
ParamMonitor<int> grass_shield_in_position      {0};
ParamMonitor<int> edge_cut_status               {0};
ParamMonitor<int> grass_collect_mow_count       {1};
ParamMonitor<int> grass_collect_cutter_level    {3};
ParamMonitor<int> grass_collect_mow_speed       {400};
ParamMonitor<int> grass_collect_path_space      {1};
ParamMonitor<int> leaf_collect_mow_count        {1};
ParamMonitor<int> leaf_collect_cutter_level     {3};
ParamMonitor<int> leaf_collect_mow_speed        {300};
ParamMonitor<int> leaf_collect_path_space       {0};
ParamMonitor<int> fragment_collect_mow_count    {1};
ParamMonitor<int> fragment_collect_cutter_level {1};
ParamMonitor<int> fragment_collect_mow_speed    {400};
ParamMonitor<int> fragment_collect_path_space   {1};
ParamMonitor<int> rtk_base_state        {1};
ParamMonitor<int> nrtk_base_sdk         {1};
ParamMonitor<int> light_switch          {0};

ParamMonitor<int> voice_status_id           {0};  
ParamMonitor<std::string> voice_status      {""};
ParamMonitor<int> voice_progress            {0};
ParamMonitor<bool> music_cfg_change         {false}; 
ParamMonitor<std::string> download_music_name ;// 下载语音包的名字

FwVersion fw_version {"", "", "", "", "", "", "", "", "", "", "", "", "", ""};
ParamMonitor<long long> start_factory_reset_ts_sec{0};

void init_fw_version(); //获取设备版本信息

void init_config(); //初始化参数配置

void changed_pin(int pin);  //pin变化回调

void changed_volume(int value); //音量变化回调

void changed_mow_count(int value); //割草次数变化回调

void changed_mow_mode(int value); //割草模式变化回调

void changed_cutter_height(int value); //割草高度变化回调

void changed_mow_head(int value); //切割角度变化回调

void changed_rid_switch(int value); //骑线开关变化回调

void changed_rain_switch(int value); //雨天开关变化回调

void changed_rain_end_continue_mow_time(int value); //雨天结束继续割草时间变化回调

void changed_music_package(int value); //音乐包变化回调

void changed_anti_loss_switch_reset(int value); //防丢模式开关变化回调

void changed_anti_loss_radius(int value); //防丢半径变化回调

void changed_log_switch(int value); //日志上传开关变化回调

void changed_enable_adaptive_head(int value); //自适应角度开关变化回调

void changed_nest_switch(int value); //窝点开关变化回调

void changed_nest_mow_count(int value); //窝边割草次数变化回调

void changed_nest_cutter_height(int value); //窝边割草高度变化回调

void changed_nest_pobctl_switch(int value); //窝边割草避障开关变化回调

void changed_nest_pobctl_level(int value); //窝边割草避障等级变化回调

void changed_nest_cutter_level(int value); //窝边割草刀盘挡位变化回调

void changed_pobctl_switch(int value); //全局割草避障开关变化回调

void changed_pobctl_level(int value); //全局割草避障等级变化回调

void changed_camera_switch(int value); //相机异常继续干开关变化回调

void changed_rtk_base_state(int value); //RTK基站状态变化回调

void changed_nrtk_base_sdk(int value); //NRTK基站厂商变化回调

void changed_child_lock_switch(int value); //儿童锁开关变化回调

void changed_work_mode(int value); //工作模式变化回调

void changed_grass_collect_mow_count(int value);        //集草模式割草次数变化回调
void changed_grass_collect_cutter_level(int value);     //集草模式刀盘挡位变化回调
void changed_grass_collect_mow_speed(int value);        //集草模式行走速度变化回调
void changed_grass_collect_path_space(int value);       //集草模式弓子间距变化回调
void changed_leaf_collect_mow_count(int value);         //集落叶模式割草次数变化回调
void changed_leaf_collect_cutter_level(int value);      //集落叶模式刀盘挡位变化回调
void changed_leaf_collect_mow_speed(int value);         //集落叶模式行走速度变化回调
void changed_leaf_collect_path_space(int value);        //集落叶模式弓子间距变化回调
void changed_fragment_collect_mow_count(int value);     //集碎草模式割草次数变化回调
void changed_fragment_collect_cutter_level(int value);  //集碎草模式刀盘挡位变化回调
void changed_fragment_collect_mow_speed(int value);     //集碎草模式行走速度变化回调
void changed_fragment_collect_path_space(int value);    //集碎草模式弓子间距变化回调
void changed_light_switch_state(int value); //补光灯开关变化回调

void get_music_cfg(nlohmann::json& root_json);

std::string McuVersionConver(uint32_t version);

void on_init() {
    init_fw_version();
    init_config();

    dev_pin.RegisterChangedCallback([](int pin) { changed_pin(pin); });
    volume.RegisterChangedCallback([](int value) { changed_volume(value); });
    mow_count.RegisterChangedCallback([](int value) { changed_mow_count(value); });
    mow_mode.RegisterChangedCallback([](int value) { changed_mow_mode(value); });
    cutter_height.RegisterChangedCallback([](int value) { changed_cutter_height(value); });
    mow_head.RegisterChangedCallback([](int value) { changed_mow_head(value); });
    rid_switch.RegisterChangedCallback([](int value) { changed_rid_switch(value); });
    pobctl_switch.RegisterChangedCallback([](int value) { changed_pobctl_switch(value); });
    pobctl_level.RegisterChangedCallback([](int value) { changed_pobctl_level(value); });
    enable_adaptive_head.RegisterChangedCallback([](int value) { changed_enable_adaptive_head(value); });
    nest_switch.RegisterChangedCallback([](int value) { changed_nest_switch(value); });
    rain_switch.RegisterChangedCallback([](int value) { changed_rain_switch(value); });
    rain_continue_time.RegisterChangedCallback([](int value) { changed_rain_end_continue_mow_time(value); });
    music_package.RegisterChangedCallback([](int value) { changed_music_package(value); });
    anti_loss_switch.RegisterChangedCallback([](int value) { changed_anti_loss_switch_reset(value); });
    anti_loss_radius.RegisterChangedCallback([](int value) { changed_anti_loss_radius(value); });
    log_switch.RegisterChangedCallback([](int value) { changed_log_switch(value); });
    nest_mow_count.RegisterChangedCallback([](int value) { changed_nest_mow_count(value); });
    nest_cutter_height.RegisterChangedCallback([](int value) { changed_nest_cutter_height(value); });
    nest_pobctl_switch.RegisterChangedCallback([](int value) { changed_nest_pobctl_switch(value); });
    nest_pobctl_level.RegisterChangedCallback([](int value) { changed_nest_pobctl_level(value); });
    nest_cutter_level.RegisterChangedCallback([](int value) { changed_nest_cutter_level(value); });
    camera_switch.RegisterChangedCallback([](int value) { changed_camera_switch(value); });
    rtk_base_state.RegisterChangedCallback([](int value) { changed_rtk_base_state(value); });
    nrtk_base_sdk.RegisterChangedCallback([](int value) { changed_nrtk_base_sdk(value); });
    child_lock_switch.RegisterChangedCallback([](int value) { changed_child_lock_switch(value); });
    work_mode.RegisterChangedCallback([](int value) { changed_work_mode(value); });
    grass_collect_mow_count.RegisterChangedCallback([](int value) { changed_grass_collect_mow_count(value); });
    grass_collect_cutter_level.RegisterChangedCallback([](int value) { changed_grass_collect_cutter_level(value); });
    grass_collect_mow_speed.RegisterChangedCallback([](int value) { changed_grass_collect_mow_speed(value); });
    grass_collect_path_space.RegisterChangedCallback([](int value) { changed_grass_collect_path_space(value); });
    leaf_collect_mow_count.RegisterChangedCallback([](int value) { changed_leaf_collect_mow_count(value); });
    leaf_collect_cutter_level.RegisterChangedCallback([](int value) { changed_leaf_collect_cutter_level(value); });
    leaf_collect_mow_speed.RegisterChangedCallback([](int value) { changed_leaf_collect_mow_speed(value); });
    leaf_collect_path_space.RegisterChangedCallback([](int value) { changed_leaf_collect_path_space(value); });
    fragment_collect_mow_count.RegisterChangedCallback([](int value) { changed_fragment_collect_mow_count(value); });
    fragment_collect_cutter_level.RegisterChangedCallback([](int value) { changed_fragment_collect_cutter_level(value); });
    fragment_collect_mow_speed.RegisterChangedCallback([](int value) { changed_fragment_collect_mow_speed(value); });
    fragment_collect_path_space.RegisterChangedCallback([](int value) { changed_fragment_collect_path_space(value); });
    light_switch.RegisterChangedCallback([](int value) { changed_light_switch_state(value); });
}

// 割草模式参数组(work_mode + mow_collect/mow_sweep/mow_shred)上报规则:
//   非 MGS 系列(MGA "R7-3000" 等)都上报; MGS 系列仅 N8/N8 LiDAR 上报,
//   其余 MGS 机型(含后续新增型号)默认不上报。
//   - MGS 系列要放开上报的机型, 在 N8/N8 LiDAR 白名单处追加;
//   - series 未配置(kUnknown)视为非 MGS 处理, 走上报。
static bool ShouldReportWorkModeParams() {
    const model_info::Series series = model_info::GetModelInfo().series;
    const std::string& model  = model_info::GetModelInfo().model;
    
    if (series != model_info::Series::kMgs) {
        return true; // 非 MGS 系列: 上报
    }
    // MGS 系列: 仅白名单机型上报, 其余(含新增型号)不上报
    return model == "N8" || model == "N8 LiDAR";
}

void get_all_status(nlohmann::json& root_json) {
    {
        nlohmann::json json_temp;
        json_temp["log_switch"]          = log_switch();
        json_temp["indoor_switch"]       = indoor_switch();
        json_temp["rain_switch"]         = rain_switch();
        json_temp["rain_continue_time"]  = rain_continue_time();
        json_temp["anti_loss_switch"]    = anti_loss_switch();
        json_temp["anti_loss_radius"]    = anti_loss_radius();
        json_temp["pobctl_switch"]       = pobctl_switch();
        json_temp["pobctl_level"]        = pobctl_level();
        json_temp["volume"]              = volume();
        json_temp["camera_switch"]       = camera_switch();
        json_temp["child_lock_switch"]   = child_lock_switch();
        json_temp["pin_code"]            = dev_pin();
        json_temp["time"]                = GetSystemTickMs();
        root_json.merge_patch({ {"device_config", json_temp} });
    }

    {
        nlohmann::json json_temp;
        if (ShouldReportWorkModeParams()) { // MGS系列仅N8/N8 LiDAR上报, 其余(含新增)不上报; 非MGS机型上报
            nlohmann::json json_temp_grass_collect;
            json_temp_grass_collect["mow_count"] = grass_collect_mow_count();
            json_temp_grass_collect["cutter_level"] = grass_collect_cutter_level();
            json_temp_grass_collect["mow_speed"] = grass_collect_mow_speed();
            json_temp_grass_collect["path_space"] = grass_collect_path_space();
            nlohmann::json json_temp_leaf_collect;
            json_temp_leaf_collect["mow_count"] = leaf_collect_mow_count();
            json_temp_leaf_collect["cutter_level"] = leaf_collect_cutter_level();
            json_temp_leaf_collect["mow_speed"] = leaf_collect_mow_speed();
            json_temp_leaf_collect["path_space"] = leaf_collect_path_space();
            nlohmann::json json_temp_fragment_collect;
            json_temp_fragment_collect["mow_count"] = fragment_collect_mow_count();
            json_temp_fragment_collect["cutter_level"] = fragment_collect_cutter_level();
            json_temp_fragment_collect["mow_speed"] = fragment_collect_mow_speed();
            json_temp_fragment_collect["path_space"] = fragment_collect_path_space();

            json_temp["mow_collect"] = json_temp_grass_collect;
            json_temp["mow_sweep"] = json_temp_leaf_collect;
            json_temp["mow_shred"] = json_temp_fragment_collect;
            json_temp["work_mode"]       = work_mode();
        }

        json_temp["mow_count"]       = mow_count();
        json_temp["mow_mode"]        = mow_mode();
        json_temp["cutter_height"]   = cutter_height();
        json_temp["mow_head"]        = mow_head();
        json_temp["rid_switch"]      = rid_switch();
        json_temp["enable_adaptive_head"] = enable_adaptive_head();
        json_temp["nest_switch"]     = nest_switch();
        
        json_temp["time"]            = GetSystemTickMs();
        root_json.merge_patch({ {"param_set", json_temp} });
    }

    {
        nlohmann::json json_temp;
        json_temp["mow_count"]       = nest_mow_count();
        json_temp["cutter_height"]   = nest_cutter_height();
        json_temp["pobctl_switch"]   = nest_pobctl_switch();
        json_temp["pobctl_level"]    = nest_pobctl_level();
        json_temp["cutter_level"]    = nest_cutter_level();
        json_temp["time"]            = GetSystemTickMs();
        root_json.merge_patch({ {"nest_param_set", json_temp} });
    }

    {
        init_fw_version();
        nlohmann::json json_temp = fw_version;
        json_temp["time"]        = GetSystemTickMs();
        LOGD("========================= fw_version[%s]",json_temp.dump(2).c_str());
        root_json.merge_patch({{"fw_version", json_temp}});
    }

    {
        nlohmann::json json_temp;
        json_temp["state"] = voice_status();
        json_temp["progress"] = voice_progress();
        json_temp["name"] = download_music_name();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"voice_status", json_temp} });
    }

    {
        // 钥匙开关: CAN 中包下发的 ModCanLockKeyFb(MOD_ID_KEY_PIN_FB, 1字节, 与共享内存表登记的长度一致)
        // 注: MOD_ID_UI_KEY_FB 存的是 CAN 的 ModCanPressKeyFb(power/mow/home), 没有钥匙字段, 不参与判断
        ModCanLockKeyFb key_pin_mod = {0};
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_KEY_PIN_FB, &key_pin_mod);
        ui_lock_key = key_pin_mod.lock_key;
        nlohmann::json json_temp;
        json_temp["value"] = ui_lock_key();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"ui_lock", json_temp} });
    }

    {
        grass_bag_in_position = CarrierIo::IsGrassBagInPosition();
        grass_shield_in_position = CarrierIo::IsGrassShieldInPosition();
        nlohmann::json json_temp;
        json_temp["grass_bag_in_position"] = grass_bag_in_position();
        json_temp["grass_shield_in_position"] = grass_shield_in_position();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"grass_state", json_temp} });
    }

    {
        edge_cut_status = CarrierIo::GetEdgeCutterArmStatus();
        nlohmann::json json_temp;
        json_temp["value"] = edge_cut_status();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"edge_cut_status", json_temp} });
    }

    {
        nlohmann::json json_temp;
        json_temp["rtk_base_state"] = rtk_base_state();
        json_temp["nrtk_base_sdk"] = nrtk_base_sdk();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"ctl_rtk_base", json_temp} });
    }

    {
        nlohmann::json json_temp;
        json_temp["value"] = light_switch();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({{"light_switch", json_temp}});
    }
}

void get_changed_status(nlohmann::json& root_json) {
    if (cutter_height || mow_count || mow_mode || mow_head || rid_switch || enable_adaptive_head || nest_switch || work_mode ||
        grass_collect_mow_count || grass_collect_cutter_level || grass_collect_mow_speed || grass_collect_path_space ||
        leaf_collect_mow_count || leaf_collect_cutter_level || leaf_collect_mow_speed || leaf_collect_path_space ||
        fragment_collect_mow_count || fragment_collect_cutter_level || fragment_collect_mow_speed || fragment_collect_path_space) {
        mow_count.reset();
        mow_mode.reset();
        cutter_height.reset();
        mow_head.reset();
        rid_switch.reset();
        enable_adaptive_head.reset();
        nest_switch.reset();
        work_mode.reset();
        grass_collect_mow_count.reset();
        grass_collect_cutter_level.reset();
        grass_collect_mow_speed.reset();
        grass_collect_path_space.reset();
        leaf_collect_mow_count.reset();
        leaf_collect_cutter_level.reset();
        leaf_collect_mow_speed.reset();
        leaf_collect_path_space.reset();
        fragment_collect_mow_count.reset();
        fragment_collect_cutter_level.reset();
        fragment_collect_mow_speed.reset();
        fragment_collect_path_space.reset();
        nlohmann::json json_temp_grass_collect;
        json_temp_grass_collect["mow_count"] = grass_collect_mow_count();
        json_temp_grass_collect["cutter_level"] = grass_collect_cutter_level();
        json_temp_grass_collect["mow_speed"] = grass_collect_mow_speed();
        json_temp_grass_collect["path_space"] = grass_collect_path_space();
        nlohmann::json json_temp_leaf_collect;
        json_temp_leaf_collect["mow_count"] = leaf_collect_mow_count();
        json_temp_leaf_collect["cutter_level"] = leaf_collect_cutter_level();
        json_temp_leaf_collect["mow_speed"] = leaf_collect_mow_speed();
        json_temp_leaf_collect["path_space"] = leaf_collect_path_space();
        nlohmann::json json_temp_fragment_collect;
        json_temp_fragment_collect["mow_count"] = fragment_collect_mow_count();
        json_temp_fragment_collect["cutter_level"] = fragment_collect_cutter_level();
        json_temp_fragment_collect["mow_speed"] = fragment_collect_mow_speed();
        json_temp_fragment_collect["path_space"] = fragment_collect_path_space();
        nlohmann::json param_set;
        if (ShouldReportWorkModeParams()) { // MGS系列仅N8/N8 LiDAR上报, 其余(含新增)不上报; 非MGS机型上报
            param_set.merge_patch({
                {"cutter_height", cutter_height()},
                {"mow_count", mow_count()},
                {"mow_mode", mow_mode()},
                {"mow_head", mow_head()},
                {"rid_switch", rid_switch()},
                {"enable_adaptive_head", enable_adaptive_head()},
                {"nest_switch", nest_switch()},
                {"work_mode", work_mode()},
                {"mow_collect", json_temp_grass_collect},
                {"mow_sweep", json_temp_leaf_collect},
                {"mow_shred", json_temp_fragment_collect},
                {"time", GetSystemTickMs()},
            });
        } else {
            param_set.merge_patch({
                {"cutter_height", cutter_height()},
                {"mow_count", mow_count()},
                {"mow_mode", mow_mode()},
                {"mow_head", mow_head()},
                {"rid_switch", rid_switch()},
                {"enable_adaptive_head", enable_adaptive_head()},
                {"nest_switch", nest_switch()},
                {"time", GetSystemTickMs()},
            });    
        }

        root_json.merge_patch({{"param_set", param_set}});
    }

    if (nest_mow_count || nest_cutter_height || nest_pobctl_switch || nest_pobctl_level || nest_cutter_level) {
        nest_mow_count.reset();
        nest_cutter_height.reset();
        nest_pobctl_switch.reset();
        nest_pobctl_level.reset();
        nest_cutter_level.reset();
        nlohmann::json nest_param_set;
        nest_param_set.merge_patch({
            {"mow_count", nest_mow_count()},
            {"cutter_height", nest_cutter_height()},
            {"pobctl_switch", nest_pobctl_switch()},
            {"pobctl_level", nest_pobctl_level()},
            {"cutter_level", nest_cutter_level()},
            {"time", GetSystemTickMs()},
        });
        root_json.merge_patch({{"nest_param_set", nest_param_set}});
    }

    if (log_switch || indoor_switch || rain_switch || rain_continue_time || anti_loss_switch || anti_loss_radius || 
        pobctl_switch || pobctl_level || volume || camera_switch || child_lock_switch) {
        log_switch.reset();
        indoor_switch.reset();
        rain_switch.reset();
        rain_continue_time.reset();
        anti_loss_switch.reset();
        anti_loss_radius.reset();
        pobctl_switch.reset();
        pobctl_level.reset();
        volume.reset();
        camera_switch.reset();
        child_lock_switch.reset();
        nlohmann::json json_temp;
        json_temp["log_switch"] = log_switch();
        json_temp["indoor_switch"] = indoor_switch();
        json_temp["rain_switch"] = rain_switch();
        json_temp["rain_continue_time"] = rain_continue_time();
        json_temp["anti_loss_switch"] = anti_loss_switch();
        json_temp["anti_loss_radius"] = anti_loss_radius();
        json_temp["pobctl_switch"] = pobctl_switch();
        json_temp["pobctl_level"] = pobctl_level();
        json_temp["volume"] = volume();
        json_temp["camera_switch"] = camera_switch();
        json_temp["child_lock_switch"] = child_lock_switch();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"device_config", json_temp} });
    }

    if(voice_status || voice_progress){
        voice_status.reset();
        voice_progress.reset();
        nlohmann::json json_temp;
        json_temp["state"] = voice_status();
        json_temp["progress"] = voice_progress();
        json_temp["name"] = download_music_name();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"voice_status", json_temp} });
    }

    if (music_cfg_change) {
        music_cfg_change = false;
        music_cfg_change.reset();
        get_music_cfg(root_json);
    }

    {
        // 钥匙开关: CAN 中包下发的 ModCanLockKeyFb(MOD_ID_KEY_PIN_FB, 1字节, 与共享内存表登记的长度一致)
        // 注: MOD_ID_UI_KEY_FB 存的是 CAN 的 ModCanPressKeyFb(power/mow/home), 没有钥匙字段, 不参与判断
        ModCanLockKeyFb key_pin_mod = {0};
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_KEY_PIN_FB, &key_pin_mod);
        ui_lock_key = key_pin_mod.lock_key;
        if (ui_lock_key) {
            ui_lock_key.reset();
            nlohmann::json json_temp;
            json_temp["value"] = ui_lock_key();
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({{"ui_lock", json_temp}});
        }
    }

    if (rtk_base_state || nrtk_base_sdk) {
        rtk_base_state.reset();
        nrtk_base_sdk.reset();
        nlohmann::json json_temp;
        json_temp["rtk_base_state"] = rtk_base_state();
        json_temp["nrtk_base_sdk"] = nrtk_base_sdk();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"ctl_rtk_base", json_temp} });
    }
    
    {
        grass_bag_in_position = CarrierIo::IsGrassBagInPosition();
        grass_shield_in_position = CarrierIo::IsGrassShieldInPosition();
        if (grass_bag_in_position || grass_shield_in_position) {
            grass_bag_in_position.reset();
            grass_shield_in_position.reset();
            nlohmann::json json_temp;
            json_temp["grass_bag_in_position"] = grass_bag_in_position();
            json_temp["grass_shield_in_position"] = grass_shield_in_position();
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({ {"grass_state", json_temp} });
        }
    }

    {
        edge_cut_status = CarrierIo::GetEdgeCutterArmStatus();
        if (edge_cut_status) {
            edge_cut_status.reset();
            nlohmann::json json_temp;
            json_temp["value"] = edge_cut_status();
            json_temp["time"] = GetSystemTickMs();
            root_json.merge_patch({ {"edge_cut_status", json_temp} });
        }
    }

    if (light_switch) {
        light_switch.reset();
        nlohmann::json json_temp;
        json_temp["value"] = light_switch();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"light_switch", json_temp} });
    }
}

#define SYSTEM_VERSION_FILE "/data/mowpack/bin/version.txt"
void init_fw_version() {
    // 1.获取算法板软件版本号
    char system_version[64] = {0};
    // char buildTime[20];
    // GetBuildTime(buildTime, sizeof(buildTime));
    // snprintf(system_version, sizeof(system_version), "%s_%d_%s", MOWER_PACK_VERSION_NUMBER, GetGitCnt(), buildTime);
    // snprintf(system_version, sizeof(system_version), "%s", MOWER_PACK_VERSION_NUMBER);

    if (FileUtils::FileExist(SYSTEM_VERSION_FILE) == true) {
        int size = FileUtils::GetFileSize(SYSTEM_VERSION_FILE);
        std::vector<uint8_t> source_buffer;
        source_buffer.resize(size);
        if (FileUtils::ReadBinaryFile(SYSTEM_VERSION_FILE, (uint8_t *)source_buffer.data(), source_buffer.size()) <= 0) {
            LOGE("ReadBinaryFile %s failed", SYSTEM_VERSION_FILE);
        } else {
            std::string system_version_str(source_buffer.begin(), source_buffer.end());
            size_t pos = system_version_str.find('_');
            if (pos != std::string::npos) {
                std::string version_number = system_version_str.substr(0, pos);
                strncpy(system_version, version_number.c_str(), sizeof(system_version) - 1);
                system_version[sizeof(system_version) - 1] = '\0';
            }
        }
    }

    if (strcmp(system_version, "") == 0) {
        strcpy(system_version, MOWER_PACK_VERSION_NUMBER);
    }

    // 2.获取镜像版本号
    char image_version[16] = {0};
    constexpr char IMG_VERSION_PATH[] = "/oem/bin/sys_data/";
    constexpr char IMG_VERSION_FILE_NAME[] = "sysversion";
    std::string img_version_path = std::string(IMG_VERSION_PATH) + IMG_VERSION_FILE_NAME;
    if (std::filesystem::exists(img_version_path)) {
        std::ifstream file(img_version_path);
        if (file.is_open()) {
            std::string version;
            if (std::getline(file, version)) {
                snprintf(image_version, sizeof(image_version), "%s", version.c_str());
            }
        } else {
            LOGE("image_version file open failed: %s", img_version_path.c_str());
        }
    } else {
        LOGE("image_version file does not exist: %s", img_version_path.c_str());
    }

    LOGI("system_version: %s, image_version: %s", system_version, image_version);

    // 3.获取各子系统mcu版本号
    ModBoardMainVerInfoFb main_board_info;
    ModBoardExtenVerInfoFb exten_board_info;
    ModRtkDebugFb rtk_debug_info;
    ModBoardChargeBaseVerInfoFb charge_base_info;
    ModBoardUiVerInfoFb ui_board_info;
    ModBoardCutterVerInfoFb cutter_board_info;
    ModBoardCollectorVerInfoFb collector_board_info;
    ModLidarInfoFb lidar_info;
    ModWheelRightFb wheel_right_board_info;
    ModWheelLeftFb wheel_left_board_info;

    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_WHEEL_LEFT_FB, &wheel_left_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_WHEEL_RIGHT_FB, &wheel_right_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BOARD_VERSION_INFO_FB, &main_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_EXTEN_BOARD_VERSION_INFO_FB, &exten_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_RTK_DEBUG_FB, &rtk_debug_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BOARD_CHARGEBASE_VERINFO_FB, &charge_base_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BOARD_UI_VERINFO_FB, &ui_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BOARD_CUTTER_VERINFO_FB, &cutter_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BOARD_COLLECTOR_VERINFO_FB, &collector_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_LIDAR_INFO_FB, &lidar_info);

    fw_version.system_version   = system_version;
    fw_version.image_version    = image_version;
    fw_version.main_board       = McuVersionConver(main_board_info.app_version);
    fw_version.exten_board      = McuVersionConver(exten_board_info.app_version);
    fw_version.rtk_base         = McuVersionConver(rtk_debug_info.RTKlorabase_version);
    fw_version.rtk_base_module  = (rtk_debug_info.RTK_base_version);
    fw_version.rtk_mobile       = (rtk_debug_info.RTK_mobile_version);
    fw_version.charge_board     = McuVersionConver(charge_base_info.app_version);
    fw_version.ui_board         = McuVersionConver(ui_board_info.app_version);
    fw_version.cutter_board     = McuVersionConver(cutter_board_info.app_version);
    fw_version.collector_board  = McuVersionConver(collector_board_info.app_version);
    fw_version.lidar_board      = lidar_info.trans_firmware_version;
    fw_version.wheel_left_board = std::to_string(wheel_left_board_info.motor_version);
    fw_version.wheel_right_board= std::to_string(wheel_right_board_info.motor_version);

}

void init_config() {
    cutter_height.reset(DevShmObj::dev_cfg_shm.GetInt("cutter_height", 50));
    mow_head.reset(DevShmObj::dev_cfg_shm.GetInt("mow_head", 0));
    rid_switch.reset(DevShmObj::dev_cfg_shm.GetInt("mow_ride_border", 0));
    pobctl_switch.reset(DevShmObj::dev_cfg_shm.GetInt("visual_ignore_obstacle_switch", 1));
    pobctl_level.reset(DevShmObj::dev_cfg_shm.GetInt("obstacle_avoid_level", 1));
    enable_adaptive_head.reset(DevShmObj::dev_cfg_shm.GetInt("enable_adaptive_head", 0));
    nest_switch.reset(DevShmObj::dev_cfg_shm.GetInt("mow_nest", 0));
    mow_count.reset(DevShmObj::dev_cfg_shm.GetInt("mow_count", 1));
    mow_mode.reset(DevShmObj::dev_cfg_shm.GetInt("mow_mode", 0));
    rain_switch.reset(DevShmObj::dev_cfg_shm.GetInt("rain_switch", 0));
    rain_continue_time.reset(DevShmObj::dev_cfg_shm.GetInt("rain_end_continue_mow_time", 10800));
    volume.reset(DevShmObj::dev_cfg_shm.GetInt("volume", 100));
    music_package.reset(DevShmObj::dev_cfg_shm.GetInt("music_package", 0));
    dev_pin.reset(DevShmObj::dev_cfg_shm.GetInt("pin_code", 0));
    log_switch.reset(DevShmObj::dev_cfg_shm.GetInt("log_switch", 0));
    nest_mow_count.reset(DevShmObj::dev_cfg_shm.GetInt("nest_mow_count", 1));
    nest_cutter_height.reset(DevShmObj::dev_cfg_shm.GetInt("nest_cutter_height", 50));
    nest_pobctl_switch.reset(DevShmObj::dev_cfg_shm.GetInt("nest_visual_ignore_obstacle_switch", 1));
    nest_pobctl_level.reset(DevShmObj::dev_cfg_shm.GetInt("nest_obstacle_avoid_level", 1));
    nest_cutter_level.reset(DevShmObj::dev_cfg_shm.GetInt("nest_cutter_level", 2));
    anti_loss_switch.reset(DevShmObj::dev_cfg_shm.GetBool("anti_loss_mode", false));
    anti_loss_radius.reset(DevShmObj::dev_cfg_shm.GetInt("anti_loss_radius", 50));
    camera_switch.reset(DevShmObj::dev_cfg_shm.GetInt("camera_switch", 0));
    rtk_base_state.reset(DevShmObj::dev_cfg_shm.GetInt("rtk_base_state", 1));
    nrtk_base_sdk.reset(DevShmObj::dev_cfg_shm.GetInt("nrtk_base_sdk", 1));
    child_lock_switch.reset(DevShmObj::dev_cfg_shm.GetInt("child_lock_switch", 0));
    work_mode.reset(DevShmObj::dev_cfg_shm.GetInt("work_mode", 0));
    grass_collect_mow_count.reset(DevShmObj::dev_cfg_shm.GetInt("grass_collect_count", 1));
    grass_collect_cutter_level.reset(DevShmObj::dev_cfg_shm.GetInt("grass_collect_cutter_level", 3));
    grass_collect_mow_speed.reset(DevShmObj::dev_cfg_shm.GetInt("grass_collect_zig_zag_speed", 400));
    grass_collect_path_space.reset(DevShmObj::dev_cfg_shm.GetInt("grass_collect_zig_zag_gap", 1));
    leaf_collect_mow_count.reset(DevShmObj::dev_cfg_shm.GetInt("leaf_collect_count", 2));
    leaf_collect_cutter_level.reset(DevShmObj::dev_cfg_shm.GetInt("leaf_collect_cutter_level", 3));
    leaf_collect_mow_speed.reset(DevShmObj::dev_cfg_shm.GetInt("leaf_collect_zig_zag_speed", 300));
    leaf_collect_path_space.reset(DevShmObj::dev_cfg_shm.GetInt("leaf_collect_zig_zag_gap", 0));
    fragment_collect_mow_count.reset(DevShmObj::dev_cfg_shm.GetInt("mow_count", 1));
    fragment_collect_cutter_level.reset(DevShmObj::dev_cfg_shm.GetInt("mow_cutter_level", 1));
    fragment_collect_mow_speed.reset(DevShmObj::dev_cfg_shm.GetInt("mow_zig_zag_speed", 600));
    fragment_collect_path_space.reset(DevShmObj::dev_cfg_shm.GetInt("mow_zig_zag_gap", 1));
    light_switch.reset(DevShmObj::dev_cfg_shm.GetInt("light_switch_new", 1));
}

void changed_pin(int pin)
{
    LOGI("changed_pin: %d", pin);
    // 写入配置文件
    DevShmObj::dev_cfg_shm.SetInt("pin_code", pin);
}

void changed_volume(int value)
{
    LOGI("changed_volume: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("volume", value);
}

void changed_mow_count(int value)
{
    LOGI("changed_mow_count: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_count", value);
    EventBusService::Instance()->SendEvent(EV_MOW_COUNT_CHANGE, &value, sizeof(value));
}

void changed_mow_mode(int value)
{
    LOGI("changed_mow_mode: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_mode", value);
    EventBusService::Instance()->SendEvent(EV_MOW_MODE_CHANGE, &value, sizeof(value));
}

void changed_cutter_height(int value)
{
    LOGI("changed_cutter_height: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("cutter_height", value);
    EventBusService::Instance()->SendEvent(EV_CUTTER_HIGH_CHANGE, &value, sizeof(value));
}

void changed_mow_head(int value) {
    LOGI("changed_mow_head:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_head", value);
}

void changed_rid_switch(int value) {
    LOGI("changed_rid_switch:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_ride_border", value);
    EventBusService::Instance()->SendEvent(EV_SET_MOW_RIDE_BORDER_CMD, &value, sizeof(value));
}

void changed_enable_adaptive_head(int value) {
    LOGI("changed_enable_adaptive_head:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("enable_adaptive_head", value);
}

void changed_nest_switch(int value) {
    LOGI("changed_nest_switch:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_nest", value);
}

void changed_rain_switch(int value)
{
    LOGI("changed_rain_switch: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("rain_switch", value);
}

void changed_rain_end_continue_mow_time(int value)
{
    LOGI("changed_rain_end_continue_mow_time: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("rain_end_continue_mow_time", value);
}

void changed_music_package(int value)
{
    LOGI("changed_music_package: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("music_package", value);
}

void changed_log_switch(int value)
{
    LOGI("changed_log_switch: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("log_switch", value);
}

void changed_anti_loss_switch_reset(int value)
{
    LOGI("changed_anti_loss_switch_reset: %d", value);
    if (value == 1) {
        LOGD("recv app open anti_loss");
        EventBusService::Instance()->SendEvent(EV_ANTI_LOSS_MODE_ON);
        DevShmObj::dev_cfg_shm.SetBool("anti_loss_mode", true);
    } else {
        LOGD("recv app close anti_loss");
        EventBusService::Instance()->SendEvent(EV_ANTI_LOSS_MODE_OFF);
        DevShmObj::dev_cfg_shm.SetBool("anti_loss_mode", false);
    }
}

void changed_anti_loss_radius(int value)
{
    LOGI("changed_anti_loss_radius: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("anti_loss_radius", value);
}

void get_music_cfg(nlohmann::json &root_json) {
    nlohmann::json j;
    if (!ReadNlohmannJson("/userdata/user_cfg/music/music_cfg", j)) {
        LOGE("read music_cfg failed");
        return;
    }
    root_json["music_cfg"] = j;
}

void changed_nest_mow_count(int value) {
    LOGI("changed_nest_mow_count:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("nest_mow_count", value);
}

void changed_nest_cutter_height(int value) {
    LOGI("changed_nest_cutter_height:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("nest_cutter_height", value);
}

void changed_nest_pobctl_switch(int value) {
    LOGI("changed_nest_pobctl_switch:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("nest_visual_ignore_obstacle_switch", value);
}

void changed_nest_pobctl_level(int value) {
    LOGI("changed_nest_pobctl_level:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("nest_obstacle_avoid_level", value);
}

void changed_nest_cutter_level(int value) {
    LOGI("changed_nest_cutter_level:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("nest_cutter_level", value);
}

void changed_pobctl_switch(int value) {
    LOGI("changed_pobctl_switch:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("visual_ignore_obstacle_switch", value);
}

void changed_pobctl_level(int value) {
    LOGI("changed_pobctl_level:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("obstacle_avoid_level", value);
}

void changed_camera_switch(int value) {
    LOGI("changed_camera_switch:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("camera_switch", value);
}

void changed_child_lock_switch(int value) {
    LOGI("changed_child_lock_switch:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("child_lock_switch", value);
}

void changed_work_mode(int value) {
    LOGI("changed_work_mode:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("work_mode", value);
}

void changed_grass_collect_mow_count(int value) {
    LOGI("changed_grass_collect_mow_count:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("grass_collect_count", value);
    EventBusService::Instance()->SendEvent(EV_MOW_COUNT_CHANGE, &value, sizeof(value));
}

void changed_grass_collect_cutter_level(int value) {
    LOGI("changed_grass_collect_cutter_level:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("grass_collect_cutter_level", value);
    EventBusService::Instance()->SendEvent(EV_CUTTER_SPEED_CHANGE, &value, sizeof(value));
}

void changed_grass_collect_mow_speed(int value) {
    LOGI("changed_grass_collect_mow_speed:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("grass_collect_zig_zag_speed", value);
    EventBusService::Instance()->SendEvent(EV_ZIGZAG_SPEED_CHANGE, &value, sizeof(value));
}

void changed_grass_collect_path_space(int value) {
    LOGI("changed_grass_collect_path_space:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("grass_collect_zig_zag_gap", value);
    EventBusService::Instance()->SendEvent(EV_ZIGZAG_GAP_CHANGE, &value, sizeof(value));
}

void changed_leaf_collect_mow_count(int value) {
    LOGI("changed_leaf_collect_mow_count:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("leaf_collect_count", value);
    EventBusService::Instance()->SendEvent(EV_MOW_COUNT_CHANGE, &value, sizeof(value));
}

void changed_leaf_collect_cutter_level(int value) {
    LOGI("changed_leaf_collect_cutter_level:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("leaf_collect_cutter_level", value);
    EventBusService::Instance()->SendEvent(EV_CUTTER_SPEED_CHANGE, &value, sizeof(value));
}

void changed_leaf_collect_mow_speed(int value) {
    LOGI("changed_leaf_collect_mow_speed:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("leaf_collect_zig_zag_speed", value);
    EventBusService::Instance()->SendEvent(EV_ZIGZAG_SPEED_CHANGE, &value, sizeof(value));
}

void changed_leaf_collect_path_space(int value) {
    LOGI("changed_leaf_collect_path_space:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("leaf_collect_zig_zag_gap", value);
    EventBusService::Instance()->SendEvent(EV_ZIGZAG_GAP_CHANGE, &value, sizeof(value));
}

void changed_fragment_collect_mow_count(int value) {
    LOGI("changed_fragment_collect_mow_count:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_count", value);
    EventBusService::Instance()->SendEvent(EV_MOW_COUNT_CHANGE, &value, sizeof(value));
}

void changed_fragment_collect_cutter_level(int value) {
    LOGI("changed_fragment_collect_cutter_level:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_cutter_level", value);
    EventBusService::Instance()->SendEvent(EV_CUTTER_SPEED_CHANGE, &value, sizeof(value));
}

void changed_fragment_collect_mow_speed(int value) {
    LOGI("changed_fragment_collect_mow_speed:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_zig_zag_speed", value);
    EventBusService::Instance()->SendEvent(EV_ZIGZAG_SPEED_CHANGE, &value, sizeof(value));
}

void changed_fragment_collect_path_space(int value) {
    LOGI("changed_fragment_collect_path_space:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_zig_zag_gap", value);
    EventBusService::Instance()->SendEvent(EV_ZIGZAG_GAP_CHANGE, &value, sizeof(value));
}

std::string McuVersionConver(uint32_t version) {
    if (version == 0) {
        return "";
    }

    char version_str[16] = {0};
    uint8_t major = (version >> 16) & 0xFF;
    uint8_t minor = (version >> 8) & 0xFF;
    uint8_t patch = (version >> 0) & 0xFF;
    snprintf(version_str, sizeof(version_str), "%X.%X.%X", major, minor, patch);
    return std::string(version_str);
}

void changed_rtk_base_state(int value) {
    LOGI("changed_rtk_base_state:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("rtk_base_state", value);
}

void changed_nrtk_base_sdk(int value) {
    LOGI("changed_nrtk_base_sdk:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("nrtk_base_sdk", value);
}

void changed_light_switch_state(int value) {
    LOGI("changed_light_switch_state:%d", value);
    DevShmObj::dev_cfg_shm.SetInt("light_switch_new", value);
}

}