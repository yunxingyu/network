/**
 * @file plan_manager.h
 * @author {zhoukanghua} (zhoukanghua@ldrobot.com)
 * @brief 预约勿扰计划管理
 * @version 0.1
 * @date 2025-10-27
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#pragma once

#include <string>
#include <mutex>
#include <cstdint>
#include <vector>
#include <nlohmann/json.hpp>
#include "default_config.h"
#include "map_ctrl_cmd.h"
#include "map_area_json.h"

#define PLAN_MANAGER_OBJ PlanManager::Instance()

class PlanManager {
public:
    static PlanManager* Instance() {
        static PlanManager instance;
        return &instance;
    }

    ~PlanManager() {}

    void OnInit();

    // 蓝牙读取前优先恢复持久计划；两处均缺失时补建空计划。
    void EnsurePlanFile();

    void LoadPlanToFile(int timezone, int timezone_sec,
        std::vector<MapAreaJson::PlanValue>& appointment, std::vector<MapAreaJson::PlanValue>& no_disturb, 
        std::vector<int>& delete_appointment, std::vector<int>& delete_no_disturb);

    /**
     * @brief 单次预约任务过期处理
     * 判断一下是否有过期的单次预约
     * 如果过期，则将任务状态设置为已过期
     * 如果未过期，则不进行处理
     * @param now_time 当前时间
     */
    void AppointmentDisableOnceTask(time_t now_time);

    /**
     * @brief 删除地图清理划区、分区预约任务
     */
    void DeleteMapPlanTask();

    /**
     * @brief 获取预约勿扰计划文件id
     * @return std::string 预约勿扰计划文件id
     */
    std::string GetPlanId();

private:
    PlanManager() = default;

    void GetPlanInfo(MapAreaJson::MapPlanInfo& plan_info);

    void SavePlanInfo(MapAreaJson::MapPlanInfo& plan_info);

private:
    std::mutex plan_mutex_;
};