#include "record_file_manager.h"
#include "file_utils.h"
#include "map_data.h"
#include "path_util.h"
#include "remote_map_manager.h"
#include <filesystem>
#include "default_config.h"
#include "time_uuid.h"
#include "machine_info.h"
#include "dev_shm.h"
#include "event_service.h"
#include "data_algorithm.h"

namespace fs = std::filesystem;

bool CompareTimestamps(const std::string& filename1, const std::string& filename2) {
    std::string timestamp1 = filename1.substr(0, 8) + filename1.substr(9, 6); // "20240815102729"
    std::string timestamp2 = filename2.substr(0, 8) + filename2.substr(9, 6);

    return timestamp1 < timestamp2;
}

void RecordFileManager::OnInit() {
    // 没有目录创建目录
    std::string mow_record_dir = MOW_RECORD_FILE_DIR;
    if (!fs::exists(mow_record_dir)) {
        fs::create_directory(mow_record_dir);
    }

    if (FileUtils::FileDirExists(MOW_RECORD_FILE_TMP_DIR) == true) {
        FileUtils::RemoveDir(MOW_RECORD_FILE_TMP_DIR);
    }
}

void RecordFileManager::SaveRecordFile(const ModMowRecordFb& mow_record_fb) {
    CheckRecordFileAndDelete();

    std::lock_guard<std::mutex> lock(m_mutex);

    std::string mow_record_dir = MOW_RECORD_FILE_DIR;
    if (!fs::exists(mow_record_dir)) {
        fs::create_directory(mow_record_dir);
    }

    std::string mow_report_time = std::to_string(GetSystemTickMs());   // 时间戳改成毫秒级，避免一秒内多个文件名相同
    std::string mow_record_tar_name = "record_" + mow_report_time + ".tar.gz";
    std::string mow_record_tar_path = mow_record_dir + "/" + mow_record_tar_name;
    std::string mow_record_file_name = "record_data_" + mow_report_time + ".json";
    std::string mow_record_file_path = mow_record_dir + "/" + mow_record_file_name;
    std::string mow_record_map_file_name = "record_map_" + mow_report_time + ".bin";
    std::string mow_record_map_file_path = mow_record_dir + "/" + mow_record_map_file_name;
    std::string mow_record_bridge_file_name = "record_bridge_" + mow_report_time + ".bin";
    std::string mow_record_bridge_file_path = mow_record_dir + "/" + mow_record_bridge_file_name;
    std::string mow_record_path_file_name = "record_path_" + mow_report_time + ".bin";
    std::string mow_record_path_file_path = mow_record_dir + "/" + mow_record_path_file_name;
    std::string mow_record_map_area_file_name = "record_area_" + mow_report_time + ".json";
    std::string mow_record_map_area_file_path = mow_record_dir + "/" + mow_record_map_area_file_name;

    SaveMowRecordFile(mow_record_file_path, mow_record_tar_name, mow_record_fb);
    SaveMapDataFile(mow_record_map_file_path);
    SaveBridgeDataFile(mow_record_bridge_file_path);
    SavePathDataFile(mow_record_path_file_path, mow_record_fb);
    SaveAreaDataFile(mow_record_map_area_file_path);

    char command[612] = {0};
    snprintf(command, sizeof(command), "cd %s && tar -zcvf %s %s %s %s %s %s", 
        MOW_RECORD_FILE_DIR, 
        mow_record_tar_name.c_str(), 
        mow_record_file_name.c_str(),
        mow_record_bridge_file_name.c_str(), 
        mow_record_map_file_name.c_str(), 
        mow_record_path_file_name.c_str(), 
        mow_record_map_area_file_name.c_str());
    int ret = system(command);
    if (ret != 0) {
        LOGE("SaveRecordFile failed, command:%s, ret:%d", command, ret);
    }
    memset(command, 0, sizeof(command));
    snprintf(command, sizeof(command), "cd %s && rm %s %s %s %s %s", 
        MOW_RECORD_FILE_DIR, 
        mow_record_file_name.c_str(), 
        mow_record_bridge_file_name.c_str(), 
        mow_record_map_file_name.c_str(), 
        mow_record_path_file_name.c_str(), 
        mow_record_map_area_file_name.c_str());
    ret = system(command);
    if (ret != 0) {
        LOGE("SaveRecordFile failed, command:%s, ret:%d", command, ret);
    }

    LOGI("SaveRecordFile done, send EV_SAVE_CLEAN_RECORD_DONE success");
    EventBusService::Instance()->SendEvent(EV_SAVE_CLEAN_RECORD_DONE);
}

void RecordFileManager::DeleteAllRecordFile() {
    std::lock_guard<std::mutex> lock(m_mutex);
    try {
        std::string mow_record_dir = MOW_RECORD_FILE_DIR;
        fs::remove_all(mow_record_dir);
        fs::create_directory(mow_record_dir);
    } catch (std::filesystem::filesystem_error &e) {
    }
}

void RecordFileManager::SaveMowRecordFile(const std::string &file_path, const std::string& record_tar_name, const ModMowRecordFb& mow_record_fb) {
    ModFusionPoseFb fusion_pose_fb;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_FUSION_POSE_FB, &fusion_pose_fb);

    MowRecordData mow_record;
    mow_record.pos              = Pose2D(fusion_pose_fb.trans_x / 1000.0f, fusion_pose_fb.trans_y / 1000.0f, fusion_pose_fb.yaw / 1000.0f);
    mow_record.sn               = MachineInfo::dev_sn;
    mow_record.mow_cnt          = mow_record_fb.recharge_times + 1;
    mow_record.mowing_progress  = 100;
    mow_record.charge_time      = mow_record_fb.recharge_times;
    mow_record.finish_cause     = 1;
    mow_record.mow_time         = mow_record_fb.mow_time;
    mow_record.mowing_area      = mow_record_fb.mow_area;
    mow_record.charge_cnt       = mow_record_fb.recharge_times;
    mow_record.start_cause      = mow_record_fb.start_reason;
    mow_record.mow_mode         = mow_record_fb.mow_type;
    mow_record.record_name      = record_tar_name;
    mow_record.start_time       = mow_record_fb.start_time;
    mow_record.end_time         = mow_record_fb.end_time;

    nlohmann::json pos;
    pos["x"]        = mow_record.pos.x;
    pos["y"]        = mow_record.pos.y;
    pos["angle"]    = mow_record.pos.Phi();

    // 为mow_record_data创建一个子对象
    nlohmann::json mow_record_data;
    mow_record_data["mow_cnt"]          = mow_record.mow_cnt;
    mow_record_data["charge_cnt"]       = mow_record.charge_cnt;
    mow_record_data["mow_time"]         = mow_record.mow_time;
    mow_record_data["mowing_area"]      = mow_record.mowing_area;
    mow_record_data["mowing_progress"]  = mow_record.mowing_progress;
    mow_record_data["start_cause"]      = mow_record.start_cause;
    mow_record_data["finish_cause"]     = mow_record.finish_cause;
    mow_record_data["mow_mode"]         = mow_record.mow_mode;
    mow_record_data["sn"]               = mow_record.sn.c_str();
    mow_record_data["record_name"]      = mow_record.record_name.c_str();
    mow_record_data["pos"]              = pos;
    mow_record_data["start_time"]       = mow_record.start_time;
    mow_record_data["end_time"]         = mow_record.end_time;
    mow_record_data["charge_time"]      = mow_record.charge_time;

    // 将mow_record_data添加到根对象中
    nlohmann::json mow_record_json;
    mow_record_json["mow_record_data"] = mow_record_data;

    // TODO:nrtk埋点数据
    const EV_ID record_events_list[] = {EV_UPDATE_RTK_POINT_COLLECTION};
    EventBus evb(record_events_list, sizeof(record_events_list) / sizeof(EV_ID));
    EventBusService::Instance()->SendEvent(EV_BRQ_RTK_DATA_TAG);
    int32_t recv_len = 0;
    uint8_t event_buffer[512];
    recv_len = evb.WaitEvent(event_buffer, sizeof(event_buffer), 1000);
    if (recv_len > 0) {
        EvMsg ev_msg(event_buffer, recv_len);
        if (ev_msg.valid) {
            LOGD("receive event:%s, save rtk data success!", GetEventStr(ev_msg.id));
            RTKDataTag rtk_data = *(RTKDataTag *)(ev_msg.data);
            nlohmann::json rtk_data_json;
            rtk_data_json["start_time"] = rtk_data.start_time;
            rtk_data_json["end_time"] = rtk_data.end_time;
            rtk_data_json["rtk_fix_ence_cnt0"] = rtk_data.rtk_fix_ence_cnt[0];
            rtk_data_json["rtk_fix_ence_cnt1"] = rtk_data.rtk_fix_ence_cnt[1];
            rtk_data_json["rtk_fix_ence_cnt2"] = rtk_data.rtk_fix_ence_cnt[2];
            rtk_data_json["rtk_fix_ence_cnt3"] = rtk_data.rtk_fix_ence_cnt[3];
            rtk_data_json["rtk_fix_ence_cnt4"] = rtk_data.rtk_fix_ence_cnt[4];
            rtk_data_json["rtk_fix_ence_cnt5"] = rtk_data.rtk_fix_ence_cnt[5];
            rtk_data_json["rtk_fix_ence_cnt6"] = rtk_data.rtk_fix_ence_cnt[6];
            rtk_data_json["rtk_fix_ence_cnt7"] = rtk_data.rtk_fix_ence_cnt[7];
            rtk_data_json["rtk_fix_ence_pct0"] = rtk_data.rtk_fix_ence_pct[0];
            rtk_data_json["rtk_fix_ence_pct1"] = rtk_data.rtk_fix_ence_pct[1];
            rtk_data_json["rtk_fix_ence_pct2"] = rtk_data.rtk_fix_ence_pct[2];
            rtk_data_json["rtk_fix_ence_pct3"] = rtk_data.rtk_fix_ence_pct[3];
            rtk_data_json["rtk_fix_ence_pct4"] = rtk_data.rtk_fix_ence_pct[4];
            rtk_data_json["rtk_fix_ence_pct5"] = rtk_data.rtk_fix_ence_pct[5];
            rtk_data_json["rtk_fix_ence_pct6"] = rtk_data.rtk_fix_ence_pct[6];
            mow_record_json["rtk_data"] = rtk_data_json;
        }
    } else {
        LOGD("Save rtk data fail!!!");
    }

    std::string mow_data = mow_record_json.dump();
    LOGD("SaveMowRecordFile mow_data:%s", mow_data.c_str());
    if (FileUtils::FileExist(file_path.c_str()) == false) {
        FileUtils::CreateEmptyFile(file_path.c_str());
    }
    if (FileUtils::WriteBinaryFile(file_path.c_str(), mow_data.c_str(), static_cast<int>(mow_data.length())) != static_cast<int>(mow_data.length())) {
        LOGE("SaveMowRecordFile failed, file_name:%s", file_path.c_str());
    }
}

void RecordFileManager::SaveMapDataFile(const std::string &file_path) {
    if (REMOTE_MAP_MANAGER_OBJ->BuildMapFilePacket() == false) {
        LOGE("SaveMapDataFile failed, BuildMapFilePacket failed");
        return;
    }

    std::string command = "cp " + std::string(EXTENSION_BLUETOOTH_MAP_DIR) + " " + std::string(file_path);
    int ret = system(command.c_str());
    if (ret != 0) {
        LOGE("SaveMapDataFile failed, command:%s, ret:%d", command.c_str(), ret);
    }
}

void RecordFileManager::SaveBridgeDataFile(const std::string &file_path) {
    if (REMOTE_MAP_MANAGER_OBJ->BuildBridgeFilePacket() == false) {
        LOGE("SaveBridgeDataFile failed, BuildBridgeFilePacket failed");
        return;
    }

    std::string command = "cp " + std::string(EXTENSION_BLUETOOTH_BRIDGE_DIR) + " " + std::string(file_path);
    int ret = system(command.c_str());
    if (ret != 0) {
        LOGE("SaveBridgeDataFile failed, command:%s, ret:%d", command.c_str(), ret);
    }
}

void RecordFileManager::SavePathDataFile(const std::string &file_path, const ModMowRecordFb& mow_record_fb) {
    if (PathUtil::Instance()->GetMowRecordHistoryPathData(mow_record_fb) == false) {
        LOGE("SavePathDataFile failed, GetHistoryPathData failed");
        return;
    }

    std::string command = "cp " + std::string(IOT_PATH_FILE_DIR) + " " + std::string(file_path);
    int ret = system(command.c_str());
    if (ret != 0) {
        LOGE("SavePathDataFile failed, command:%s, ret:%d", command.c_str(), ret);
    }
}

void RecordFileManager::SaveAreaDataFile(const std::string &file_path) {
    std::string str_map_area_data;
    REMOTE_MAP_MANAGER_OBJ->GetMapAllAreaInfo(str_map_area_data);

    std::string command = "cp " + std::string(AREA_SETTING) + " " + std::string(file_path);
    int ret = system(command.c_str());
    if (ret != 0) {
        LOGE("SaveAreaDataFile failed, command:%s, ret:%d", command.c_str(), ret);
    }
}

void RecordFileManager::CheckRecordFileAndDelete() {
    std::vector<std::string> file_list;
    int file_nums =EntryRecordFile(file_list);

    std::lock_guard<std::mutex> lock(m_mutex);
    while (file_nums >= MOW_RECORD_FILE_NUMS) {
        char oldest_file_name[128] = {0};
        FileUtils::GetOldestFile(MOW_RECORD_FILE_DIR, oldest_file_name, sizeof(oldest_file_name));
        FileUtils::RemoveFile(oldest_file_name);
        file_nums -= 1;
        LOGD("remove oldest record file %s", oldest_file_name);
    }
}

int RecordFileManager::EntryRecordFile(std::vector<std::string>& file_list) {
    std::lock_guard<std::mutex> lock(m_mutex);
    FileUtils::GetRegFileListWaitoutDots(MOW_RECORD_FILE_DIR, file_list);

    if (file_list.size() > 0) {
        std::sort(file_list.begin(), file_list.end(), CompareTimestamps);
        for (int i = 0; i < static_cast<int>(file_list.size()); i++) {
            LOGD("%d:%s", i, file_list[i].c_str());
        }
        LOGD("record size:%d", static_cast<int>(file_list.size()));
    }
    return file_list.size();
}