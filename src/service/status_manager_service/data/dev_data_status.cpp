#include "dev_data_status.h"
#include "date_time.h"
#include "data_protocol.h"
#include "dev_shm.h"
#include "path_util.h"

namespace DevDataStatus
{

ParamMonitor<int> map_time  {0};
ParamMonitor<int> path_time {0};
ParamMonitor<int> forbid_time {0};
int elec      {0};
ParamMonitor<std::string> curpath {""};
ParamMonitor<int> err_code  {0};
ParamMonitor<int> event_code {0};

bool need_send_cur_path {false};
bool need_send_area {false};
bool need_send_mow_report {false};
std::string mow_report_time {""};

int32_t last_send_path_time = GetCurrentTickMs();

void UploadCurPath(nlohmann::json& root_json); //更新当前路径

void UploadBattery(nlohmann::json& root_json); //更新电池数据

void GetCurArea(nlohmann::json& root_json); //更新当前区域

void on_init()
{
    
}

void get_all_status(nlohmann::json& root_json) 
{
    root_json.merge_patch({
        {"map_time", map_time()},
        {"path_time", path_time()},
        {"forbid_time", forbid_time()},
        {"elec", elec},
        {"curpath", curpath()},
        {"err_code", err_code()},
        {"event_code", event_code()}
    });

    GetCurArea(root_json);
    UploadCurPath(root_json);
}

void get_changed_status(nlohmann::json& root_json) 
{
    if(map_time){
        map_time.reset();
        root_json.merge_patch({ {"map_time", map_time()}});
    }
    if(path_time){
        path_time.reset();
        root_json.merge_patch({ {"path_time", path_time()}});
    }
    if(forbid_time){
        forbid_time.reset();
        root_json.merge_patch({ {"forbid_time", forbid_time()}});
    }
    if(curpath){
        curpath.reset();
        root_json.merge_patch({ {"curpath", curpath()}});
    }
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
        GetCurArea(root_json);
    }

    UploadBattery(root_json);
    UploadCurPath(root_json);
}

void UploadCurPath(nlohmann::json& root_json)
{
    if (need_send_cur_path || GetCurrentTickMs() - last_send_path_time > 2000)
    {
        need_send_cur_path = false;
    }
}

void UploadBattery(nlohmann::json& root_json)
{
    ModBatteryFb bat;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_BATTERY_FB, &bat);
    if (bat.real_battery_level != elec) {
        elec = bat.real_battery_level;
        root_json.merge_patch({ {"elec", elec}});
    }
}

void GetCurArea(nlohmann::json& root_json)
{
    nlohmann::json area_json;
    if(PATH_UTIL_OBJ->GetForbidData(area_json)){
        if(area_json.contains("forbid_areas")){
            root_json.merge_patch({ {"area", area_json["forbid_areas"]}});
        }
    }
}

}