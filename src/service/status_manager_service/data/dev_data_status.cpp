#include "dev_data_status.h"
#include "date_time.h"
#include "data_protocol.h"
#include "dev_shm.h"
#include "path_util.h"
#include "default_config.h"

namespace DevDataStatus
{

int elec      {0};
ParamMonitor<int> err_code  {0};
ParamMonitor<int> event_code {0};
ModAntiLossPose anti_loss_pose {0, {0, 0}};
ParamMonitor<bool> anti_loss_pose_change {false};
ParamMonitor<std::string> active_area {""};

void update_battery(nlohmann::json& root_json); //更新电池数据

void get_anti_loss_pose(nlohmann::json& root_json); //更新防丢位姿

void change_anti_loss_pose()
{
    if(anti_loss_pose_change()){
        anti_loss_pose_change = false;
    }else{
        anti_loss_pose_change = true;
    }
}

void on_init()
{
    ModBatteryFb bat;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
    elec = bat.real_battery_level;
}

void get_all_status(nlohmann::json& root_json) {
    {
        ModBatteryFb bat;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
        elec = bat.real_battery_level;
        nlohmann::json json_temp;
        json_temp["value"] = elec;
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"elec", json_temp}});
    }

    {
        nlohmann::json json_temp;
        json_temp["value"] = event_code();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"event", json_temp} });
    }

    {
        nlohmann::json json_temp;
        json_temp["value"] = err_code();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"error", json_temp} });
    }

    try {
        nlohmann::json active_area_json = nlohmann::json::parse(active_area());
        active_area_json["time"] = GetSystemTickMs();
        root_json.merge_patch({{"active_area", active_area_json}});
    } catch (nlohmann::json::exception &e) {
        root_json["active_area"]["id"] = nlohmann::json::array();
        root_json["active_area"]["time"] = GetSystemTickMs();
    }
    get_anti_loss_pose(root_json);
}

void get_changed_status(nlohmann::json& root_json) {
    if (event_code) {
        event_code.reset();
        nlohmann::json json_temp;
        json_temp["value"] = event_code();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"event", json_temp} });
    }

    if (err_code) {
        err_code.reset();
        nlohmann::json json_temp;
        json_temp["value"] = err_code();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"error", json_temp} });
    }

    if (active_area) {
        active_area.reset();
        try {
            nlohmann::json active_area_json = nlohmann::json::parse(active_area());
            active_area_json["time"] = GetSystemTickMs();
            root_json.merge_patch({{"active_area", active_area_json}});
        } catch (nlohmann::json::exception &e) {
            root_json["active_area"]["id"] = nlohmann::json::array();
            root_json["active_area"]["time"] = GetSystemTickMs();
        }
    }
    update_battery(root_json);
    get_anti_loss_pose(root_json);
}


void update_battery(nlohmann::json& root_json)
{
    ModBatteryFb bat;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
    if (bat.real_battery_level != elec) {
        elec = bat.real_battery_level;
        nlohmann::json json_temp;
        json_temp["value"] = elec;
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({ {"elec", json_temp}});
    }
}

void get_anti_loss_pose(nlohmann::json& root_json)
{
    if(anti_loss_pose_change){
        nlohmann::json anti_loss_pose_json;
        anti_loss_pose_json["pose_type"] = anti_loss_pose.pose_type;
        if (anti_loss_pose.pose_type == 1) {
            anti_loss_pose_json["pose2d"]["x"] = anti_loss_pose.pose[0];
            anti_loss_pose_json["pose2d"]["y"] = anti_loss_pose.pose[1];
        } else if (anti_loss_pose.pose_type == 2) {
            anti_loss_pose_json["posegps"]["lon"] = anti_loss_pose.pose[0];
            anti_loss_pose_json["posegps"]["lat"] = anti_loss_pose.pose[1];
        }
        root_json.merge_patch({ {"anti_loss_pose", anti_loss_pose_json} });
        anti_loss_pose_change.reset();
    }
}


}