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

bool need_send_area {false};

void update_battery(nlohmann::json& root_json); //更新电池数据

void get_map_area(nlohmann::json& root_json); //更新当前区域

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

void get_all_status(nlohmann::json& root_json) 
{
    root_json.merge_patch({
        {"elec", elec},
        {"err_code", err_code()},
        {"event_code", event_code()}
    });

    get_map_area(root_json);
    get_anti_loss_pose(root_json);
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

    if(need_send_area){
        need_send_area = false;
        get_map_area(root_json);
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
        root_json.merge_patch({ {"elec", elec}});
    }
}

void get_map_area(nlohmann::json& root_json)
{
    std::ifstream file(AREA_SETTING);
    std::stringstream buffer;
    buffer << file.rdbuf(); // 读取整个文件内容到buffer
    std::string contents = buffer.str(); // 将读取的内容转换为字符串
    file.close();

    nlohmann::json area_json;
    try{
        area_json = nlohmann::json::parse(contents);
    }catch (nlohmann::json::parse_error& e){
        LOGE("parse get forbid data error: %s", contents.c_str());
    }

    root_json.merge_patch({ {"area", area_json} });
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