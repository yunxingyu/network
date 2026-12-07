#include "plan_manager.h"
#include "ld_log.h"
#include "event_service.h"
#include "file_utils.h"
#include "date_time.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "file_param_info.h"
#include "remote_map_manager.h"
#include "dev_shm.h"

static std::string GetCurrTsStr() {
    char area_time_str[32] = {0};
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(area_time_str, sizeof(area_time_str), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    return area_time_str;
}

void PlanManager::OnInit() {

}

void PlanManager::EnsurePlanFile() {
    std::lock_guard<std::mutex> lock(plan_mutex_);
    if (FileUtils::FileExist(TIMING_CONFIG)) {
        return;
    }

    MapAreaJson::MapPlanInfo plan_info;
    const char* saved_path = "/userdata/mp_data/run/config/time_setting.json";
    if (FileUtils::FileExist(saved_path)) {
        try {
            std::ifstream saved_file(saved_path);
            nlohmann::json saved_json;
            saved_file >> saved_json;
            if (!saved_json.contains("appointment") || !saved_json["appointment"].is_array() ||
                !saved_json.contains("no_disturb") || !saved_json["no_disturb"].is_array()) {
                LOGE("Invalid saved plan file %s, keep original file", saved_path);
                return;
            }
            saved_json.get_to(plan_info);
        } catch (const nlohmann::json::exception& e) {
            LOGE("Read saved plan file %s failed: %s", saved_path, e.what());
            return;
        }
        LOGW("TIMING_CONFIG missing, restore saved plan from %s", saved_path);
    } else {
        plan_info.timezone = DevShmObj::dev_cfg_shm.GetInt("time_zone", 8);
        plan_info.timezone_sec = plan_info.timezone * 3600;
        LOGW("TIMING_CONFIG and saved plan missing, create default plan");
    }

    plan_info.plan_id = GetCurrTsStr();
    SavePlanInfo(plan_info);
}

void PlanManager::GetPlanInfo(MapAreaJson::MapPlanInfo& plan_info) {
    if (FileUtils::FileExist(TIMING_CONFIG) == false) {
        FileUtils::CreateEmptyFile(TIMING_CONFIG);
        nlohmann::json root_json = {
            {"appointment", nlohmann::json::array()}, 
            {"no_disturb", nlohmann::json::array()}, 
        };
        std::string plan_info_json = root_json.dump();
        FileUtils::WriteBinaryFile(TIMING_CONFIG, plan_info_json.c_str(), plan_info_json.size());
        LOGW("TIMING_CONFIG dont exist!!!");
    }

    nlohmann::json root_json;
    try {
        std::ifstream plan_file(TIMING_CONFIG);
        plan_file >> root_json;
        plan_file.close();
        LOGD("GetPlanInfo TIMING_CONFIG[%s]",root_json.dump().c_str());
    } catch (nlohmann::json::exception &e) {
        LOGE("parse get %s data error", TIMING_CONFIG);
        root_json = {{"appointment", nlohmann::json::array()},
                     {"no_disturb", nlohmann::json::array()}};
    }

    plan_info = root_json;
}

void PlanManager::SavePlanInfo(MapAreaJson::MapPlanInfo& plan_info) {
    nlohmann::json root_json = plan_info;
    std::string buffer = root_json.dump();
    FileUtils::WriteBinaryFile(TIMING_CONFIG, buffer.c_str(), strlen(buffer.c_str()));
    LOGD("SavePlanInfo TIMING_CONFIG[%s]", buffer.c_str());

    EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
    EventBusService::Instance()->SendEvent(EV_SET_TIMETACTICS);

    // 打tar包时忽略地图文件，因为删除地图时，地图文件不存在，但删除了区域预约任务，因此需要更新预约文件
    if (RemoteMapManager::Instance()->BuildIotMapTarGz(true) == true) {
        FileParamInfo::cur_used_plan_id = plan_info.plan_id;
        FileParamInfo::sub_plan_state = UPLOAD_IN_PROGRESS;
        LOGD("SavePlanInfo cur_used_plan_id[%s]",plan_info.plan_id.c_str());
    } else {
        LOGE("SavePlanInfo build iot map tar gz failed");
    }
}

void PlanManager::LoadPlanToFile(int timezone, int timezone_sec, 
                                 std::vector<MapAreaJson::PlanValue>& appointment, std::vector<MapAreaJson::PlanValue>& no_disturb,
                                 std::vector<int> &delete_appointment, std::vector<int> &delete_no_disturb) {
    std::lock_guard<std::mutex> lock(plan_mutex_);

    MapAreaJson::MapPlanInfo plan_info;
    GetPlanInfo(plan_info);

    // 添加数据
    for (auto itor : appointment) {
        int id = itor.id;
        bool is_find_id = false;

        for (auto &target_element : plan_info.appointment) {
            if (target_element.id == id) {
                is_find_id = true;
                target_element = itor;
                break;
            }
        }

        if (!is_find_id) {
            plan_info.appointment.push_back(itor);
            LOGI("appointment id new add. id = %d", id);
        } else {
            LOGI("appointment id is exist, need update. id = %d", id);
        }
    }

    for (auto itor : no_disturb) {
        int id = itor.id;
        bool is_find_id = false;

        for (auto &target_element : plan_info.no_disturb) {
            if (target_element.id == id) {
                is_find_id = true;
                target_element = itor;
                break;
            }
        }

        if (!is_find_id) {
            plan_info.no_disturb.push_back(itor);
            LOGI("no_disturb id new add. id = %d", id);
        } else {
            LOGI("no_disturb id is exist, need update.  id = %d", id);
        }
    }

    // 删除相关ID
    for (auto itor : delete_appointment) {
        int delete_id = itor;
        for (auto target_element = plan_info.appointment.begin(); target_element != plan_info.appointment.end();) {
            auto target_id = target_element->id;
            if (target_id == delete_id) {
                target_element = plan_info.appointment.erase(target_element);
                LOGI("appointment id delete. id = %d", delete_id);
            } else {
                ++target_element;
            }
        }
    }

    for (auto itor : delete_no_disturb) {
        int delete_id = itor;
        for (auto target_element = plan_info.no_disturb.begin(); target_element != plan_info.no_disturb.end();) {
            auto target_id = target_element->id;
            if (target_id == delete_id) {
                target_element = plan_info.no_disturb.erase(target_element);
                LOGI("no_disturb id delete. id = %d", delete_id);
            } else {
                ++target_element;
            }
        }
    }

    plan_info.plan_id = GetCurrTsStr();
    plan_info.timezone = timezone;
    plan_info.timezone_sec = timezone_sec;
    SavePlanInfo(plan_info);
}

void PlanManager::AppointmentDisableOnceTask(time_t now_time) {
    time_t start_time = 0;
    time_t end_time   = 0;
    int use_end_time  = 0;
    bool is_update    = false;

    std::lock_guard<std::mutex> lock(plan_mutex_);

    // 判断预约文件是否存在，不存在无需创建
    if (FileUtils::FileExist(TIMING_CONFIG) == false) {
        LOGI("AppointmentDisableOnceTask file not exist, file_path[%s]", TIMING_CONFIG);
        return;
    }

    MapAreaJson::MapPlanInfo plan_info;
    GetPlanInfo(plan_info);

    LOGI("TimerTactics now_time %d", now_time);

    if (plan_info.appointment.size() > 0) {
        for (uint32_t i_len = 0; i_len < plan_info.appointment.size(); i_len++) {
            if (plan_info.appointment[i_len].week.size() == 0) {
                start_time = plan_info.appointment[i_len].start_time;
                end_time = plan_info.appointment[i_len].end_time;
                use_end_time = plan_info.appointment[i_len].use_end_time;
                if (now_time >= start_time) {
                    if (use_end_time == 0) {
                        LOGD("Disable Once Task: start time:%d, end time:%d", start_time, end_time);
                        plan_info.appointment[i_len].active = 0;
                        is_update = true;
                    } else {
                        if (now_time >= end_time) {
                            LOGD("Disable Once Task: start time:%d, end time:%d", start_time, end_time);
                            plan_info.appointment[i_len].active = 0;
                            is_update = true;
                        }
                    }
                }
            }
        }
    }

    if (is_update) {
        plan_info.plan_id = GetCurrTsStr();
        SavePlanInfo(plan_info);
    }
}

void PlanManager::DeleteMapPlanTask() {
    std::lock_guard<std::mutex> lock(plan_mutex_);

    // 判断预约文件是否存在，不存在无需创建
    if (FileUtils::FileExist(TIMING_CONFIG) == false) {
        LOGI("DeleteMapPlanTask file not exist, file_path[%s]", TIMING_CONFIG);
        return;
    }

    MapAreaJson::MapPlanInfo plan_info;
    GetPlanInfo(plan_info);
    std::vector<MapAreaJson::PlanValue> new_appointment;
    std::vector<MapAreaJson::PlanValue> new_no_disturb;

    for (auto &itor : plan_info.appointment) {
        if (itor.workmode == 0) {
            new_appointment.push_back(itor);
        }
    }
    for (auto &itor : plan_info.no_disturb) {
        if (itor.workmode == 0) {
            new_no_disturb.push_back(itor);
        }
    }
    plan_info.plan_id = GetCurrTsStr();
    plan_info.appointment = new_appointment;
    plan_info.no_disturb = new_no_disturb;
    SavePlanInfo(plan_info);
}

std::string PlanManager::GetPlanId() {
    // 判断预约文件是否存在，不存在无需创建
    if (FileUtils::FileExist(TIMING_CONFIG) == false) {
        LOGI("GetPlanId file not exist, file_path[%s]", TIMING_CONFIG);
        return "";
    }

    MapAreaJson::MapPlanInfo map_plan_info;
    GetPlanInfo(map_plan_info);

    return map_plan_info.plan_id;
}