/**
 * @file record_file_manager.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 割草记录文件管理
 * @version 0.1
 * @date 2025-09-17
 * 
 * @copyright Copyright (c) 2025
 * 
 */

#pragma once

#include <vector>
#include <string>
#include <set>
#include <mutex>
#include "data_common.h"
#include "pose2d.h"
#include <nlohmann/json.hpp>

#ifndef MOW_RECORD_FILE_DIR
#define MOW_RECORD_FILE_DIR "/userdata/mp_data/mow_records"
#define MOW_RECORD_FILE_TMP_DIR "/userdata/mp_data/mow_records/record_tmp"
#define MOW_RECORD_FILE_NUMS 10
#endif

#pragma pack(push, 1)

// 为 Pose2D 定义 JSON 序列化
namespace nlohmann {
    template<>
    struct adl_serializer<Pose2D> {
        static void to_json(json& j, const Pose2D& pose) {
            j = json{{"x", pose.x}, {"y", pose.y}, {"angle", pose.Phi()}};
        }
        
        static void from_json(const json& j, Pose2D& pose) {
            j.at("x").get_to(pose.x);
            j.at("y").get_to(pose.y);
            pose.SetPhi(j.at("angle").get<float>());
        }
    };
}
typedef struct {
    uint8_t mowing_progress;    // 割草进度
    uint8_t charge_cnt;         // 割草任务中的充电次数
    uint8_t start_cause;        // 此次割草任务开始的原因:按键，app，预约割草
    uint8_t finish_cause;       // 此次割草任务结束原因:割草完成，人为按键关机，被困休眠关机
    uint8_t mow_mode;           // 割草类型:全局割草，划区割草，预约割草
    uint8_t mow_cnt;            // 割草次数
    uint16_t mowing_area;       // 割草面积
    uint32_t mow_time;          // 割草时间，单位s
    uint64_t start_time;        // 割草开始时间，单位s
    uint64_t end_time;          // 割草结束时间，单位s
    uint64_t charge_time;       // 割草任务充电时长，单位s
    std::string sn;             // 机器的SN
    std::string record_name;    // 记录名字
    Pose2D pos;                 // 当前机器位置
} MowRecordData;

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MowRecordData, mow_cnt, mow_time, mowing_area, mowing_progress, charge_cnt, pos, sn, start_cause, finish_cause, mow_mode, start_time, end_time, charge_time, record_name)

#pragma pack(pop)
class RecordFileManager {
public:
    RecordFileManager() {}
    ~RecordFileManager() {}

    void OnInit();

    void SaveRecordFile(const ModMowRecordFb& mow_record_fb);

    void DeleteAllRecordFile();

    int EntryRecordFile(std::vector<std::string>& file_list);

private:
    void SaveMowRecordFile(const std::string& file_path, const std::string& record_tar_name, const ModMowRecordFb& mow_record_fb);

    void SaveMapDataFile(const std::string& file_path);

    void SaveBridgeDataFile(const std::string& file_path);

    void SavePathDataFile(const std::string& file_path, const ModMowRecordFb& mow_record_fb);

    void SaveAreaDataFile(const std::string& file_path);

    void CheckRecordFileAndDelete();

private:
    std::mutex m_mutex;
};