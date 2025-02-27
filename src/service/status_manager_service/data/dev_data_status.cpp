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

ParamMonitor<int> rtk_move_sta(-1); // rtk移动状态。1表示被移动 0表示未被移动
ParamMonitor<int> anti_loss_radius(0);

void update_battery(nlohmann::json& root_json); //更新电池数据

void get_anti_loss_pose(nlohmann::json& root_json); //更新防丢位姿

void change_anti_loss_pose()
{
    if(anti_loss_pose_change()){
        anti_loss_pose_change = false;
    }else{
        anti_loss_pose_change = true;
    }
    anti_loss_radius.reset(DevShmObj::dev_cfg_shm.GetInt("anti_loss_radius", 0));
}

void set_rtk_move_sta(int value)
{
    rtk_move_sta = value;
}
void set_anti_loss_radius(int value)
{
    anti_loss_radius = value;
    DevShmObj::dev_cfg_shm.SetInt("anti_loss_radius", value);
}
void on_init()
{
    ModBatteryFb bat;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
    elec = bat.real_battery_level;

    anti_loss_radius.reset(DevShmObj::dev_cfg_shm.GetInt("anti_loss_radius", 0));
    rtk_move_sta.reset(DevShmObj::dev_cfg_shm.GetInt("is_rtk_move", 0));
}

void get_all_status(nlohmann::json& root_json) 
{
    root_json.merge_patch({
        {"elec", elec},
        {"err_code", err_code()},
        {"event_code", event_code()},
        {"elec", elec}
    });

    try{
        nlohmann::json active_area_json = nlohmann::json::parse(active_area());
        root_json.merge_patch({ {"active_area", active_area_json} });
    }catch(nlohmann::json::exception& e){
        root_json["active_area"]["id"] = nlohmann::json::array();
    }
    get_anti_loss_pose(root_json);
    if(anti_loss_radius){
        anti_loss_radius.reset();
        root_json.merge_patch({ {"anti_loss_radius", anti_loss_radius()}});
    }

    nlohmann::json rtk_move_sta_json;
    rtk_move_sta_json["value"] = rtk_move_sta();
    rtk_move_sta_json["time"] = GetSystemTickSec();
    root_json.merge_patch({ {"rtk_move_sta", rtk_move_sta_json} });
}

void get_changed_status(nlohmann::json& root_json) 
{
    if(err_code){
        err_code.reset();
        root_json.merge_patch({ {"err_code", err_code()}});
    }
    if(event_code){
        event_code.reset();
        root_json.merge_patch({ {"event_code", event_code()}});
    }

    if(active_area){
        active_area.reset();
        try{
            nlohmann::json active_area_json = nlohmann::json::parse(active_area());
            root_json.merge_patch({ {"active_area", active_area_json} });
        }catch(nlohmann::json::exception& e){
            root_json["active_area"]["id"] = nlohmann::json::array();
        }
    }
    update_battery(root_json);
    get_anti_loss_pose(root_json);

    if(anti_loss_radius){
        anti_loss_radius.reset();
        root_json.merge_patch({ {"anti_loss_radius", anti_loss_radius()}});
    }

    if(rtk_move_sta){
        rtk_move_sta.reset();
        nlohmann::json rtk_move_sta_json;
        rtk_move_sta_json["value"] = rtk_move_sta();
        rtk_move_sta_json["time"] = GetSystemTickSec();
        root_json.merge_patch({ {"rtk_move_sta", rtk_move_sta_json} });
    }
}


void update_battery(nlohmann::json& root_json)
{
    ModBatteryFb bat;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
    if (bat.real_battery_level != elec) {
        elec = bat.real_battery_level;
        root_json.merge_patch({ {"elec", elec}});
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