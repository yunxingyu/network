#include "dev_param_info.h"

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

void get_fw_version(nlohmann::json& root_json); //获取设备版本信息

void changed_user_id(int user_id);

void changed_pin(int pin);

void on_init()
{
    dev_pin.RegisterChangedCallback([](int pin) { changed_pin(pin); });
    user_id.RegisterChangedCallback([](int user_id) { changed_user_id(user_id); });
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

    get_fw_version(root_json);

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


void get_fw_version(nlohmann::json& root_json)
{
    nlohmann::json file_json;
 
    std::ifstream file("example.json");
     if (!file.is_open()) {
        std::cerr << "无法打开文件" << std::endl;
        return;
    }

    try{
        file_json = nlohmann::json::parse(file);
        file.close();
    }
    catch (nlohmann::json::parse_error& e){
        file.close();
        return;   
    }

    root_json.merge_patch({{"fw_version", file_json}});
}

void changed_user_id(int user_id)
{
    // 写入配置文件
}

void changed_pin(int pin)
{
    // 写入配置文件
}

}