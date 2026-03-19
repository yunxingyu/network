#include "file_param_info.h"
#include "dev_shm.h"
#include "default_config.h"
#include "date_time.h"
#include "path_util.h"
#include "cloud_file_service.h"
#include "shm_navi_map.h"

namespace FileParamInfo
{
ParamMonitor<std::string> cur_used_map_id     {""};
ParamMonitor<std::string> has_uploaded_map_id {""};

ParamMonitor<std::string> cur_used_path_id        {""};
ParamMonitor<std::string> has_uploaded_path_id    {""};

ParamMonitor<std::string> cur_used_area_id       {""};    
ParamMonitor<std::string> has_uploaded_area_id    {""};

ParamMonitor<std::string> cur_used_plan_id          {""};
ParamMonitor<std::string> has_uploaded_plan_id      {""};

ParamMonitor<int> map_state         {0};
ParamMonitor<int> sub_map_state     {0};
ParamMonitor<int> sub_area_state    {0};
ParamMonitor<int> sub_plan_state    {0};
ParamMonitor<bool> map_status_changed {false};
ParamMonitor<bool> need_upload_data_point {false};

ParamMonitor<HistoryPathInfo> history_path_info{HistoryPathInfo{}};
ParamMonitor<int> history_path_info_changed{0};

ParamMonitor<uint64_t> rtk_id           {0};
ParamMonitor<int> rtk_state             {0};

void changed_used_map_id_cb(std::string value);
void changed_upload_map_id_cb(std::string value);

void changed_used_path_id_cb(std::string value);
void changed_upload_path_id_cb(std::string value);

void changed_used_forbid_id_cb(std::string value);
void changed_upload_forbid_id_cb(std::string value);

void changed_used_plan_id_cb(std::string value);
void changed_upload_plan_id_cb(std::string value);

void changed_sub_map_state_cb(int value);
void changed_sub_area_state_cb(int value);
void changed_sub_plan_state_cb(int value);

uint32_t map_area = 0; // 地图大小    

void on_history_path_info_changed() {
    history_path_info_changed = 1;
    LOGD("history_path_info changed, triggering callback");
}

// 辅助函数：根据文件类型计算位位置
int get_file_bit_position(int file_type_bit) {
    if (file_type_bit == MAP_FILE_BIT) {
        return 0;  // 地图文件从第0位开始，占用 bit 0-1
    } else if (file_type_bit == AREA_FILE_BIT) {
        return 2;  // 区域文件从第2位开始，占用 bit 2-3
    } else if (file_type_bit == PLAN_FILE_BIT) {
        return 4;  // 预约文件从第4位开始，占用 bit 4-5
    } else {
        LOGE("Invalid file type: %d", file_type_bit);
        return -1;
    }
}

// 位操作辅助函数实现
void set_file_upload_state(int file_type_bit, int state) {
    int current_state = map_state();
    
    // 根据文件类型计算位位置
    int bit_position = get_file_bit_position(file_type_bit);
    if (bit_position == -1) {
        return;
    }
    
    // 清除对应文件的2位状态
    current_state &= ~(0x3 << bit_position);
    
    // 设置新的状态
    current_state |= (state << bit_position);
    
    map_state.reset(current_state);
    LOGD("set_file_upload_state: file_type=%d, state=%d, bit_position=%d, map_state=0x%x", 
         file_type_bit, state, bit_position, current_state);
}

int get_file_upload_state(int file_type_bit) {
    // 根据文件类型计算位位置
    int bit_position = get_file_bit_position(file_type_bit);
    if (bit_position == -1) {
        return -1;
    }
    
    int state = (map_state() >> bit_position) & 0x3;
    LOGD("get_file_upload_state: file_type=%d, bit_position=%d, state=%d", file_type_bit, bit_position, state);
    return state;
}

bool is_file_uploading(int file_type_bit) {
    int state = get_file_upload_state(file_type_bit);
    return (state == UPLOAD_IN_PROGRESS);
}

bool is_file_upload_success(int file_type_bit) {
    int state = get_file_upload_state(file_type_bit);
    return (state == UPLOAD_SUCCESS);
}

void on_init() {
    get_map_area();
    cur_used_map_id.reset(      DevShmObj::dev_cfg_shm.GetString("used_map_id", ""));
    has_uploaded_map_id.reset(  DevShmObj::dev_cfg_shm.GetString("uploaded_map_id", ""));

    cur_used_path_id .reset(    DevShmObj::dev_cfg_shm.GetString("used_path_id", ""));
    has_uploaded_path_id.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_path_id", ""));

    cur_used_area_id.reset(    DevShmObj::dev_cfg_shm.GetString("used_area_id", ""));
    has_uploaded_area_id.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_area_id", ""));

    cur_used_plan_id.reset(    DevShmObj::dev_cfg_shm.GetString("used_plan_id", ""));
    has_uploaded_plan_id.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_plan_id", ""));

    LOGD("on_init cur_used_map_id: %s, has_uploaded_map_id: %s, cur_used_path_id: %s, has_uploaded_path_id: %s, cur_used_area_id: %s, has_uploaded_area_id: %s, cur_used_plan_id: %s, has_uploaded_plan_id: %s", 
         cur_used_map_id().c_str(), has_uploaded_map_id().c_str(), cur_used_path_id().c_str(), has_uploaded_path_id().c_str(), cur_used_area_id().c_str(), has_uploaded_area_id().c_str(), cur_used_plan_id().c_str(), has_uploaded_plan_id().c_str());

    cur_used_map_id.RegisterChangedCallback( [](std::string value) { changed_used_map_id_cb(value); });
    has_uploaded_map_id.RegisterChangedCallback( [](std::string value) { changed_upload_map_id_cb(value); });

    cur_used_path_id.RegisterChangedCallback( [](std::string value) { changed_used_path_id_cb(value); });
    has_uploaded_path_id.RegisterChangedCallback( [](std::string value) { changed_upload_path_id_cb(value); });

    cur_used_area_id.RegisterChangedCallback( [](std::string value) { changed_used_forbid_id_cb(value); });
    has_uploaded_area_id.RegisterChangedCallback( [](std::string value) { changed_upload_forbid_id_cb(value); });

    cur_used_plan_id.RegisterChangedCallback( [](std::string value) { changed_used_plan_id_cb(value); });
    has_uploaded_plan_id.RegisterChangedCallback( [](std::string value) { changed_upload_plan_id_cb(value); });

    sub_map_state.RegisterChangedCallback( [](int value) { changed_sub_map_state_cb(value); });
    sub_area_state.RegisterChangedCallback( [](int value) { changed_sub_area_state_cb(value); });
    sub_plan_state.RegisterChangedCallback( [](int value) { changed_sub_plan_state_cb(value); });
    history_path_info.RegisterChangedCallback( [](HistoryPathInfo value) { on_history_path_info_changed(); });

    if (cur_used_map_id() == has_uploaded_map_id() && (!cur_used_map_id().empty())) {
        // 地图文件上传成功
        sub_map_state = UPLOAD_SUCCESS;
    } else if (cur_used_map_id() != has_uploaded_map_id() && (!cur_used_map_id().empty())) {
        // 地图文件需要上传
        sub_map_state = UPLOAD_IN_PROGRESS;
    } else {
        // 本地无对应文件
        sub_map_state = UPLOAD_NOT_NEEDED;
    }

    if (cur_used_area_id() == has_uploaded_area_id() && (!cur_used_area_id().empty())) {
        // 区域文件上传成功
        sub_area_state = UPLOAD_SUCCESS;
    } else if (cur_used_area_id() != has_uploaded_area_id() && (!cur_used_area_id().empty())) {
        // 区域文件需要上传
        sub_area_state = UPLOAD_IN_PROGRESS;
    } else {
        // 本地无对应文件
        sub_area_state = UPLOAD_NOT_NEEDED;
    }

    if (cur_used_plan_id() == has_uploaded_plan_id() && (!cur_used_plan_id().empty())) {
        // 预约文件上传成功
        sub_plan_state = UPLOAD_SUCCESS;
    } else if (cur_used_plan_id() != has_uploaded_plan_id() && (!cur_used_plan_id().empty())) {
        // 预约文件需要上传
        sub_plan_state = UPLOAD_IN_PROGRESS;
    } else {
        // 本地无对应文件
        sub_plan_state = UPLOAD_NOT_NEEDED;
    }

    LOGD("on_init end, map_state=0x%x, sub_map_state=%d, sub_area_state=%d, sub_plan_state=%d", map_state(), sub_map_state(), sub_area_state(), sub_plan_state());
}

void get_all_status(nlohmann::json& root_json)
{
    {
        int current_map_state = map_state();  // 保存当前状态
        int current_sub_map_state = (current_map_state >> 0) & 0x3;  // 低两位：地图文件状态
        int current_sub_area_state = (current_map_state >> 2) & 0x3;  // 第2-3位：区域文件状态
        int current_sub_plan_state = (current_map_state >> 4) & 0x3;  // 第4-5位：预约文件状态
        nlohmann::json json_temp;
        get_map_area();
        
        // 处理区域文件状态
        if (current_sub_area_state == UPLOAD_NOT_NEEDED) {
            // 本地无对应文件
            json_temp["area_id"] = "";
        } else if (current_sub_area_state == UPLOAD_IN_PROGRESS) {
            // 本地有对应文件，正在上传
            // TODO:地图逻辑调整，上传文件时同时更新map_id，app收到这个与云端比较，不一致的话会蓝牙申请地图
            json_temp["area_id"] = cur_used_area_id();
        } else if (current_sub_area_state == UPLOAD_SUCCESS) {
            // 本地有对应文件，上传成功
            json_temp["area_id"] = cur_used_area_id();
        }

        // 处理预约文件状态
        if (current_sub_plan_state == UPLOAD_NOT_NEEDED) {
            // 本地无对应文件
            json_temp["plan_id"] = "";
        } else if (current_sub_plan_state == UPLOAD_IN_PROGRESS) {
            // 本地有对应文件，正在上传
            json_temp["plan_id"] = cur_used_plan_id();
        } else if (current_sub_plan_state == UPLOAD_SUCCESS) {
            // 本地有对应文件，上传成功
            json_temp["plan_id"] = cur_used_plan_id();
        }
        
        // 处理地图文件状态
        if (current_sub_map_state == UPLOAD_NOT_NEEDED) {
            // 本地无对应文件
            json_temp["map_id"] = "";
            LOGW("get_changed_status map_id = 0, map_area = 0, state = %d, time = %llu", current_map_state, GetSystemTickMs());
        } else if (current_sub_map_state == UPLOAD_IN_PROGRESS) {
            // 本地有对应文件，正在上传
            json_temp["map_id"] = cur_used_map_id();
            LOGW("get_changed_status map_id:%s", cur_used_map_id().c_str());
        } else if (current_sub_map_state == UPLOAD_SUCCESS) {
            // 本地有对应文件，上传成功
            json_temp["map_id"] = cur_used_map_id();
            LOGW("get_changed_status map_id:%s", cur_used_map_id().c_str());
        }

        json_temp["map_area"] = map_area;
        json_temp["state"] = current_map_state;
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({{"map", json_temp}});
    }

    {
        nlohmann::json history_path_info_json = history_path_info();
        history_path_info_json["time"] = GetSystemTickMs();
        root_json.merge_patch({{"history_path_info", history_path_info_json}});
    }

    {
        nlohmann::json json_temp;
        json_temp["rtk_id"] = rtk_id();
        json_temp["state"] = rtk_state();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({{"rtk_base", json_temp}});
    }
}

void get_changed_status(nlohmann::json& root_json)
{
    if (sub_map_state || sub_area_state || map_state || cur_used_area_id || cur_used_map_id || 
        sub_plan_state || cur_used_plan_id || map_status_changed) {
        int current_map_state = map_state();  // 保存当前状态
        int current_sub_map_state = (current_map_state >> 0) & 0x3;  // 低两位：地图文件状态
        int current_sub_area_state = (current_map_state >> 2) & 0x3;  // 第2-3位：区域文件状态
        int current_sub_plan_state = (current_map_state >> 4) & 0x3;  // 第4-5位：预约文件状态
        
        map_state.reset();
        sub_map_state.reset();
        sub_area_state.reset();
        cur_used_area_id.reset();
        cur_used_map_id.reset();
        sub_plan_state.reset();
        cur_used_plan_id.reset();
        map_status_changed.reset(false);
        nlohmann::json json_temp;
        get_map_area();
        
        // 处理区域文件状态
        if (current_sub_area_state == UPLOAD_NOT_NEEDED) {
            // 本地无对应文件
            json_temp["area_id"] = "";
        } else if (current_sub_area_state == UPLOAD_IN_PROGRESS) {
            // 本地有对应文件，正在上传
            // TODO:地图逻辑调整，上传文件时同时更新map_id，app收到这个与云端比较，不一致的话会蓝牙申请地图
            json_temp["area_id"] = cur_used_area_id();
        } else if (current_sub_area_state == UPLOAD_SUCCESS) {
            // 本地有对应文件，上传成功
            json_temp["area_id"] = cur_used_area_id();
        }

        // 处理预约文件状态
        if (current_sub_plan_state == UPLOAD_NOT_NEEDED) {
            // 本地无对应文件
            json_temp["plan_id"] = "";
        } else if (current_sub_plan_state == UPLOAD_IN_PROGRESS) {
            // 本地有对应文件，正在上传
            json_temp["plan_id"] = cur_used_plan_id();
        } else if (current_sub_plan_state == UPLOAD_SUCCESS) {
            // 本地有对应文件，上传成功
            json_temp["plan_id"] = cur_used_plan_id();
        }

        // 处理地图文件状态
        if (current_sub_map_state == UPLOAD_NOT_NEEDED) {
            // 本地无对应文件
            json_temp["map_id"] = "";
            LOGW("get_changed_status map_id = 0, map_area = 0, state = %d, time = %llu", current_map_state, GetSystemTickMs());
        } else if (current_sub_map_state == UPLOAD_IN_PROGRESS) {
            // 本地有对应文件，正在上传
            json_temp["map_id"] = cur_used_map_id();
            LOGW("get_changed_status map_id:%s", cur_used_map_id().c_str());
        } else if (current_sub_map_state == UPLOAD_SUCCESS) {
            // 本地有对应文件，上传成功
            json_temp["map_id"] = cur_used_map_id();
            LOGW("get_changed_status map_id:%s", cur_used_map_id().c_str());
        }

        json_temp["map_area"] = map_area;
        json_temp["state"] = current_map_state;
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({{"map", json_temp}});
    }

    if (history_path_info_changed) {
        history_path_info_changed.reset(0);
        nlohmann::json history_path_info_json = history_path_info();
        history_path_info_json["time"] = GetSystemTickMs();
        root_json.merge_patch({{"history_path_info", history_path_info_json}});
    }

    if (rtk_id || rtk_state) {
        rtk_id.reset();
        rtk_state.reset();
        nlohmann::json json_temp;
        json_temp["rtk_id"] = rtk_id();
        json_temp["state"] = rtk_state();
        json_temp["time"] = GetSystemTickMs();
        root_json.merge_patch({{"rtk_base", json_temp}});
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

void changed_used_plan_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("used_plan_id", value.c_str());
}

void changed_upload_plan_id_cb(std::string value)
{
    DevShmObj::dev_cfg_shm.SetString("uploaded_plan_id", value.c_str());
}

void get_map_area() {
    uint32_t area;
    if (PathUtil::Instance()->GetRemoteMapArea(area)) {
        map_area = area;
        LOGD("GetRemoteMapArea map_area = %d ...", map_area);
    } else {
        LOGE("GetRemoteMapArea failed ...");
    }
}

void changed_sub_map_state_cb(int value) {
    LOGD("set sub_map_state = %d", value);
    set_file_upload_state(MAP_FILE_BIT, value);
}

void changed_sub_area_state_cb(int value) {
    LOGD("set sub_area_state = %d", value);
    set_file_upload_state(AREA_FILE_BIT, value);
}

void changed_sub_plan_state_cb(int value) {
    LOGD("set sub_plan_state = %d", value);
    set_file_upload_state(PLAN_FILE_BIT, value);
}

}
