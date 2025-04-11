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

#define MACHIN_FACTORTY_FILE "/oem/bin/sys_data/factory/factory_reset.txt"
#define SYSTEM_VERSION_FILE "/data/mowpack/bin/version.txt"

namespace fs = std::filesystem;
namespace DevParamInfo
{
ParamMonitor<int> dev_pin {0};
ParamMonitor<int> mow_count     {0};
ParamMonitor<int> mow_mode      {0};
ParamMonitor<int> cutter_height {0};
ParamMonitor<int> volume        {0};
ParamMonitor<int> music_package {0};
ParamMonitor<int> rain_continue_time {0};
ParamMonitor<int> log_switch    {1};
ParamMonitor<int> indoor_switch {0};
ParamMonitor<int> drc_switch    {1};
ParamMonitor<int> anti_loss_switch  {0};
ParamMonitor<int> rain_switch       {0};

ParamMonitor<int> voice_status_id = 0;  
ParamMonitor<std::string> voice_status       {""};
ParamMonitor<int> voice_progress       {0};

FwVersion fw_version {"", 0, 0, 0};
ParamMonitor<int> factory_reset {0};
ParamMonitor<long long> start_factory_reset_ts_sec{0}; 

void init_fw_version(); //获取设备版本信息

void init_config(); //初始化参数配置

void init_factory_reset(); //初始化恢复出厂设置

void changed_pin(int pin);  //pin变化回调

void changed_volume(int value); //音量变化回调

void changed_mow_count(int value); //割草次数变化回调

void changed_mow_mode(int value); //割草模式变化回调

void changed_cutter_height(int value); //割草高度变化回调

void changed_rain_switch(int value); //雨天开关变化回调

void changed_rain_end_continue_mow_time(int value); //雨天结束继续割草时间变化回调

void changed_music_package(int value); //音乐包变化回调

void changed_factory_reset(int value); //恢复出厂设置变化回调

void changed_anti_loss_switch_reset(int value);

void Indoor_Test();

void initMusicPackage();

void on_init()
{
   
    init_fw_version();
    init_config();
    init_factory_reset();

    dev_pin.RegisterChangedCallback([](int pin) { changed_pin(pin); });
    volume.RegisterChangedCallback([](int value) { changed_volume(value); });
    mow_count.RegisterChangedCallback([](int value) { changed_mow_count(value); });
    mow_mode.RegisterChangedCallback([](int value) { changed_mow_mode(value); });
    cutter_height.RegisterChangedCallback([](int value) { changed_cutter_height(value); });
    rain_switch.RegisterChangedCallback([](int value) { changed_rain_switch(value); });
    rain_continue_time.RegisterChangedCallback([](int value) { changed_rain_end_continue_mow_time(value); });
    music_package.RegisterChangedCallback([](int value) { changed_music_package(value); });
    factory_reset.RegisterChangedCallback([](int value) { changed_factory_reset(value); });
    anti_loss_switch.RegisterChangedCallback([](int value) { changed_anti_loss_switch_reset(value); });

    initMusicPackage();
}

void get_all_status(nlohmann::json& root_json) 
{
    root_json.merge_patch({
        {"volume", volume()},
        {"music_package", music_package()},
        {"rain_continue_time", rain_continue_time()},
        {"log_switch", log_switch()},
        {"indoor_switch", indoor_switch()},
        {"anti_loss_switch", anti_loss_switch()},
        {"rain_switch", rain_switch()},
        {"drc_switch", drc_switch()},
        {"factory_reset", factory_reset()},
    });

    // "param_set":{"cutter_height":60,"mow_count":2,"mow_mode":0},  适配老协议
    nlohmann::json param_set;
    param_set.merge_patch({
        {"cutter_height", cutter_height()},
        {"mow_count", mow_count()},
        {"mow_mode", mow_mode()},
    });
    root_json.merge_patch({{"param_set", param_set}});

    root_json.merge_patch({{"pin_code", dev_pin()}});

    nlohmann::json fw_version_json = fw_version;
    root_json.merge_patch({{"fw_version", fw_version_json}});

    if(1){
        nlohmann::json json_temp;
        json_temp["state"] = voice_status();
        json_temp["progress"] = voice_progress();
        json_temp["id"] = voice_status_id();
        json_temp["time"] = GetSystemTickSec();
        root_json.merge_patch({ {"voice_status", json_temp} });
    }
}

void get_changed_status(nlohmann::json& root_json) 
{
    if (cutter_height || mow_count || mow_mode) {
        mow_count.reset();
        mow_mode.reset();
        cutter_height.reset();
        nlohmann::json param_set;
        param_set.merge_patch({
            {"cutter_height", cutter_height()},
            {"mow_count", mow_count()},
            {"mow_mode", mow_mode()},
        });
        root_json.merge_patch({{"param_set", param_set}});
    }
    if(volume){
        volume.reset();
        root_json.merge_patch({ {"volume", volume()} });
    }
    if(music_package){
        music_package.reset();
        root_json.merge_patch({ {"music_package", music_package()} });
    }
    if(rain_continue_time){
        rain_continue_time.reset();
        root_json.merge_patch({ {"rain_continue_time", rain_continue_time()} });
    }
    if(rain_switch){
        rain_switch.reset();
        root_json.merge_patch({ {"rain_switch", rain_switch()} });
    }
    if(log_switch){
        log_switch.reset();
        root_json.merge_patch({ {"log_switch", log_switch()} });
    }
    if(indoor_switch){
        indoor_switch.reset();
        root_json.merge_patch({ {"indoor_switch", indoor_switch()} });
    }
    if(anti_loss_switch){
        anti_loss_switch.reset();
        root_json.merge_patch({ {"anti_loss_switch", anti_loss_switch()} });
    }
    if(drc_switch){
        drc_switch.reset();
        root_json.merge_patch({ {"drc_switch", drc_switch()} });
    }
    if(factory_reset){
        factory_reset.reset();
        root_json.merge_patch({ {"factory_reset", factory_reset()} });
    }

    if(voice_status || voice_progress){
        voice_status.reset();
        voice_progress.reset();
        nlohmann::json json_temp;
        json_temp["state"] = voice_status();
        json_temp["progress"] = voice_progress();
        json_temp["id"] = voice_status_id();
        json_temp["time"] = GetSystemTickSec();
        root_json.merge_patch({ {"voice_status", json_temp} });
    }

    Indoor_Test();
}

void init_fw_version()
{
    char system_version[128] = {0};
    FileUtils::ReadBinaryFile(SYSTEM_VERSION_FILE, system_version, sizeof(system_version));
    std::string ver(system_version);
    size_t pos = ver.find('_');
    if (pos != std::string::npos) {
        std::string version_number = ver.substr(0, pos);
        memset(system_version, 0, sizeof(system_version));
        snprintf(system_version, sizeof(system_version), version_number.c_str());
    }

    ModInfoFb main_board_info;
    ModInfoFb exten_board_info;
    ModRTKbase_heartbeat_data_st rtk_base;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_INFO_FB, &main_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_SENSOR_BOARD_INFO_FB, &exten_board_info);
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_RTK_HEARTBEAT_FB, &rtk_base);

    fw_version.system_version = system_version;
    fw_version.main_board = main_board_info.sw_board_ver;
    fw_version.exten_board = exten_board_info.sw_board_ver;
    fw_version.rtk_base = rtk_base.app_version;
}

void init_config()
{
    cutter_height.reset(DevShmObj::dev_cfg_shm.GetInt("cutter_height", 50));
    mow_count.reset(DevShmObj::dev_cfg_shm.GetInt("mow_count", 1));
    mow_mode.reset(DevShmObj::dev_cfg_shm.GetInt("mow_mode", 0));
    rain_switch.reset(DevShmObj::dev_cfg_shm.GetInt("rain_switch", 0));
    rain_continue_time.reset(DevShmObj::dev_cfg_shm.GetInt("rain_continue_time", 10800));
    volume.reset(DevShmObj::dev_cfg_shm.GetInt("volume", 100));
    music_package.reset(DevShmObj::dev_cfg_shm.GetInt("music_package", 0));
    dev_pin.reset(DevShmObj::dev_cfg_shm.GetInt("pin_code", 0));
}

void init_factory_reset()
{
    std::string factory_reset_file = MACHIN_FACTORTY_FILE;
    if(fs::exists(factory_reset_file)){
        std::string str_factory_data;
        std::ifstream jfile(factory_reset_file.c_str());
        jfile >> str_factory_data;
        jfile.close();

        if(str_factory_data.empty()){
            factory_reset.reset(0);
        }else{
            factory_reset.reset(1);
        }
    }else{
        factory_reset.reset(0);
    }

    std::cout << "======================factory_reset: " << factory_reset() <<std::endl;
}

void changed_pin(int pin)
{
    LOGE("changed_pin: %d", pin);
    // 写入配置文件
    DevShmObj::dev_cfg_shm.SetInt("pin_code", pin);
}

void changed_volume(int value)
{
    LOGE("changed_volume: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("volume", value);
}

void changed_mow_count(int value)
{
    LOGE("changed_mow_count: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_count", value);
    EventBusService::Instance()->SendEvent(EV_MOW_COUNT_CHANGE, &value, sizeof(value));
}

void changed_mow_mode(int value)
{
    LOGE("changed_mow_mode: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("mow_mode", value);
    EventBusService::Instance()->SendEvent(EV_MOW_MODE_CHANGE, &value, sizeof(value));
}

void changed_cutter_height(int value)
{
    LOGE("changed_cutter_height: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("cutter_height", value);
    EventBusService::Instance()->SendEvent(EV_CUTTER_HIGH_CHANGE, &value, sizeof(value));
}

void changed_rain_switch(int value)
{
    LOGE("changed_rain_switch: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("rain_switch", value);
}

void changed_rain_end_continue_mow_time(int value)
{
    LOGE("changed_rain_end_continue_mow_time: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("rain_end_continue_mow_time", value);
}

void changed_music_package(int value)
{
    LOGD("changed_music_package: %d", value);
    DevShmObj::dev_cfg_shm.SetInt("music_package", value);
}

void changed_factory_reset(int value)
{
    LOGD("changed_factory_reset: %d", value);
    std::cout << "======================factory_reset: " << factory_reset() <<std::endl;

    std::string factory_reset_file = MACHIN_FACTORTY_FILE;
    if(value == 0){
        fs::remove(factory_reset_file);
    }else{
        std::ofstream o_file(factory_reset_file.c_str());
        o_file << "1";
        o_file.close();
    }
}

void changed_anti_loss_switch_reset(int value)
{
    LOGD("changed_anti_loss_switch_reset: %d", value);
    if (value == 1) {
        LOGD("recv app open anti_loss");
        EventBusService::Instance()->SendEvent(EV_ANTI_LOSS_MODE_ON);
    } else {
        LOGD("recv app close anti_loss");
        EventBusService::Instance()->SendEvent(EV_ANTI_LOSS_MODE_OFF);
    }
}


void Indoor_Test() {
    // TODO. xcy add。 调试用的， 后面要去掉。强制设置成室内模式。
    if (fs::exists("Indoor_Test.txt")) {
        static uint64_t prevTs = 0;
        auto curr = GetSystemTickSec();
        if (curr - prevTs > 1000 * 60) {
            prevTs = curr;
            LOGD("Indoor_Test. set indoor ........ ");
            DevParamInfo::indoor_switch = 1;
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_ENTER);
        }
    }
}

// 初始化语音包。理论上共享内存和 /userdata/user_cfg/music/music_cfg 一致的。
// 升级的时候如果存在语音包，会覆盖掉上述目录的，但是不会改共享内存的值。
// 所以这里保持两者统一，以目录中的语音包为准。
void initMusicPackage() {
    const std::string filename = "/userdata/user_cfg/music/music_cfg";
    std::ifstream infile(filename.c_str());
    if (!infile.is_open()) {
        LOGE("initMusicPackage open file[%s] error ...", filename.c_str());
        return;
    }

    nlohmann::json j;
    infile >> j;
    infile.close();

    if (j.contains("music_language")) {
        std::string music_language = j["music_language"].get<std::string>();
        int currIndex = 0;
        for (auto ii : g_music_name) {
            if (ii == music_language) {
                music_package = currIndex;
                LOGD("initMusicPackage. set value. currIndex:%d music_language:%s", currIndex, music_language.c_str());
                return;
            }
            currIndex++;
        }
    } else {
        LOGE("initMusicPackage. Could not find 'music_language' in file[%s] ...", filename.c_str());
        return;
    }
    LOGE("initMusicPackage. error ");
}
}