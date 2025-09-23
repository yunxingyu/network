#include "map_status.h"
#include "path_util.h"
#include "date_time.h"
#include "ld_log.h"
#include <cstring>

namespace MapStatus {

ParamMonitor<MappingTask> current_mapping_task  {MappingTask()};    // 当前建图任务
ParamMonitor<int> mapping_task_changed          {0};                // 建图任务变化标志
// ParamMonitor<int> mapping_type {0};                                 // 建图类型
// ParamMonitor<int> mapping_sub_state {0};                            // 建图子状态
// ParamMonitor<int> mapping_map_acc_sta {0};                          // 是否ACC
// ParamMonitor<int> mapping_map_pending {0};                          // 路径闭合等待确认
// ParamMonitor<int> mapping_bridge_startable {0};                     // 电子桥是否可开始
// ParamMonitor<int> mapping_bridge_stopable {0};                      // 电子桥是否可停止
// ParamMonitor<int> mapping_border_startable {0};                     // 边界编辑是否可开始
// ParamMonitor<int> mapping_border_stopable {0};                      // 边界编辑是否可停止
// ParamMonitor<uint64_t> mapping_time {0};                            // 时间戳
// ParamMonitor<uint64_t> mapping_task_id {0};                         // 任务ID

// void changed_mapping_task_cb(int value);
void changed_mapping_task_cb(MappingTask value);

void on_init() {
    // 注冊建图任务变化回调
    // mapping_type.RegisterChangedCallback([](int value) { changed_mapping_task_cb(value); });
    // mapping_sub_state.RegisterChangedCallback([](int value) { changed_mapping_task_cb(value); });
    // mapping_map_acc_sta.RegisterChangedCallback([](int value) { changed_mapping_task_cb(value); });
    // mapping_map_pending.RegisterChangedCallback([](int value) { changed_mapping_task_cb(value); });
    // mapping_bridge_startable.RegisterChangedCallback([](int value) { changed_mapping_task_cb(value); });
    // mapping_bridge_stopable.RegisterChangedCallback([](int value) { changed_mapping_task_cb(value); });
    // mapping_task_id.RegisterChangedCallback([](uint64_t value) { changed_mapping_task_cb(value); });
    current_mapping_task.RegisterChangedCallback([](MappingTask value) { changed_mapping_task_cb(value); });
    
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

    {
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
                break;
            case MS_SUB_TASK::MSST_BUILD_EDIT_MAP:
                mapping_task_json["startable"] = current_mapping_task().mapping_border_startable;
                mapping_task_json["stopable"] = current_mapping_task().mapping_border_stopable;
                break;
            case MS_SUB_TASK::MSST_BUILD_OUT_DUMP_ZONE:
                mapping_task_json["pending"] = current_mapping_task().mapping_dump_pending;
                break;
            default:
                break;
            }
            
            // 时间戳
            mapping_task_json["time"] = GetSystemTickMs();
            
            root_json.merge_patch({{"mapping_task", mapping_task_json}});
        } else {
            // 无任务时的默认状态
            nlohmann::json mapping_task_json;
            mapping_task_json["task_id"] = 0;
            mapping_task_json["type"] = "none";
            mapping_task_json["state"] = "none";
            root_json.merge_patch({{"mapping_task", mapping_task_json}});
        }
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
                break;
            case MS_SUB_TASK::MSST_BUILD_EDIT_MAP:
                mapping_task_json["startable"] = current_mapping_task().mapping_border_startable;
                mapping_task_json["stopable"] = current_mapping_task().mapping_border_stopable;
                break;
            case MS_SUB_TASK::MSST_BUILD_OUT_DUMP_ZONE:
                mapping_task_json["pending"] = current_mapping_task().mapping_dump_pending;
                break;
            default:
                break;
            }
            
            // 时间戳
            mapping_task_json["time"] = GetSystemTickMs();
            
            root_json.merge_patch({{"mapping_task", mapping_task_json}});
        } else {
            // 无任务时的默认状态
            nlohmann::json mapping_task_json;
            mapping_task_json["task_id"] = 0;
            mapping_task_json["type"] = "none";
            mapping_task_json["state"] = "none";
            root_json.merge_patch({{"mapping_task", mapping_task_json}});
        }
    }
}

void changed_mapping_task_cb(MappingTask value) {
    LOGD("changed_mapping_task_cb mapping_type:%d,mapping_map_pending:%d,mapping_task_id:%llu,mapping_sub_state:%d",
        value.mapping_type, value.mapping_map_pending, value.mapping_task_id, value.mapping_sub_state);
    mapping_task_changed = 1;
}

}
