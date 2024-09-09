#include "file_param_info.h"
#include "dev_shm.h"
#include "default_config.h"
#include "date_time.h"
#include "path_util.h"
#include "shm_navi_map.h"

namespace fs = std::filesystem;

namespace FileParamInfo
{

ParamMonitor<std::string> map_time      {""};
ParamMonitor<std::string> path_time     {""};
ParamMonitor<std::string> forbid_time   {""};
ParamMonitor<std::string> record_file_name  {""};

std::string cur_record_time {""};
bool is_mapping     {false};
uint64_t path_id {0};

ParamMonitor<std::string> cur_used_map_id     {""};
ParamMonitor<std::string> has_uploaded_map_id {""};

ParamMonitor<std::string> cur_used_path_id        {""};
ParamMonitor<std::string> has_uploaded_path_id    {""};

ParamMonitor<std::string> cur_used_forbid_id       {""};    
ParamMonitor<std::string> has_uploaded_forbid_id    {""};

void changed_used_map_id_cb(std::string value);
void changed_upload_map_id_cb(std::string value);

void changed_used_path_id_cb(std::string value);
void changed_upload_path_id_cb(std::string value);

void changed_used_forbid_id_cb(std::string value);
void changed_upload_forbid_id_cb(std::string value); 

void on_init()
{
    cur_used_map_id.reset(      DevShmObj::dev_cfg_shm.GetString("used_map_id", ""));
    has_uploaded_map_id.reset(  DevShmObj::dev_cfg_shm.GetString("uploaded_map_id", ""));

    cur_used_path_id .reset(    DevShmObj::dev_cfg_shm.GetString("used_path_id", ""));
    has_uploaded_path_id.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_path_id", ""));

    cur_used_forbid_id.reset(    DevShmObj::dev_cfg_shm.GetString("used_forbid_id", ""));
    has_uploaded_forbid_id.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_forbid_id", ""));

    cur_used_map_id.RegisterChangedCallback( [](std::string value) { changed_used_map_id_cb(value); });
    has_uploaded_map_id.RegisterChangedCallback( [](std::string value) { changed_upload_map_id_cb(value); });

    cur_used_path_id.RegisterChangedCallback( [](std::string value) { changed_used_path_id_cb(value); });
    has_uploaded_path_id.RegisterChangedCallback( [](std::string value) { changed_upload_path_id_cb(value); });

    cur_used_forbid_id.RegisterChangedCallback( [](std::string value) { changed_used_forbid_id_cb(value); });
    has_uploaded_forbid_id.RegisterChangedCallback( [](std::string value) { changed_upload_forbid_id_cb(value); });

    // map_time 
    std::string map_id = std::to_string(SHM_NAVIMAP->GetRemoteMapId());
    if(cur_used_map_id() == has_uploaded_map_id() && (!cur_used_map_id().empty())){
        map_id = cur_used_map_id();
    }
    map_time.reset(map_id);
    
    if(cur_used_path_id() == has_uploaded_path_id() && (!cur_used_path_id().empty())){
        path_time.reset(cur_used_path_id());
    }else{
        path_time.reset("");
    }

    if(cur_used_forbid_id() == has_uploaded_forbid_id() && (!cur_used_forbid_id().empty())){
        forbid_time.reset(cur_used_forbid_id());
    }else{
        forbid_time.reset("");
    }
}

void get_all_status(nlohmann::json& root_json)
{
    root_json.merge_patch({
        {"map_time", map_time()},
        {"path_time", path_time()},
        {"forbid_time", forbid_time()},
        {"record_file_name", record_file_name()},
    });
}

void get_changed_status(nlohmann::json& root_json)
{
    if(map_time){
        map_time.reset();
        root_json.merge_patch({ {"map_time", map_time()} });
    }

    if(path_time){
        path_time.reset();
        root_json.merge_patch({ {"path_time", path_time()} });
    }

    if(forbid_time){
        forbid_time.reset();
        root_json.merge_patch({ {"forbid_time", forbid_time()} });
    }

    if(record_file_name){
        record_file_name.reset();
        root_json.merge_patch({ {"record_file_name", record_file_name()} });
    }
}

void changed_used_map_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("used_map_id", value.c_str());
}

void changed_upload_map_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("uploaded_map_id", value.c_str());
}

void changed_used_path_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("used_path_id", value.c_str());
}

void changed_upload_path_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("uploaded_path_id", value.c_str());
}

void changed_used_forbid_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("used_forbid_id", value.c_str());
}

void changed_upload_forbid_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("uploaded_forbid_id", value.c_str());
}

}