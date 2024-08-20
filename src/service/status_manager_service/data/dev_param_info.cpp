#include "dev_param_info.h"
#include <file_utils.h>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <file_utils.h>
#include <data_protocol.h>
#include <default_config.h>

#include "dev_shm.h"

#define MACHIN_INFO_FILE "/oem/bin/sys_data/factory/machine_info.json"
#define SYSTEM_VERSION_FILE "/data/mowpack/bin/version.txt"
namespace DevParamInfo
{
std::string dev_sn  {""};
ParamMonitor<int> dev_pin {0};
ParamMonitor<int> user_id {0};
ParamMonitor<int> mow_count     {0};
ParamMonitor<int> mow_mode      {0};
ParamMonitor<int> cutter_height {0};
ParamMonitor<int> volume        {0};
ParamMonitor<int> music_package {0};
ParamMonitor<int> rain_continue_time {0};
ParamMonitor<int> log_switch    {0};
ParamMonitor<int> indoor_switch {0};
ParamMonitor<int> anti_loss_switch  {0};
ParamMonitor<int> rain_switch       {0};
PoseInfo anti_loss_pose {0, 0, 0, 0, 0};
FwVersion fw_version {"", 0, 0, 0};

#if IOT_PLATFORM == AWS_IOT
ParamMonitor<std::string> aws_iot_host      {""};
ParamMonitor<int> aws_iot_port      {8883};
ParamMonitor<std::string> aws_cert_path     {""};  //aws_iot 证书路径
ParamMonitor<std::string> aws_key_path      {""};  //aws_iot 密钥路径
ParamMonitor<std::string> aws_ca_path       {""};  //aws_iot CA路径
#endif

static ShmCfg dev_cfg_shm;   //参数配置flash

void init_fw_version(); //获取设备版本信息

void init_config(); //初始化参数配置

void init_machin_info(); //初始化设备信息

void changed_user_id(int user_id);

void changed_pin(int pin);

void changed_aws_iot_host(std::string host);

void changed_volume(int value);

void changed_mow_count(int value);

void changed_mow_mode(int value);

void changed_cutter_height(int value);

void changed_rain_switch(int value);

void changed_rain_end_continue_mow_time(int value);

void changed_music_package(int value);

void on_init()
{
    init_fw_version();
    init_config();
    init_machin_info();

    dev_pin.RegisterChangedCallback([](int pin) { changed_pin(pin); });
    user_id.RegisterChangedCallback([](int user_id) { changed_user_id(user_id); });
#if IOT_PLATFORM == AWS_IOT
    aws_iot_host.RegisterChangedCallback([](std::string host) { changed_aws_iot_host(host); });
#endif
    volume.RegisterChangedCallback([](int value) { changed_volume(value); });
    mow_count.RegisterChangedCallback([](int value) { changed_mow_count(value); });
    mow_mode.RegisterChangedCallback([](int value) { changed_mow_mode(value); });
    cutter_height.RegisterChangedCallback([](int value) { changed_cutter_height(value); });
    rain_switch.RegisterChangedCallback([](int value) { changed_rain_switch(value); });
    rain_continue_time.RegisterChangedCallback([](int value) { changed_rain_end_continue_mow_time(value); });
    music_package.RegisterChangedCallback([](int value) { changed_music_package(value); });
}

void get_all_status(nlohmann::json& root_json) 
{
    mow_count.reset();
    mow_mode.reset();
    cutter_height.reset();
    volume.reset();
    music_package.reset();
    rain_continue_time.reset();
    log_switch.reset();
    indoor_switch.reset();
    anti_loss_switch.reset();
    rain_switch.reset();
    
    root_json.merge_patch({
        {"mow_count", mow_count()},
        {"mow_mode", mow_mode()},
        {"cutter_height", cutter_height()},
        {"volume", volume()},
        {"music_package", music_package()},
        {"rain_continue_time", rain_continue_time()},
        {"log_switch", log_switch()},
        {"indoor_switch", indoor_switch()},
        {"anti_loss_switch", anti_loss_switch()},
        {"rain_switch", rain_switch()},
    });

    nlohmann::json fw_version_json = fw_version;
    root_json.merge_patch({{"fw_version", fw_version_json}});

    if(anti_loss_switch() == 1){
        root_json.merge_patch({ {"anti_loss_pose", anti_loss_pose} });
    }
}

void get_changed_status(nlohmann::json& root_json) 
{
    if(mow_count){
        mow_count.reset();
        root_json.merge_patch({ {"mow_count", mow_count()} });
    }
    if(mow_mode){
        mow_mode.reset();
        root_json.merge_patch({ {"mow_mode", mow_mode()} });
    }
    if(cutter_height){
        cutter_height.reset();
        root_json.merge_patch({ {"cutter_height", cutter_height()} });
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

    if(anti_loss_switch() == 1){
        root_json.merge_patch({ {"anti_loss_pose", anti_loss_pose} });
    }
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
    fw_version.rtk_base = rtk_base.version;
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
    user_id.reset(DevShmObj::dev_cfg_shm.GetInt("user_id", -1));
    dev_pin.reset(DevShmObj::dev_cfg_shm.GetInt("pin_code", 0));
}

void init_machin_info()
{
    std::string machin_file = MACHIN_INFO_FILE;
    try{
        nlohmann::json root_json;
        std::ifstream jfile(machin_file.c_str());
        jfile >> root_json;
        jfile.close();
        std::cout << root_json.dump(4) << std::endl;
        std::string str_dev_sn = root_json["sn"].get<std::string>();
        dev_sn = str_dev_sn;
#if IOT_PLATFORM == AWS_IOT
        std::string str_aws_iot_host = root_json["aws_iot_host"].get<std::string>();
        std::string str_aws_port = root_json["aws_iot_port"].get<std::string>();
        std::string str_aws_cert_path = FileUtils::GetCurAppPath() + root_json["aws_iot_cert_file"].get<std::string>();
        std::string str_aws_key_path = FileUtils::GetCurAppPath() + root_json["aws_iot_key_file"].get<std::string>();
        std::string str_aws_ca_path = FileUtils::GetCurAppPath() + root_json["aws_iot_ca_file"].get<std::string>();

        aws_iot_host.reset(str_aws_iot_host);
        aws_iot_port.reset(std::stoi(str_aws_port));
        aws_cert_path.reset(str_aws_cert_path);
        aws_key_path.reset(str_aws_key_path);
        aws_ca_path.reset(str_aws_ca_path);
#endif
    }
    catch (nlohmann::json::parse_error& e){
        std::cout << "parse aws param error: " << e.what() << std::endl;
    }
}

void changed_user_id(int user_id)
{
    // 写入配置文件
    DevShmObj::dev_cfg_shm.SetInt("user_id", user_id);
}

void changed_pin(int pin)
{
    // 写入配置文件
    DevShmObj::dev_cfg_shm.SetInt("pin_code", pin);
}

void changed_aws_iot_host(std::string host)
{
    std::string machin_file = MACHIN_INFO_FILE;
    try{
        nlohmann::json root_json;
        std::ifstream jfile(machin_file.c_str());
        jfile >> root_json;
        jfile.close();

        root_json["aws_iot_host"] = host;
        std::ofstream o_file(machin_file.c_str());
        o_file << root_json.dump(4);
        o_file.close();
    }
    catch (nlohmann::json::parse_error& e){
        std::cout << "parse aws param error: " << e.what() << std::endl;
    }
}

void changed_volume(int value)
{
    DevShmObj::dev_cfg_shm.SetInt("volume", value);
}

void changed_mow_count(int value)
{
    DevShmObj::dev_cfg_shm.SetInt("mow_count", value);
}

void changed_mow_mode(int value)
{
    DevShmObj::dev_cfg_shm.SetInt("mow_mode", value);
}

void changed_cutter_height(int value)
{
    DevShmObj::dev_cfg_shm.SetInt("cutter_height", value);
}

void changed_rain_switch(int value)
{
    DevShmObj::dev_cfg_shm.SetInt("rain_switch", value);
}

void changed_rain_end_continue_mow_time(int value)
{
    DevShmObj::dev_cfg_shm.SetInt("rain_end_continue_mow_time", value);
}

void changed_music_package(int value)
{
    DevShmObj::dev_cfg_shm.SetInt("music_package", value);
}

}