#include "dev_data_status.h"

namespace DevDataStatus
{

ParamMonitor<int> map_time  {0};
ParamMonitor<int> path_time {0};
ParamMonitor<int> elec      {0};
ParamMonitor<std::string> curpath {""};
ParamMonitor<int> err_code  {0};
ParamMonitor<int> event_code {0};
bool need_send_his_path {false};

void on_init()
{
    
}

void get_all_status(nlohmann::json& root_json) 
{
    map_time.reset();
    path_time.reset();
    elec.reset();
    curpath.reset();
    err_code.reset();
    event_code.reset();

    root_json.merge_patch({
        {"map_time", map_time()},
        {"path_time", path_time()},
        {"elec", elec()},
        {"curpath", curpath()},
        {"err_code", err_code()},
        {"event_code", event_code()}
    });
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
    if(elec){
        elec.reset();
        root_json.merge_patch({ {"elec", elec()}});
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
}

}