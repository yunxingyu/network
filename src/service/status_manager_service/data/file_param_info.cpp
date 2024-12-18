#include "file_param_info.h"
#include "dev_shm.h"
#include "default_config.h"
#include "date_time.h"
#include "path_util.h"
#include "cloud_file_service.h"

namespace FileParamInfo
{

ParamMonitor<std::string> map_time      {""};
ParamMonitor<std::string> path_time     {""};
ParamMonitor<std::string> area_time   {""};

bool is_mapping     {false};
uint64_t path_id {0};

ParamMonitor<std::string> cur_used_map_id     {""};
ParamMonitor<std::string> has_uploaded_map_id {""};

ParamMonitor<std::string> cur_used_path_id        {""};
ParamMonitor<std::string> has_uploaded_path_id    {""};

ParamMonitor<std::string> cur_used_area_id       {""};    
ParamMonitor<std::string> has_uploaded_area_id    {""};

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

    LOGD("cur_used_map_id: %s, has_uploaded_map_id: %s", cur_used_map_id().c_str(), has_uploaded_map_id().c_str());

    cur_used_path_id .reset(    DevShmObj::dev_cfg_shm.GetString("used_path_id", ""));
    has_uploaded_path_id.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_path_id", ""));

    cur_used_area_id.reset(    DevShmObj::dev_cfg_shm.GetString("used_area_id", ""));
    has_uploaded_area_id.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_area_id", ""));

    cur_used_map_id.RegisterChangedCallback( [](std::string value) { changed_used_map_id_cb(value); });
    has_uploaded_map_id.RegisterChangedCallback( [](std::string value) { changed_upload_map_id_cb(value); });

    cur_used_path_id.RegisterChangedCallback( [](std::string value) { changed_used_path_id_cb(value); });
    has_uploaded_path_id.RegisterChangedCallback( [](std::string value) { changed_upload_path_id_cb(value); });

    cur_used_area_id.RegisterChangedCallback( [](std::string value) { changed_used_forbid_id_cb(value); });
    has_uploaded_area_id.RegisterChangedCallback( [](std::string value) { changed_upload_forbid_id_cb(value); });

    // map_time 
    if(cur_used_map_id() == has_uploaded_map_id() && (!cur_used_map_id().empty())){
        map_time.reset(cur_used_map_id());
    }else{
        map_time.reset("");
    }
    
    if(cur_used_path_id() == has_uploaded_path_id() && (!cur_used_path_id().empty())){
        path_time.reset(cur_used_path_id());
    }else{
        path_time.reset("");
    }

    if(cur_used_area_id() == has_uploaded_area_id() && (!cur_used_area_id().empty())){
        area_time.reset(cur_used_area_id());
    }else{
        area_time.reset("");
    }

    LOGD("file_param_info.cpp init end");
}

void get_all_status(nlohmann::json& root_json)
{
    root_json.merge_patch({
        {"map_time", map_time()},
        {"path_time", path_time()},
        {"area_time", area_time()},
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

    if(area_time){
        area_time.reset();
        root_json.merge_patch({ {"area_time", area_time()} });
    }
}

void changed_used_map_id_cb(std::string value)
{
    LOGD("set used_map_id = %s", value.c_str());
    DevShmObj::dev_cfg_shm.SetString("used_map_id", value.c_str());
}

void changed_upload_map_id_cb(std::string value)
{
    LOGD("set uploaded_map_id = %s", value.c_str());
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
    DevShmObj::dev_cfg_shm.SetString("used_area_id", value.c_str());
}

void changed_upload_forbid_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("uploaded_area_id", value.c_str());
}

}