#include "map_status.h"
#include "path_util.h"
#include "date_time.h"
#include "ld_log.h"
#include <cstring>
#include "file_param_info.h"
#include "dev_shm.h"
#include "default_config.h"


namespace MapStatus {

ParamMonitor<MappingTask> current_mapping_task  {MappingTask()};    // 当前建图任务
ParamMonitor<int> mapping_task_changed          {0};                // 建图任务变化标志
void changed_mapping_task_cb(MappingTask value);

ParamMonitor<MultiMapsInfo> multi_maps_info             {MultiMapsInfo()};
ParamMonitor<std::string> cur_used_multi_map_md5        {""};
ParamMonitor<std::string> has_uploaded_multi_map_md5    {""};
ParamMonitor<int> sub_multi_map_state                   {0};
void changed_used_multi_map_md5_cb(std::string value);
void changed_upload_multi_map_md5_cb(std::string value);
void changed_sub_multi_map_state_cb(int value);
std::string multi_maps_info_file_path     {""};
std::string multi_maps_info_file_name     {""};
ParamMonitor<int> multi_maps_changed      {0};

void on_init() {
    current_mapping_task.RegisterChangedCallback([](MappingTask value) { changed_mapping_task_cb(value); });
    cur_used_multi_map_md5.reset(    DevShmObj::dev_cfg_shm.GetString("used_multi_map_md5", ""));
    has_uploaded_multi_map_md5.reset( DevShmObj::dev_cfg_shm.GetString("uploaded_multi_map_md5", ""));
    cur_used_multi_map_md5.RegisterChangedCallback( [](std::string value) { changed_used_multi_map_md5_cb(value); });
    has_uploaded_multi_map_md5.RegisterChangedCallback( [](std::string value) { changed_upload_multi_map_md5_cb(value); });
    sub_multi_map_state.RegisterChangedCallback( [](int value) { changed_sub_multi_map_state_cb(value); });

    if (cur_used_multi_map_md5() == has_uploaded_multi_map_md5() && (!cur_used_multi_map_md5().empty())) {
        // 多地图文件上传成功
        sub_multi_map_state = UPLOAD_SUCCESS;
    } else if (cur_used_multi_map_md5() != has_uploaded_multi_map_md5() && (!cur_used_multi_map_md5().empty())) {
        // 多地图文件需要上传
        sub_multi_map_state = UPLOAD_IN_PROGRESS;
    } else {
        // 本地无对应文件
        sub_multi_map_state = UPLOAD_NOT_NEEDED;
    }
    nlohmann::json root_json;
    try {
        std::ifstream area_file(MULTI_MAP_LIST_INFO);
        area_file >> root_json;
        area_file.close();
    } catch (nlohmann::json::parse_error &e) {
        LOGE("parse get remote forbid data error");
        root_json = {{"map_list", nlohmann::json::array()}};
    }
    multi_maps_info = root_json;

    LOGD("MapStatus::on_init completed");
}

void get_all_status(nlohmann::json& root_json) {
    bool is_acc_aviable = true;
    if (PATH_UTIL_OBJ->GetIfAccAvailable(is_acc_aviable)) {
        if (current_mapping_task().mapping_map_acc_sta != is_acc_aviable) {
            LOGI("last_acc_flag[%d], cur_acc_flag[%d]", current_mapping_task().mapping_map_acc_sta, is_acc_aviable);
            current_mapping_task().mapping_map_acc_sta = is_acc_aviable;
        }
    }
    bool is_bridge_start = false;
    if (PATH_UTIL_OBJ->GetCreateElecBridgeStart(is_bridge_start)) {
        if (current_mapping_task().mapping_bridge_startable != is_bridge_start) {
            LOGI("last_bridge_start_flag[%d], cur_bridge_start_flag[%d]", current_mapping_task().mapping_bridge_startable, is_bridge_start);
            current_mapping_task().mapping_bridge_startable = is_bridge_start;
        }
    }
    bool is_bridge_close = false;
    if (PATH_UTIL_OBJ->GetCreateElecBridgeDone(is_bridge_close)) {
        if (current_mapping_task().mapping_bridge_stopable != is_bridge_close) {
            LOGI("last_bridge_close_flag[%d], cur_bridge_close_flag[%d]", current_mapping_task().mapping_bridge_stopable, is_bridge_close);
            current_mapping_task().mapping_bridge_stopable = is_bridge_close;
        }
    }
    bool is_border_start = false;
    if (PATH_UTIL_OBJ->GetEditBorderStart(is_border_start)) {
        if (current_mapping_task().mapping_border_startable != is_border_start) {
            LOGI("last_border_start_flag[%d], cur_border_start_flag[%d]", current_mapping_task().mapping_border_startable, is_border_start);
            current_mapping_task().mapping_border_startable = is_border_start;
        }
    }
    bool is_border_close = false;
    if (PATH_UTIL_OBJ->GetEditBorderEnd(is_border_close)) {
        if (current_mapping_task().mapping_border_stopable != is_border_close) {
            LOGI("last_border_close_flag[%d], cur_border_close_flag[%d]", current_mapping_task().mapping_border_stopable, is_border_close);
            current_mapping_task().mapping_border_stopable = is_border_close;
        }
    }
    bool is_bridge_in_dump_region = false;
    if (PATH_UTIL_OBJ->GetCloseDumpRegionWarn(is_bridge_in_dump_region)) {
        if (current_mapping_task().mapping_bridge_in_dump_region != is_bridge_in_dump_region) {
            LOGI("last_bridge_in_dump_region_flag[%d], cur_bridge_in_dump_region_flag[%d]", current_mapping_task().mapping_bridge_in_dump_region, is_bridge_in_dump_region);
            current_mapping_task().mapping_bridge_in_dump_region = is_bridge_in_dump_region;
        }
    }
    bool is_dump_highlight = false;
    if (PATH_UTIL_OBJ->GetCanCreateDumpRegion(is_dump_highlight)) {
        if (current_mapping_task().mapping_dump_highlight != is_dump_highlight) {
            LOGI("last_dump_highlight_flag[%d], cur_dump_highlight[%d]", current_mapping_task().mapping_dump_highlight, is_dump_highlight);
            current_mapping_task().mapping_dump_highlight = is_dump_highlight;
        }
    }


    {
        nlohmann::json mapping_task_json;

        // 基本属性（必须）
        mapping_task_json["task_id"] = current_mapping_task().mapping_task_id;
        mapping_task_json["type"] = MappingTypeStr[current_mapping_task().mapping_type];
        mapping_task_json["state"] = MappingSubStateStr[current_mapping_task().mapping_sub_state];
        mapping_task_json["time"] = GetSystemTickMs();

        switch (current_mapping_task().mapping_type) {
        case MS_SUB_TASK::MSST_BUILD_MAP_MANUAL:
        case MS_SUB_TASK::MSST_BUILD_MAP_AUTO:
            mapping_task_json["acc_sta"] = current_mapping_task().mapping_map_acc_sta;
            mapping_task_json["pending"] = current_mapping_task().mapping_map_pending;
            break;
        case MS_SUB_TASK::MSST_BUILD_FORBOD:
            mapping_task_json["pending"] = current_mapping_task().mapping_map_pending;
            break;
        case MS_SUB_TASK::MSST_BUILD_BRIDGE:
            mapping_task_json["startable"] = current_mapping_task().mapping_bridge_startable;
            mapping_task_json["stopable"] = current_mapping_task().mapping_bridge_stopable;
            mapping_task_json["in_dump"] = current_mapping_task().mapping_bridge_in_dump_region;   
            break;
        case MS_SUB_TASK::MSST_BUILD_EDIT_MAP:
            mapping_task_json["startable"] = current_mapping_task().mapping_border_startable;
            mapping_task_json["stopable"] = current_mapping_task().mapping_border_stopable;
            break;
        case MS_SUB_TASK::MSST_BUILD_OUT_DUMP_ZONE:
            mapping_task_json["pending"] = current_mapping_task().mapping_dump_pending;
            mapping_task_json["in_dump"] = current_mapping_task().mapping_bridge_in_dump_region;
            mapping_task_json["dump_highlight"] = current_mapping_task().mapping_dump_highlight;
            break;
        default:
            break;
        }

        root_json.merge_patch({{"mapping_task", mapping_task_json}});
    }

    {
        nlohmann::json multi_maps_json = multi_maps_info();
        multi_maps_json["state"] = sub_multi_map_state();
        multi_maps_json["time"] = GetSystemTickMs();
        root_json.merge_patch({{"multi_maps", multi_maps_json}});
    }
}

void get_changed_status(nlohmann::json& root_json) {
    // 通过ParamMonitor赋值来触发变化检测
    bool is_acc_aviable = true;
    if (PATH_UTIL_OBJ->GetIfAccAvailable(is_acc_aviable)) {
        if (current_mapping_task().mapping_map_acc_sta != is_acc_aviable) {
            LOGI("last_acc_flag[%d], cur_acc_flag[%d]", current_mapping_task().mapping_map_acc_sta, is_acc_aviable);
            MappingTask task = current_mapping_task();
            task.mapping_map_acc_sta = is_acc_aviable;
            current_mapping_task = task;
        }
    }
    bool is_bridge_start = false;
    if (PATH_UTIL_OBJ->GetCreateElecBridgeStart(is_bridge_start)) {
        if (current_mapping_task().mapping_bridge_startable != is_bridge_start) {
            LOGI("last_bridge_start_flag[%d], cur_bridge_start_flag[%d]", current_mapping_task().mapping_bridge_startable, is_bridge_start);
            MappingTask task = current_mapping_task();
            task.mapping_bridge_startable = is_bridge_start;
            current_mapping_task = task;
        }
    }
    bool is_bridge_close = false;
    if (PATH_UTIL_OBJ->GetCreateElecBridgeDone(is_bridge_close)) {
        if (current_mapping_task().mapping_bridge_stopable != is_bridge_close) {
            LOGI("last_bridge_close_flag[%d], cur_bridge_close_flag[%d]", current_mapping_task().mapping_bridge_stopable, is_bridge_close);
            MappingTask task = current_mapping_task();
            task.mapping_bridge_stopable = is_bridge_close;
            current_mapping_task = task;
        }
    }
    bool is_border_start = false;
    if (PATH_UTIL_OBJ->GetEditBorderStart(is_border_start)) {
        if (current_mapping_task().mapping_border_startable != is_border_start) {
            LOGI("last_border_start_flag[%d], cur_border_start_flag[%d]", current_mapping_task().mapping_border_startable, is_border_start);
            MappingTask task = current_mapping_task();
            task.mapping_border_startable = is_border_start;
            current_mapping_task = task;
        }
    }
    bool is_border_close = false;
    if (PATH_UTIL_OBJ->GetEditBorderEnd(is_border_close)) {
        if (current_mapping_task().mapping_border_stopable != is_border_close) {
            LOGI("last_border_close_flag[%d], cur_border_close_flag[%d]", current_mapping_task().mapping_border_stopable, is_border_close);
            MappingTask task = current_mapping_task();
            task.mapping_border_stopable = is_border_close;
            current_mapping_task = task;
        }
    }
    bool is_bridge_in_dump_region = false;
    if (PATH_UTIL_OBJ->GetCloseDumpRegionWarn(is_bridge_in_dump_region)) {
        if (current_mapping_task().mapping_bridge_in_dump_region != is_bridge_in_dump_region) {
            LOGI("last_bridge_in_dump_region_flag[%d], cur_bridge_in_dump_region_flag[%d]", current_mapping_task().mapping_bridge_in_dump_region, is_bridge_in_dump_region);
            MappingTask task = current_mapping_task();
            task.mapping_bridge_in_dump_region = is_bridge_in_dump_region;
            current_mapping_task = task;
        }
    }
    bool is_dump_highlight = false;
    if (PATH_UTIL_OBJ->GetCanCreateDumpRegion(is_dump_highlight)) {
        // LOGD("========== is_dump_highlight[%d]",is_dump_highlight ? 1 : 0);
        if (current_mapping_task().mapping_dump_highlight != is_dump_highlight) {
            LOGI("last_dump_highlight_flag[%d], cur_dump_highlight[%d]", current_mapping_task().mapping_dump_highlight, is_dump_highlight);
            current_mapping_task().mapping_dump_highlight = is_dump_highlight;
            mapping_task_changed = true; // 确保每一次改变都及时上报
        }
    } else {
        LOGE("GetCanCreateDumpRegion failed!!!");
    }

    // LOGD("**********get_changed_status task:%d,pending:%d,task_id:%llu,mapping_task_changed:%d", 
    //     current_mapping_task().mapping_type, current_mapping_task().mapping_map_pending, current_mapping_task().mapping_task_id, mapping_task_changed());

    // 检查建图任务是否有变化
    if (mapping_task_changed) {
        mapping_task_changed.reset(0);
        if (current_mapping_task().mapping_task_id != 0) {
            nlohmann::json mapping_task_json;
            
            // 基本属性（必须）
            mapping_task_json["task_id"] = current_mapping_task().mapping_task_id;
            mapping_task_json["type"] = MappingTypeStr[current_mapping_task().mapping_type];
            mapping_task_json["state"] = MappingSubStateStr[current_mapping_task().mapping_sub_state];

            switch (current_mapping_task().mapping_type)
            {
            case MS_SUB_TASK::MSST_BUILD_MAP_MANUAL:
            case MS_SUB_TASK::MSST_BUILD_MAP_AUTO:
                mapping_task_json["acc_sta"] = current_mapping_task().mapping_map_acc_sta;
                mapping_task_json["pending"] = current_mapping_task().mapping_map_pending;
                break;
            case MS_SUB_TASK::MSST_BUILD_FORBOD:
                mapping_task_json["pending"] = current_mapping_task().mapping_map_pending;
                break;
            case MS_SUB_TASK::MSST_BUILD_BRIDGE:
                mapping_task_json["startable"] = current_mapping_task().mapping_bridge_startable;
                mapping_task_json["stopable"] = current_mapping_task().mapping_bridge_stopable;
                mapping_task_json["in_dump"] = current_mapping_task().mapping_bridge_in_dump_region;
                break;
            case MS_SUB_TASK::MSST_BUILD_EDIT_MAP:
                mapping_task_json["startable"] = current_mapping_task().mapping_border_startable;
                mapping_task_json["stopable"] = current_mapping_task().mapping_border_stopable;
                break;
            case MS_SUB_TASK::MSST_BUILD_OUT_DUMP_ZONE:
                mapping_task_json["pending"] = current_mapping_task().mapping_dump_pending;
                mapping_task_json["in_dump"] = current_mapping_task().mapping_bridge_in_dump_region;
                mapping_task_json["dump_highlight"] = current_mapping_task().mapping_dump_highlight;
                break;
            default:
                LOGE("current_mapping_task().mapping_type[%d] wrong!!!!",current_mapping_task().mapping_type);
                break;
            }
            
            // 时间戳
            mapping_task_json["time"] = GetSystemTickMs();
            
            root_json.merge_patch({{"mapping_task", mapping_task_json}});
        }
    }

    if (sub_multi_map_state || cur_used_multi_map_md5 || has_uploaded_multi_map_md5 || multi_maps_changed) {
        multi_maps_changed.reset(0);
        sub_multi_map_state.reset();
        cur_used_multi_map_md5.reset();
        has_uploaded_multi_map_md5.reset();
        nlohmann::json multi_maps_json = multi_maps_info();
        multi_maps_json["state"] = sub_multi_map_state();
        multi_maps_json["time"] = GetSystemTickMs();
        root_json.merge_patch({{"multi_maps", multi_maps_json}});
    }
}

void changed_mapping_task_cb(MappingTask value) {
    LOGD("changed_mapping_task_cb mapping_type:%d,mapping_map_pending:%d,mapping_task_id:%llu,mapping_sub_state:%d",
        value.mapping_type, value.mapping_map_pending, value.mapping_task_id, value.mapping_sub_state);
    mapping_task_changed = 1;
}

void changed_used_multi_map_md5_cb(std::string value) {
    LOGD("changed_used_multi_map_md5_cb used_multi_map_md5:%s", value.c_str());
    DevShmObj::dev_cfg_shm.SetString("used_multi_map_md5", value.c_str());
    multi_maps_changed = 1;
}

void changed_upload_multi_map_md5_cb(std::string value) {
    LOGD("changed_upload_multi_map_md5_cb uploaded_multi_map_md5:%s", value.c_str());
    DevShmObj::dev_cfg_shm.SetString("uploaded_multi_map_md5", value.c_str());
    multi_maps_changed = 1;
}

void changed_sub_multi_map_state_cb(int value) {
    LOGD("changed_sub_multi_map_state_cb sub_multi_map_state:%d", value);
    multi_maps_changed = 1;
}

}
