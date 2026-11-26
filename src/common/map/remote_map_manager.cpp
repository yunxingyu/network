#include "remote_map_manager.h"
#include <filesystem>
#include <fstream>
#include "shm_navi_map.h"
#include "shm_path.h"
#include "path_util.h"
#include "file_utils.h"
#include "ld_log.h"
#include "file_param_info.h"
#include "event_service.h"
#include "time_uuid.h"
#include "dev_model_status.h"

#define  MOW_MAP_PATH_DIR "/mnt/UDISK/mow_map"  //地图文件文件缓存存储位置

namespace fs = std::filesystem;

static std::string GetCurrTsStr() {
    char area_time_str[32] = {0};
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(area_time_str, sizeof(area_time_str), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    return area_time_str;
}


void RemoteMapManager::OnInit()
{
    std::thread t([this]() {  
        bool is_map_null = false;
        bool is_shm_map_ready = false;
        uint64_t map_id = 0;
        MapData map_data;

        if (FileUtils::FileExist(REMOTE_MAP) == true){
            int timeout = 0;
            while (timeout < 300) { // 超时设置30秒
                if(PathUtil::Instance()->GetMapData(map_data) == false) {
                    // 开机时 iot 可能早于 mpnav 把地图发布到共享内存，这里只重试，不能置空地图标志
                    LOGE("form shm get map data failed!");
                    cur_map_id_ = 0;
                    cur_map_path_id_ = 0;
                } else {
                    is_shm_map_ready = true;
                    map_id = map_data.GetId();
                    uint64_t map_size = map_data.MapSize();
                    LOGD("RemoteMapManager::OnInit(): map id is %llu, path_size id is %llu", map_id, map_size);
                    if(map_id == 0) {
                        LOGE("shm map id is 0!");
                        cur_map_id_ = 0;
                        cur_map_path_id_ = 0;
                        is_map_null = true;
                    }
                    break;
                }
                timeout ++;
                LOGW("PathUtil::Instance()->GetMapData timeout[%d]",timeout);
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }

            if (is_shm_map_ready == false) {
                // 等待超时只是说明 mpnav 还没把地图写入共享内存，不能据此判定地图不存在，
                // 保留现有地图信息，避免开机竞态误删已建好的地图
                LOGE("RemoteMapManager::OnInit() wait shm map timeout, keep current map data");
                return;
            }
        } else {
            is_map_null = true;
            LOGE("REMOTE_MAP does not exit!!!");
        }

        if(is_map_null == true){
            DeleteMap();
            FileParamInfo::cur_used_map_id = "";
            FileParamInfo::has_uploaded_map_id = "";
            FileParamInfo::cur_used_path_id = "";
            FileParamInfo::has_uploaded_path_id = "";
            FileParamInfo::cur_used_area_id = "";
            FileParamInfo::has_uploaded_area_id = "";
        }else{
            std::string str_map_id = std::to_string(map_id);
            FileParamInfo::cur_used_map_id = str_map_id;
            LOGD("RemoteMapManager::OnInit() cur_map_id_ is %s", FileParamInfo::cur_used_map_id().c_str());

            MapAreaJson::MapAreaInfo map_area_info;
            GetMapAreaInfo(map_area_info);
            LOGD("RemoteMapManager::OnInit() area_id:[%s]", map_area_info.area_id.c_str());

            MapAreaJson::MapRidAreaInfo map_rid_area_info;
            GetMapRidAreaInfo(map_rid_area_info);
            LOGD("RemoteMapManager::OnInit() ridable_area_time:[%s]", map_rid_area_info.area_id.c_str());
        }

        LOGD("RemoteMapManager::OnInit() end, cur_map_id_ is %s", FileParamInfo::cur_used_map_id().c_str());
    });
    t.detach();
}

uint64_t RemoteMapManager::GetMapId()
{
    uint64_t map_id = -1;
    MapData map_data;
    if(PathUtil::Instance()->GetMapData(map_data) == false){
        LOGE("form shm get map data failed!");
    }
    map_id = map_data.GetId();

    return map_id;
}

void RemoteMapManager::DeleteMap()
{
    std::scoped_lock lock(map_mutex_, area_mutex_);
    LOGD("RemoteMapManager::DeleteMap()");

    cur_map_id_ = 0;
    cur_map_path_id_ = 0;
    // 清空缓存区文件
    LOGD("RemoteMapManager::DeleteMap(): DELETED MAP_PATH");
    std::string map_data_dir = MOW_MAP_PATH_DIR;
    if(fs::exists(map_data_dir)){
        fs::remove_all(map_data_dir);
    }

    std::string area_info_json = "{\"custom_areas\":[],\"forbid_areas\":[],\"region_areas\":[]}";
    
    LOGD("RemoteMapManager::DeleteMap(): DELETED AREA_SETTING");
    if (FileUtils::FileExist(AREA_SETTING) == true) {
        FileUtils::RemoveFile(AREA_SETTING);
    }
    FileUtils::CreateEmptyFile(AREA_SETTING);
    FileUtils::WriteBinaryFile(AREA_SETTING, area_info_json.c_str(), area_info_json.length());
    
    LOGD("RemoteMapManager::DeleteMap(): DELETED REMOTE_FORBID_AREA");
    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == false) {
        FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
    }
    std::string forbid_area_info_json = "{\"forbid_areas\":[]}";
    FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, forbid_area_info_json.c_str(), forbid_area_info_json.size());
    LOGD("RemoteMapManager::DeleteMap(): clear active_area and region_area");
    DevModelStatus::active_area = "{\"id\":[]}";
    DevModelStatus::region_area = "{\"points\":[]}";
}

bool RemoteMapManager::LoadShmMapDataToFile(std::string& str_map_id)
{
    std::lock_guard<std::mutex> lock(map_mutex_);
    // 获取地图map信息
    MapData map_data;
    if(PathUtil::Instance()->GetMapData(map_data) == false){
        LOGE("form shm get map data failed!");
        cur_map_id_ = 0;
        cur_map_path_id_ = 0;
        return false;
    }

    uint64_t map_id = map_data.GetId();
    if(map_id == 0){
        LOGE("shm map id is 0!");
        cur_map_id_ = 0;
        cur_map_path_id_ = 0;
        return false;
    }

    str_map_id = std::to_string(map_id);

    // // 清空缓存区文件
    // std::string map_data_dir = MOW_MAP_PATH_DIR;
    // if(fs::exists(map_data_dir)){
    //     fs::remove_all(map_data_dir);
    // }

    // fs::create_directory(map_data_dir);
    // std::string map_path = map_data_dir + "/" + std::to_string(map_id);

    // fs::create_directory(map_path);

    // // 获取路径数据
    // MowPath mow_path;
    // uint32_t start_pos = 0;
    // if(!PathUtil::Instance()->GetPathData(0, mow_path, start_pos, false)){
    //     cur_map_path_id_ = 0;
    //     LOGE("form shm get path data failed!");
    //     return true;
    // }

    // if(mow_path.path_len == 0){
    //     cur_map_path_id_ = 0;
    //     LOGE("path len is 0!");
    //     return true;
    // }

    // cur_map_path_id_ = mow_path.path_id;
    // std::string str_path_data;
    // PathUtil::Instance()->ParsePathData(mow_path, 0, str_path_data);
    // // 写入到缓存区
    // std::string map_path_file = map_path + "/path_" + std::to_string(map_id) + ".txt";
    // if (FileUtils::FileExist(map_path_file.c_str()) == false) {
    //     FileUtils::CreateEmptyFile(map_path_file.c_str());
    //     FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
    // }else{
    //     FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
    // }

    return true;
}

bool RemoteMapManager::LoadShmMapForbidToFile()
{
    std::lock_guard<std::mutex> lock(area_mutex_);
    MapAreaJson::MapAreaInfo map_area_info;
    
    MowPath forbid_path_; // 获取禁止区域
    if (SHM_PATH->GetForbidPathPoint(forbid_path_) == false) {
        LOGE("GetForbidPathPoint fail\n");
        return false;
    }

    GetMapAreaInfo(map_area_info);

    int max_id = 300;
    for(auto &itor : map_area_info.remote_forbid_areas){
        int id = itor.id;
        max_id = std::max(max_id, id);
    }

    MapAreaJson::RemoteForbidArea remote_forbid_area;
    //载入禁区数据
    for(auto& path_point: forbid_path_.path_points){
        remote_forbid_area.vertexs.push_back({path_point.x, path_point.y});
    }
    remote_forbid_area.id = max_id + 1;

    map_area_info.remote_forbid_areas.push_back(remote_forbid_area);

    map_area_info.area_id = GetCurrTsStr();
    SaveMapAreaInfo(map_area_info);

    return true;
}

// 比较两个 CustomArea 数组，返回是否完全相同（按 id 匹配，顺序无关）
// 发现不同参数时直接打印日志
inline bool IsCustomAreaVectorEqual(const std::vector<MapAreaJson::CustomArea>& a, const std::vector<MapAreaJson::CustomArea>& b) {
    std::unordered_map<int, size_t> b_index_map;
    for (size_t i = 0; i < b.size(); ++i) {
        b_index_map[b[i].id] = i;
    }
    
    bool is_equal = true;
    
    for (const auto& a_item : a) {
        auto it = b_index_map.find(a_item.id);
        if (it == b_index_map.end()) {
            LOGI("CustomArea id[%d] not found in new vector", a_item.id);
            continue;
        }
        
        const auto& b_item = b[it->second];
        
        // 逐个字段比较，发现不同立即打印
        if (a_item.name != b_item.name) {
            LOGI("CustomArea id[%d] name changed: [%s] -> [%s]", a_item.id, a_item.name.c_str(), b_item.name.c_str());
            is_equal = false;
        }
        if (a_item.cutter_height != b_item.cutter_height) {
            LOGI("CustomArea id[%d] cutter_height changed: [%d] -> [%d]", a_item.id, a_item.cutter_height, b_item.cutter_height);
            is_equal = false;
        }
        if (a_item.mow_count != b_item.mow_count) {
            LOGI("CustomArea id[%d] mow_count changed: [%d] -> [%d]", a_item.id, a_item.mow_count, b_item.mow_count);
            is_equal = false;
        }
        if (a_item.mow_mode != b_item.mow_mode) {
            LOGI("CustomArea id[%d] mow_mode changed: [%d] -> [%d]", a_item.id, a_item.mow_mode, b_item.mow_mode);
            is_equal = false;
        }
        if (a_item.mow_order != b_item.mow_order) {
            LOGI("CustomArea id[%d] mow_order changed: [%d] -> [%d]", a_item.id, a_item.mow_order, b_item.mow_order);
            is_equal = false;
        }
        if (a_item.mow_head != b_item.mow_head) {
            LOGI("CustomArea id[%d] mow_head changed: [%d] -> [%d]", a_item.id, a_item.mow_head, b_item.mow_head);
            is_equal = false;
        }
        if (a_item.enable_adaptive_head != b_item.enable_adaptive_head) {
            LOGI("CustomArea id[%d] enable_adaptive_head changed: [%d] -> [%d]", a_item.id, a_item.enable_adaptive_head, b_item.enable_adaptive_head);
            is_equal = false;
        }
        if (a_item.obstacle_avoid_level != b_item.obstacle_avoid_level) {
            LOGI("CustomArea id[%d] obstacle_avoid_level changed: [%d] -> [%d]", a_item.id, a_item.obstacle_avoid_level, b_item.obstacle_avoid_level);
            is_equal = false;
        }
        if (a_item.visual_ignore_obstacle_switch != b_item.visual_ignore_obstacle_switch) {
            LOGI("CustomArea id[%d] visual_ignore_obstacle_switch changed: [%d] -> [%d]", a_item.id, a_item.visual_ignore_obstacle_switch, b_item.visual_ignore_obstacle_switch);
            is_equal = false;
        }
        if (a_item.vertexs != b_item.vertexs) {
            LOGI("CustomArea id[%d] vertexs changed", a_item.id);
            is_equal = false;
        }
        if (a_item.mow_collect.mow_count != b_item.mow_collect.mow_count ||
            a_item.mow_collect.cutter_level != b_item.mow_collect.cutter_level ||
            a_item.mow_collect.mow_speed != b_item.mow_collect.mow_speed ||
            a_item.mow_collect.path_space != b_item.mow_collect.path_space) {
            LOGI("CustomArea id[%d] mow_collect changed: (%d,%d,%d,%d) -> (%d,%d,%d,%d)",
                 a_item.id,
                 a_item.mow_collect.mow_count, a_item.mow_collect.cutter_level, a_item.mow_collect.mow_speed, a_item.mow_collect.path_space,
                 b_item.mow_collect.mow_count, b_item.mow_collect.cutter_level, b_item.mow_collect.mow_speed, b_item.mow_collect.path_space);
            is_equal = false;
        }
        if (a_item.mow_sweep.mow_count != b_item.mow_sweep.mow_count ||
            a_item.mow_sweep.cutter_level != b_item.mow_sweep.cutter_level ||
            a_item.mow_sweep.mow_speed != b_item.mow_sweep.mow_speed ||
            a_item.mow_sweep.path_space != b_item.mow_sweep.path_space) {
            LOGI("CustomArea id[%d] mow_sweep changed: (%d,%d,%d,%d) -> (%d,%d,%d,%d)",
                 a_item.id,
                 a_item.mow_sweep.mow_count, a_item.mow_sweep.cutter_level, a_item.mow_sweep.mow_speed, a_item.mow_sweep.path_space,
                 b_item.mow_sweep.mow_count, b_item.mow_sweep.cutter_level, b_item.mow_sweep.mow_speed, b_item.mow_sweep.path_space);
            is_equal = false;
        }
        if (a_item.mow_shred.mow_count != b_item.mow_shred.mow_count ||
            a_item.mow_shred.cutter_level != b_item.mow_shred.cutter_level ||
            a_item.mow_shred.mow_speed != b_item.mow_shred.mow_speed ||
            a_item.mow_shred.path_space != b_item.mow_shred.path_space) {
            LOGI("CustomArea id[%d] mow_shred changed: (%d,%d,%d,%d) -> (%d,%d,%d,%d)",
                 a_item.id,
                 a_item.mow_shred.mow_count, a_item.mow_shred.cutter_level, a_item.mow_shred.mow_speed, a_item.mow_shred.path_space,
                 b_item.mow_shred.mow_count, b_item.mow_shred.cutter_level, b_item.mow_shred.mow_speed, b_item.mow_shred.path_space);
            is_equal = false;
        }
    }
    
    return is_equal;
}

inline bool IsRidAreaVectorEqual(const std::vector<MapAreaJson::RidArea>& a, const std::vector<MapAreaJson::RidArea>& b) {   
    std::unordered_map<int, size_t> b_index_map;
    for (size_t i = 0; i < b.size(); ++i) {
        b_index_map[b[i].id] = i;
    }
    
    bool is_equal = true;
    
    for (const auto& a_item : a) {
        auto it = b_index_map.find(a_item.id);
        if (it == b_index_map.end()) {
            LOGI("RidArea id[%d] not found in new vector", a_item.id);
            continue;
        }
        
        const auto& b_item = b[it->second];
        
        // 逐个字段比较，发现不同立即打印
        if (a_item.name != b_item.name) {
            LOGI("RidArea id[%d] name changed: [%s] -> [%s]", a_item.id, a_item.name.c_str(), b_item.name.c_str());
            is_equal = false;
        }
        if (a_item.cutter_height != b_item.cutter_height) {
            LOGI("RidArea id[%d] cutter_height changed: [%d] -> [%d]", a_item.id, a_item.cutter_height, b_item.cutter_height);
            is_equal = false;
        }
        if (a_item.mow_order != b_item.mow_order) {
            LOGI("RidArea id[%d] mow_order changed: [%d] -> [%d]", a_item.id, a_item.mow_order, b_item.mow_order);
            is_equal = false;
        }
        if (a_item.ride_distance != b_item.ride_distance) {
            LOGI("RidArea id[%d] ride_distance changed: [%d] -> [%d]", a_item.id, a_item.ride_distance, b_item.ride_distance);
            is_equal = false;
        }
        if (a_item.vertexs != b_item.vertexs) {
            LOGI("RidArea id[%d] vertexs changed", a_item.id);
            is_equal = false;
        }
        if (a_item.mow_collect.mow_count != b_item.mow_collect.mow_count ||
            a_item.mow_collect.cutter_level != b_item.mow_collect.cutter_level) {
            LOGI("RidArea id[%d] mow_collect changed: (%d,%d) -> (%d,%d)",
                 a_item.id,
                 a_item.mow_collect.mow_count, a_item.mow_collect.cutter_level,
                 b_item.mow_collect.mow_count, b_item.mow_collect.cutter_level);
            is_equal = false;
        }
        if (a_item.mow_sweep.mow_count != b_item.mow_sweep.mow_count ||
            a_item.mow_sweep.cutter_level != b_item.mow_sweep.cutter_level) {
            LOGI("RidArea id[%d] mow_sweep changed: (%d,%d) -> (%d,%d)",
                 a_item.id,
                 a_item.mow_sweep.mow_count, a_item.mow_sweep.cutter_level,
                 b_item.mow_sweep.mow_count, b_item.mow_sweep.cutter_level);
            is_equal = false;
        }
        if (a_item.mow_shred.mow_count != b_item.mow_shred.mow_count ||
            a_item.mow_shred.cutter_level != b_item.mow_shred.cutter_level) {
            LOGI("RidArea id[%d] mow_shred changed: (%d,%d) -> (%d,%d)",
                 a_item.id,
                 a_item.mow_shred.mow_count, a_item.mow_shred.cutter_level,
                 b_item.mow_shred.mow_count, b_item.mow_shred.cutter_level);
            is_equal = false;
        }
    }
    
    return is_equal;
}

inline bool IsRegionAreaVectorEqual(const std::vector<MapAreaJson::RegionArea>& a, const std::vector<MapAreaJson::RegionArea>& b) {
    std::unordered_map<int, size_t> b_index_map;
    for (size_t i = 0; i < b.size(); ++i) {
        b_index_map[b[i].id] = i;
    }
    
    bool is_equal = true;
    
    for (const auto& a_item : a) {
        auto it = b_index_map.find(a_item.id);
        if (it == b_index_map.end()) {
            LOGI("RegionArea id[%d] not found in new vector", a_item.id);
            continue;
        }
        
        const auto& b_item = b[it->second];
        
        // 逐个字段比较，发现不同立即打印
        if (a_item.name != b_item.name) {
            LOGI("RegionArea id[%d] name changed: [%s] -> [%s]", a_item.id, a_item.name.c_str(), b_item.name.c_str());
            is_equal = false;
        }
        if (a_item.cutter_height != b_item.cutter_height) {
            LOGI("RegionArea id[%d] cutter_height changed: [%d] -> [%d]", a_item.id, a_item.cutter_height, b_item.cutter_height);
            is_equal = false;
        }
        if (a_item.enable_adaptive_head != b_item.enable_adaptive_head) {
            LOGI("RegionArea id[%d] enable_adaptive_head changed: [%d] -> [%d]", a_item.id, a_item.enable_adaptive_head, b_item.enable_adaptive_head);
            is_equal = false;
        }
        if (a_item.mow_count != b_item.mow_count) {
            LOGI("RegionArea id[%d] mow_count changed: [%d] -> [%d]", a_item.id, a_item.mow_count, b_item.mow_count);
            is_equal = false;
        }
        if (a_item.mow_head != b_item.mow_head) {
            LOGI("RegionArea id[%d] mow_head changed: [%d] -> [%d]", a_item.id, a_item.mow_head, b_item.mow_head);
            is_equal = false;
        }
        if (a_item.obstacle_avoid_level != b_item.obstacle_avoid_level) {
            LOGI("RegionArea id[%d] obstacle_avoid_level changed: [%d] -> [%d]", a_item.id, a_item.obstacle_avoid_level, b_item.obstacle_avoid_level);
            is_equal = false;
        }
        if (a_item.visual_ignore_obstacle_switch != b_item.visual_ignore_obstacle_switch) {
            LOGI("RegionArea id[%d] visual_ignore_obstacle_switch changed: [%d] -> [%d]", a_item.id, a_item.visual_ignore_obstacle_switch, b_item.visual_ignore_obstacle_switch);
            is_equal = false;
        }
        if (a_item.x != b_item.x) {
            LOGI("RegionArea id[%d] x changed: [%d] -> [%d]", a_item.id, a_item.x, b_item.x);
            is_equal = false;
        }
        if (a_item.y != b_item.y) {
            LOGI("RegionArea id[%d] y changed: [%d] -> [%d]", a_item.id, a_item.y, b_item.y);
            is_equal = false;
        }
        if (a_item.mow_collect.mow_count != b_item.mow_collect.mow_count ||
            a_item.mow_collect.cutter_level != b_item.mow_collect.cutter_level ||
            a_item.mow_collect.mow_speed != b_item.mow_collect.mow_speed ||
            a_item.mow_collect.path_space != b_item.mow_collect.path_space) {
            LOGI("RegionArea id[%d] mow_collect changed: (%d,%d,%d,%d) -> (%d,%d,%d,%d)",
                 a_item.id,
                 a_item.mow_collect.mow_count, a_item.mow_collect.cutter_level, a_item.mow_collect.mow_speed, a_item.mow_collect.path_space,
                 b_item.mow_collect.mow_count, b_item.mow_collect.cutter_level, b_item.mow_collect.mow_speed, b_item.mow_collect.path_space);
            is_equal = false;
        }
        if (a_item.mow_sweep.mow_count != b_item.mow_sweep.mow_count ||
            a_item.mow_sweep.cutter_level != b_item.mow_sweep.cutter_level ||
            a_item.mow_sweep.mow_speed != b_item.mow_sweep.mow_speed ||
            a_item.mow_sweep.path_space != b_item.mow_sweep.path_space) {
            LOGI("RegionArea id[%d] mow_sweep changed: (%d,%d,%d,%d) -> (%d,%d,%d,%d)",
                 a_item.id,
                 a_item.mow_sweep.mow_count, a_item.mow_sweep.cutter_level, a_item.mow_sweep.mow_speed, a_item.mow_sweep.path_space,
                 b_item.mow_sweep.mow_count, b_item.mow_sweep.cutter_level, b_item.mow_sweep.mow_speed, b_item.mow_sweep.path_space);
            is_equal = false;
        }
        if (a_item.mow_shred.mow_count != b_item.mow_shred.mow_count ||
            a_item.mow_shred.cutter_level != b_item.mow_shred.cutter_level ||
            a_item.mow_shred.mow_speed != b_item.mow_shred.mow_speed ||
            a_item.mow_shred.path_space != b_item.mow_shred.path_space) {
            LOGI("RegionArea id[%d] mow_shred changed: (%d,%d,%d,%d) -> (%d,%d,%d,%d)",
                 a_item.id,
                 a_item.mow_shred.mow_count, a_item.mow_shred.cutter_level, a_item.mow_shred.mow_speed, a_item.mow_shred.path_space,
                 b_item.mow_shred.mow_count, b_item.mow_shred.cutter_level, b_item.mow_shred.mow_speed, b_item.mow_shred.path_space);
            is_equal = false;
        }
    }
    
    return is_equal;
}

void RemoteMapManager::LoadMapAreaToFile(
    std::vector<MapAreaJson::ForbidArea>& forbid_areas,
    std::vector<MapAreaJson::CustomArea>& custom_areas,
    std::vector<MapAreaJson::DumpArea>& dump_grass_areas,
    std::vector<int>& delete_custom_areas,
    std::vector<int>& delete_forbid_areas,
    std::vector<int>& delete_remote_forbid_areas,
    std::vector<int>& delete_dump_areas,
    std::vector<MapAreaJson::RegionArea>& region_areas,
    std::vector<MapAreaJson::RidArea>& ridable_areas,
    std::vector<int>& delete_ridable_areas,
    const std::vector<MapAreaJson::EdgeCuttingArea>& edge_cutting_areas,
    const std::vector<int>& delete_edge_cutting_areas,
    std::vector<MapAreaJson::RestoreDefaultParam>& restore_custom_areas,
    std::vector<MapAreaJson::RestoreDefaultParam>& restore_region_areas, 
    std::vector<MapAreaJson::RestoreDefaultParam>& restore_ridable_areas) {
    std::lock_guard<std::mutex> lock(area_mutex_);

    MapAreaJson::MapAreaInfo map_area_info,old_map_area_info;
    GetMapAreaInfo(map_area_info);
    old_map_area_info = map_area_info;
    bool dump_grass_areas_changed = false;  // 操作倒草区域时，需要发送事件给导航
    bool forbid_areas_changed = false;  // 操作禁区区域时，需要发送事件给导航

    // 删除相关ID
    for(auto itor : delete_custom_areas){
        int delete_id = itor;
        for(auto target_element = map_area_info.custom_areas.begin(); target_element != map_area_info.custom_areas.end();){
            auto target_id = target_element->id;
            if(target_id == delete_id){
                target_element = map_area_info.custom_areas.erase(target_element);
            }else{
                ++target_element;
            }
        }
    }

    for(auto itor : delete_forbid_areas){
        int delete_id = itor;
        for(auto target_element = map_area_info.forbid_areas.begin(); target_element != map_area_info.forbid_areas.end();){
            auto target_id = target_element->id;
            if(target_id == delete_id){
                target_element = map_area_info.forbid_areas.erase(target_element);
            }else{
                ++target_element;
            }   
        }
        forbid_areas_changed = true;
    }

    for(auto itor : delete_remote_forbid_areas){
        int delete_id = itor;
        for(auto target_element = map_area_info.remote_forbid_areas.begin(); target_element != map_area_info.remote_forbid_areas.end();){
            auto target_id = target_element->id;
            if(target_id == delete_id){
                target_element = map_area_info.remote_forbid_areas.erase(target_element);
            }
            else{
                ++target_element;
            }
        }
        forbid_areas_changed = true;
    }

    for (auto itor : delete_ridable_areas) {
        int delete_id = itor;
        for (auto target_element = map_area_info.ridable_areas.begin(); target_element != map_area_info.ridable_areas.end();) {
            auto target_id = target_element->id;
            if (target_id == delete_id) {
                LOGI("find delete rid_area id[%d]", delete_id);
                target_element = map_area_info.ridable_areas.erase(target_element);
            } else {
                ++target_element;
            }
        }
    }

    //添加数据
    for(auto area : forbid_areas){
        int id = area.id;
        bool is_find_id = false;

        for(auto& target_element : map_area_info.forbid_areas){
            if(target_element.id == id){
                is_find_id = true;
                target_element = area; // 这里进行更新。主要为了解决修改某个禁区的情况。
                break;
            }
        }

        if(!is_find_id){
            map_area_info.forbid_areas.push_back(area);
        }else{
            LOGI("forbid_areas id is exist, need update. id = %d", id);
        }
        forbid_areas_changed = true;
    }

    for(auto area : ridable_areas){
        int id = area.id;
        bool is_find_id = false;

        for(auto& target_element : map_area_info.ridable_areas){
            if(target_element.id == id){
                is_find_id = true;
                target_element = area; // 这里进行更新。主要为了解决修改某个骑线区的情况。
                break;
            }
        }

        if(!is_find_id){
            map_area_info.ridable_areas.push_back(area);
        }else{
            LOGI("ridable_areas id is exist, need update. id = %d", id);
        }
    }

    for(auto area : custom_areas){
        int id = area.id;
        bool is_find_id = false;

        for(auto &target_element : map_area_info.custom_areas){
            if(target_element.id == id){
                is_find_id = true;
                target_element = area; // 这里进行更新。
                break;
            }
        }

        if(!is_find_id){
            map_area_info.custom_areas.push_back(area);
        }else{
            LOGI("custom_areas id is exist, need update.  id = %d", id);
        }
    }

    for (auto itor : dump_grass_areas) {
        int id = itor.id;
        bool is_find_id = false;

        for (auto &target_element : map_area_info.dump_grass_areas) {
            if (target_element.id == id) {
                is_find_id = true;
                target_element = itor;
                break;
            }
        }

        if (is_find_id == false) {
            map_area_info.dump_grass_areas.push_back(itor);
        }

        LOGI("update dump_grass_areas id = %d", id);
        dump_grass_areas_changed = true;
    }

    for (auto itor : delete_dump_areas) {
        int delete_id = itor;
        for (auto target_element = map_area_info.dump_grass_areas.begin(); target_element != map_area_info.dump_grass_areas.end();) {
            auto target_id = target_element->id;
            if (target_id == delete_id) {
                // 删除倒草区对应的电子桥
                if (target_element->eid >= 0) {
                    LOGD("============remove dump grass id[%d] eid[%d]",delete_id,target_element->eid);
                    nlohmann::json id_json;
                    std::vector<int> vec_id;
                    vec_id.push_back(target_element->eid);
                    id_json["id"] = vec_id;
                    std::string data_json = id_json.dump();
                    EventBusService::Instance()->SendEvent(EV_NAVI_DELETE_EBRIDGE, (char *)data_json.c_str(), data_json.size());
                }
                target_element = map_area_info.dump_grass_areas.erase(target_element);
            } else {
                ++target_element;
            }
        }
        dump_grass_areas_changed = true;
    }

    for(auto area : region_areas){
        bool is_find_id = false;
        int id = SHM_NAVIMAP->GetCurID(area.x,area.y);
        LOGD("region_areas x:%d,y:%d,id:%d", area.x, area.y, id);
        if (id >= 0 && id <= 99) {
            area.id = id;
            for(auto &target_element : map_area_info.region_areas){
                if(target_element.id == id){
                    is_find_id = true;
                    target_element = area; // 这里进行更新。
                    break;
                }
            }
        }
        if(!is_find_id){
            map_area_info.region_areas.push_back(area);
            LOGI("region_areas id need update.  id = %d", id);
        }else{
            LOGI("region_areas id is exist, need update.  id = %d", id);
        }
    } 
    
    // 区域割草模式参数恢复成默认值
    for (auto itor : restore_custom_areas) {
        int restore_id = itor.id;
        for (auto &target_element : map_area_info.custom_areas) {
            if (target_element.id == restore_id) {
                if (itor.restore_default == 1) {
                    LOGI("restore_custom_areas id = %d, restore_default = 1", restore_id);
                    target_element.mow_collect = MapAreaJson::MowPatternParam{1, 2, 400, 1,true};
                } else if (itor.restore_default == 2) {
                    LOGI("restore_custom_areas id = %d, restore_default = 2", restore_id);
                    target_element.mow_sweep = MapAreaJson::MowPatternParam{2, 2, 300, 0, true};
                } else if (itor.restore_default == 3) {
                    LOGI("restore_custom_areas id = %d, restore_default = 3", restore_id);
                    target_element.mow_shred = MapAreaJson::MowPatternParam{1, 1, 400, 1, true};
                }
                break;
            }
        }
    }
    for (auto itor : restore_region_areas) {
        int restore_id = itor.id;
        for (auto &target_element : map_area_info.region_areas) {
            if (target_element.id == restore_id) {
                if (itor.restore_default == 1) {
                    LOGI("restore_region_areas id = %d, restore_default = 1", restore_id);
                    target_element.mow_collect = MapAreaJson::MowPatternParam{1, 2, 400, 1, true};
                } else if (itor.restore_default == 2) {
                    LOGI("restore_region_areas id = %d, restore_default = 2", restore_id);
                    target_element.mow_sweep = MapAreaJson::MowPatternParam{2, 2, 300, 0, true};
                } else if (itor.restore_default == 3) {
                    LOGI("restore_region_areas id = %d, restore_default = 3", restore_id);
                    target_element.mow_shred = MapAreaJson::MowPatternParam{1, 1, 400, 1, true};
                }
                break;
            }
        }
    }
    for (auto itor : restore_ridable_areas) {
        int restore_id = itor.id;
        for (auto &target_element : map_area_info.ridable_areas) {
            if (target_element.id == restore_id) {
                if (itor.restore_default == 1) {
                    LOGI("restore_ridable_areas id = %d, restore_default = 1", restore_id);
                    target_element.mow_collect = MapAreaJson::RidMowPatternParam{1, 2, true};
                } else if (itor.restore_default == 2) {
                    LOGI("restore_ridable_areas id = %d, restore_default = 2", restore_id);
                    target_element.mow_sweep = MapAreaJson::RidMowPatternParam{2, 2, true};
                } else if (itor.restore_default == 3) {
                    LOGI("restore_ridable_areas id = %d, restore_default = 3", restore_id);
                    target_element.mow_shred = MapAreaJson::RidMowPatternParam{1, 1, true};
                }
                break;
            }
        }
    }

    // 判断选中的划区数组是否存在  
    try {    
        std::string active_area = DevModelStatus::active_area();
        nlohmann::json active_area_json = nlohmann::json::parse(active_area); 
        LOGD("active_area_json:%s", active_area_json.dump().c_str()); // 日志打印方式不会有性能影响，经过实测，此处的json数据最多几十个字节；
        auto active_area_array = active_area_json["id"];
        nlohmann::json new_active_area_array;
        new_active_area_array["id"] = nlohmann::json::array();
        bool active_area_change = false;
        for (const auto &it_active :active_area_array) {
            LOGD("it_active:%d", it_active.get<int>());
            bool find_active_ok = false;
            for(const auto &item : delete_custom_areas){
                if (item == it_active) {
                    LOGD("find delete active_area id:%d", it_active.get<int>());
                    active_area_change = true;
                    find_active_ok = true;
                    break;
                }                
            }
            if (find_active_ok == false) {
                new_active_area_array["id"].push_back(it_active.get<int>());
            }
        }
        if (active_area_change == true) {
            LOGD("new_active_area_array:%s", new_active_area_array.dump().c_str());
            DevModelStatus::active_area = new_active_area_array.dump();
        }
    } catch (const std::exception& e) { // 对 nlohmann::json::parse() 返回值进行验证,经实测，解析出错时不会对其它逻辑产生影响；
        LOGE("active_area error[%s] DevModelStatus::active_area[%s]",e.what(),DevModelStatus::active_area().c_str());
    }

    // ---- 处理打边区域 ----
    // 1. 删除
    for (int del_id : delete_edge_cutting_areas) {
        auto it = std::remove_if(map_area_info.edge_cutting_areas.begin(),
                                 map_area_info.edge_cutting_areas.end(),
                                 [del_id](const MapAreaJson::EdgeCuttingArea& area) {
                                     return area.id == del_id;
                                 });
        map_area_info.edge_cutting_areas.erase(it, map_area_info.edge_cutting_areas.end());
    }

    // 2. 添加或更新
    for (const auto& new_area : edge_cutting_areas) {
        bool found = false;
        for (auto& area : map_area_info.edge_cutting_areas) {
            if (area.id == new_area.id) {
                area = new_area;
                found = true;
                break;
            }
        }
        if (!found) {
            map_area_info.edge_cutting_areas.push_back(new_area);
        }
    }
    
    map_area_info.area_id = GetCurrTsStr();
    if (SaveMapAreaInfo(map_area_info) < 0) {
        nlohmann::json root_json = map_area_info;
        std::string buffer = root_json.dump();
        LOGE("SaveMapAreaInfo [%s] failed!!!",buffer.c_str());
        return;
    }

    if (!IsCustomAreaVectorEqual(old_map_area_info.custom_areas, map_area_info.custom_areas)) {
        LOGI("custom_areas changed, send event EV_CUSTOM_AREA_PARAM_CHANGE");
        EventBusService::Instance()->SendEvent(EV_CUSTOM_AREA_PARAM_CHANGE);        
    }

    if (!IsRidAreaVectorEqual(old_map_area_info.ridable_areas, map_area_info.ridable_areas)) {
        LOGI("ridable_areas changed, send event EV_BORDER_PARAM_CHANGE");
        EventBusService::Instance()->SendEvent(EV_BORDER_PARAM_CHANGE);        
    }

    if (!IsRegionAreaVectorEqual(old_map_area_info.region_areas, map_area_info.region_areas)) {
        LOGI("region_areas changed, send event EV_AUTO_AREA_PARAM_CHANGE");
        EventBusService::Instance()->SendEvent(EV_AUTO_AREA_PARAM_CHANGE);        
    }
    
    if (dump_grass_areas_changed) {
        LOGI("dump_grass_areas_changed, send event EV_APP_UPDATE_DUMP_AREA");
        EventBusService::Instance()->SendEvent(EV_APP_UPDATE_DUMP_AREA);
    }

    if (forbid_areas_changed) {
        LOGI("forbid_areas_changed, send event EV_ACTIVE_FORBID_AREA");
        EventBusService::Instance()->SendEvent(EV_ACTIVE_FORBID_AREA);
    }
}

void RemoteMapManager::LoadMapRidAreaToFile(std::vector<MapAreaJson::RidArea> &ridable_areas, std::vector<int>& delete_ridable_area) {
    std::lock_guard<std::mutex> lock(area_mutex_);

    MapAreaJson::MapRidAreaInfo rid_area_info;
    GetMapRidAreaInfo(rid_area_info);

    nlohmann::json root_json_before = rid_area_info;
    std::string buf = root_json_before.dump();
    LOGD("RemoteMapManager::LoadMapRidAreaToFile before rid_area_info[%s]",buf.c_str());

    for (auto itor : delete_ridable_area) {
        int delete_id = itor;
        for (auto target_element = rid_area_info.ridable_areas.begin(); target_element != rid_area_info.ridable_areas.end();) {
            auto target_id = target_element->id;
            if (target_id == delete_id) {
                LOGI("find delete rid_area id[%d]", delete_id);
                target_element = rid_area_info.ridable_areas.erase(target_element);
            } else {
                ++target_element;
            }
        }
    }

    for (auto area : ridable_areas) {
        int id = area.id;
        bool is_find_id = false;

        for (auto &target_element : rid_area_info.ridable_areas) {
            if (target_element.id == id) {
                is_find_id = true;
                target_element = area;
                break;
            }
        }

        if (is_find_id == false) {
            rid_area_info.ridable_areas.push_back(area);
        }
        LOGI("update ridable_areas id = %d", id);
    }

    rid_area_info.area_id = GetCurrTsStr();
    nlohmann::json root_json = rid_area_info;
    // std::string buffer = root_json.dump();
    // LOGD("RemoteMapManager::LoadMapRidAreaToFile after rid_area_info[%s]",buffer.c_str());

    // FileUtils::WriteBinaryFile(AREA_SETTING, buffer.c_str(), strlen(buffer.c_str()));
    rid_area_info = root_json;
    SaveMapRidAreaInfo(rid_area_info);
}

void RemoteMapManager::GetMapAllAreaInfo(std::string& str_map_area_info)
{
    std::lock_guard<std::mutex> lock(area_mutex_);

    MapAreaJson::MapAreaInfo map_area_info;
    GetMapAreaInfo(map_area_info);

    nlohmann::json root_json = map_area_info;
    str_map_area_info = root_json.dump();
}

void RemoteMapManager::GetMapAreaInfo(MapAreaJson::MapAreaInfo& map_area_info)
{    
    if (FileUtils::FileExist(AREA_SETTING) == false) {
        LOGD("%s dont exist,create empty file",AREA_SETTING);
        FileUtils::CreateEmptyFile(AREA_SETTING);
        nlohmann::json root_json = {
            {"remote_forbid_areas", nlohmann::json::array()}, 
            {"forbid_areas", nlohmann::json::array()}, 
            {"custom_areas", nlohmann::json::array()},
            {"dump_grass_areas", nlohmann::json::array()},
            {"ridable_areas", nlohmann::json::array()},
            {"region_areas", nlohmann::json::array()}
        };
        std::string area_info_json = root_json.dump();
        FileUtils::WriteBinaryFile(AREA_SETTING, area_info_json.c_str(), area_info_json.size());
    }

    nlohmann::json root_json;
    try {
        std::ifstream area_file(AREA_SETTING);
        area_file >> root_json;
        area_file.close();
    } catch (nlohmann::json::exception &e) {
        LOGE("parse get remote forbid data error");
        root_json = {{"remote_forbid_areas", nlohmann::json::array()},
                     {"forbid_areas", nlohmann::json::array()}, 
                     {"custom_areas", nlohmann::json::array()}, 
                     {"dump_grass_areas", nlohmann::json::array()}, 
                     {"ridable_areas", nlohmann::json::array()},
                     {"region_areas", nlohmann::json::array()}};
    }

    map_area_info = root_json;
}

int RemoteMapManager::SaveMapAreaInfo(MapAreaJson::MapAreaInfo& map_area_info)
{
    nlohmann::json root_json = map_area_info;
    std::string buffer = root_json.dump();
    LOGD("RemoteMapManager::SaveMapAreaInfo [%s]",buffer.c_str());
    if (FileUtils::WriteBinaryFile(AREA_SETTING, buffer.c_str(), strlen(buffer.c_str())) < 0) {
        LOGE("WriteBinaryFile %s failed!!!",AREA_SETTING);
        return -1;
    }
    // 写完之后回读，确保写入成功；
    char read_buffer[4096] = {0};
    FileUtils::ReadBinaryFile(AREA_SETTING,read_buffer,sizeof(read_buffer));
    if (FileUtils::ReadBinaryFile(AREA_SETTING,read_buffer,sizeof(read_buffer)) < 0) {
        LOGE("ReadBinaryFile %s failed!!!",AREA_SETTING);
        return -1;
    }
    LOGD("RemoteMapManager::SaveMapAreaInfo ReadBinaryFile[%s]",read_buffer);
    
    EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
    return 0;
}

void RemoteMapManager::GetMapRidAreaInfo(MapAreaJson::MapRidAreaInfo& rid_area_info) {
    if (FileUtils::FileExist(AREA_SETTING) == false) {
        LOGD("%s dont exist,create empty file",AREA_SETTING);
        FileUtils::CreateEmptyFile(AREA_SETTING);
        nlohmann::json root_json = {{"ridable_areas", nlohmann::json::array()}};
        std::string area_info_json = root_json.dump();
        FileUtils::WriteBinaryFile(AREA_SETTING, area_info_json.c_str(), area_info_json.size());
    }

    nlohmann::json root_json;
    try {
        std::ifstream area_file(AREA_SETTING);
        area_file >> root_json;
        LOGD("RemoteMapManager::GetMapRidAreaInfo root_json:%s",root_json.dump().c_str());
        if (!root_json.contains("ridable_areas"))
        {
            root_json["ridable_areas"] = nlohmann::json::array();
        }
        
        auto j = root_json["ridable_areas"];  
        LOGD("RemoteMapManager::GetMapRidAreaInfo ridable_areas:%s",j.dump().c_str());

        area_file.close();
    } catch (nlohmann::json::exception &e) {
        LOGE("parse get rid_area data error");
        root_json["ridable_areas"] = nlohmann::json::array();
    }

    rid_area_info = root_json;
}

void RemoteMapManager::SaveMapRidAreaInfo(MapAreaJson::MapRidAreaInfo& rid_area_info){
    if (FileUtils::FileExist(AREA_SETTING) == false) {
        LOGD("%s dont exist,create empty file",AREA_SETTING);
        FileUtils::CreateEmptyFile(AREA_SETTING);
        nlohmann::json root_json = rid_area_info;
        std::string area_info_json = root_json.dump();
        FileUtils::WriteBinaryFile(AREA_SETTING, area_info_json.c_str(), area_info_json.size());
    }    

    nlohmann::json root_json;
    std::ifstream area_file(AREA_SETTING);
    area_file >> root_json;    
    LOGD("RemoteMapManager::SaveMapRidAreaInfo root_json:%s",root_json.dump().c_str());
    nlohmann::json j = rid_area_info;
    root_json["ridable_areas"] = j["ridable_areas"] ;
    LOGD("RemoteMapManager::SaveMapRidAreaInfo ridable_areas:%s",root_json.dump().c_str());
    std::string buffer = root_json.dump();
    FileUtils::WriteBinaryFile(AREA_SETTING, buffer.c_str(), strlen(buffer.c_str()));
}

void RemoteMapManager::GetMapAllRidAreaInfo(std::string& str_map_rid_area_info) {
    std::lock_guard<std::mutex> lock(area_mutex_);

    MapAreaJson::MapRidAreaInfo map_rid_area_info;
    GetMapRidAreaInfo(map_rid_area_info);

    nlohmann::json root_json = map_rid_area_info;
    str_map_rid_area_info = root_json.dump();
}

void RemoteMapManager::LoadMapDumpAreaToFile(std::vector<MapAreaJson::DumpArea>& dump_grass_areas, std::vector<int>& delete_dump_areas) {
    std::lock_guard<std::mutex> lock(area_mutex_);

    MapAreaJson::MapAreaInfo map_area_info;
    GetMapAreaInfo(map_area_info);

    for (auto itor : dump_grass_areas) {
        int id = itor.id;
        bool is_find_id = false;

        for (auto &target_element : map_area_info.dump_grass_areas) {
            if (target_element.id == id) {
                is_find_id = true;
                target_element = itor;
                break;
            }
        }

        if (is_find_id == false) {
            map_area_info.dump_grass_areas.push_back(itor);
        }

        LOGI("update dump_grass_areas id = %d", id);
    }

    for (auto itor : delete_dump_areas) {
        int delete_id = itor;
        for (auto target_element = map_area_info.dump_grass_areas.begin(); target_element != map_area_info.dump_grass_areas.end();) {
            auto target_id = target_element->id;
            if (target_id == delete_id) {
                // 删除倒草区对应的电子桥
                if (target_element->eid >= 0) {
                    LOGD("============remove dump grass id[%d] eid[%d]",delete_id,target_element->eid);
                    nlohmann::json id_json;
                    std::vector<int> vec_id;
                    vec_id.push_back(target_element->eid);
                    id_json["id"] = vec_id;
                    std::string data_json = id_json.dump();
                    EventBusService::Instance()->SendEvent(EV_NAVI_DELETE_EBRIDGE, (char *)data_json.c_str(), data_json.size());
                }
                target_element = map_area_info.dump_grass_areas.erase(target_element);
            } else {
                ++target_element;
            }
        }
    }

    map_area_info.area_id = GetCurrTsStr();
    SaveMapAreaInfo(map_area_info);
}

bool RemoteMapManager::BuildMapFilePacket() {
    std::scoped_lock lock(map_mutex_, area_mutex_);
    if (SHM_NAVIMAP->ExistRemoteMap() == false) {
        LOGE("map don`t exist");
        return false;
    }

    MapData map_data;
    if (SHM_NAVIMAP->getRemoteMapFromShm(map_data) == false) {
        LOGE("getRemoteMapFromShm failed");
        return false;
    }

    std::string file_path = BLUETOOTH_MAP_DIR;
    if (FileUtils::FileExist(file_path)== false) {
        LOGE("map %s don`t exist", file_path.c_str());
        return false;
    }

    int size = FileUtils::GetFileSize(file_path);

    std::vector<uint8_t> source_buffer;
    source_buffer.resize(size);

    if (FileUtils::ReadBinaryFile(file_path.c_str(), (uint8_t *)source_buffer.data(), source_buffer.size()) <= 0) {
        LOGE("ReadBinaryFile %s failed", file_path.c_str());
        return false;
    }

    LdBleMapProtocolHead map_head;
    MapParam map_param      = map_data.GetMapParam();
    uint8_t *data_ptr       = (uint8_t *)source_buffer.data();
    uint16_t *data_ptr16    = (uint16_t *)(data_ptr + 1);
    map_head.header_len     = sizeof(map_head);
    map_head.version        = MAP_PROTOCOL_VERSION;
    map_head.contour_count  = data_ptr[0];
    map_head.total_pos      = data_ptr16[0];
    map_head.total_size     = sizeof(map_head) + size - sizeof(uint8_t) - sizeof(uint16_t);
    map_head.width          = map_data.Width();
    map_head.height         = map_data.Height();
    map_head.resolution     = map_param.resolution_;
    map_head.x_min          = map_param.x_min_;
    map_head.y_min          = map_param.y_min_;
    map_head.map_id         = map_param.GetId();

    std::vector<uint8_t> exten_buffer;
    exten_buffer.resize(sizeof(map_head) + size - sizeof(uint8_t) - sizeof(uint16_t));
    memcpy(exten_buffer.data(), &map_head, sizeof(map_head));
    memcpy(exten_buffer.data() + sizeof(map_head), (uint8_t *)(source_buffer.data() + sizeof(uint8_t) + sizeof(uint16_t)), size - sizeof(uint8_t) - sizeof(uint16_t));

    LOGD("map_head param:header_len[%d],version[%d],contour_count[%d],total_pos[%d],total_size[%d],map_id[%lld]", 
        map_head.header_len,map_head.version,map_head.contour_count,map_head.total_pos,map_head.total_size,map_head.map_id);

    if (FileUtils::WriteBinaryFile(EXTENSION_BLUETOOTH_MAP_DIR, exten_buffer.data(), static_cast<int32_t>(exten_buffer.size())) == static_cast<int32_t>(exten_buffer.size())) {
        LOGW("map %s save success", EXTENSION_BLUETOOTH_MAP_DIR);
        return true;
    }

    return false;
}

bool RemoteMapManager::BuildBridgeFilePacket() {
    std::scoped_lock lock(map_mutex_, area_mutex_);
    if (SHM_NAVIMAP->ExistRemoteMap() == false) {
        LOGE("map don`t exist");
        return false;
    }

    MapData map_data;
    if (SHM_NAVIMAP->getRemoteMapFromShm(map_data) == false) {
        LOGE("getRemoteMapFromShm failed");
        return false;
    }

    std::string file_path = BLUETOOTH_BRIDGE_DIR;
    if (FileUtils::FileExist(file_path)== false) {
        LOGE("bridge %s don`t exist", file_path.c_str());
        return false;
    }

    int size = FileUtils::GetFileSize(file_path);

    std::vector<uint8_t> source_buffer;
    source_buffer.resize(size);

    if (FileUtils::ReadBinaryFile(file_path.c_str(), (uint8_t *)source_buffer.data(), source_buffer.size()) < 0) {
        LOGE("ReadBinaryFile %s failed", file_path.c_str());
        return false;
    }

    LdBleBridgeProtocolHead bridge_head;
    MapParam map_param          = map_data.GetMapParam();
    uint8_t *data_ptr           = (uint8_t *)source_buffer.data();
    uint16_t *data_ptr16        = (uint16_t *)(data_ptr + 1);
    int file_size               = sizeof(bridge_head) + size - sizeof(uint8_t) - sizeof(uint16_t);
    bridge_head.header_len      = sizeof(bridge_head);
    bridge_head.version         = BRIDGE_PROTOCOL_VERSION;
    bridge_head.bridge_count    = data_ptr[0];
    bridge_head.total_pos       = data_ptr16[0];
    bridge_head.total_size      = file_size;
    bridge_head.map_id          = map_param.GetId();

    std::vector<uint8_t> exten_buffer;
    exten_buffer.resize(file_size);
    memcpy(exten_buffer.data(), &bridge_head, sizeof(bridge_head));
    memcpy(exten_buffer.data() + sizeof(bridge_head), (uint8_t *)(source_buffer.data() + sizeof(uint8_t) + sizeof(uint16_t)), size - sizeof(uint8_t) - sizeof(uint16_t));

    LOGD("bridge_head param:header_len[%d],version[%d],bridge_count[%d],total_pos[%d],total_size[%d],map_id[%lld]", 
        bridge_head.header_len,bridge_head.version,bridge_head.bridge_count,bridge_head.total_pos,bridge_head.total_size,bridge_head.map_id);

    if (FileUtils::WriteBinaryFile(EXTENSION_BLUETOOTH_BRIDGE_DIR, exten_buffer.data(), static_cast<int32_t>(exten_buffer.size())) == static_cast<int32_t>(exten_buffer.size())) {
        LOGW("bridge %s save success", EXTENSION_BLUETOOTH_BRIDGE_DIR);
        return true;
    }

    return false;
}

bool RemoteMapManager::BuildIotMapTarGz(bool ignore_map_file) {
    if (ignore_map_file == false && (BuildMapFilePacket() == false || BuildBridgeFilePacket() == false)) {
        LOGE("BuildMapFilePacket or BuildBridgeFilePacket failed");
        return false;
    }

    if (FileUtils::FileExist(AREA_SETTING)) {
        std::string command = "cp " + std::string(AREA_SETTING) + " " + USERDATA_MP_DATA_DIR;
        system(command.c_str());
    }

    if (FileUtils::FileExist(TIMING_CONFIG)) {
        std::string command = "cp " + std::string(TIMING_CONFIG) + " " + USERDATA_MP_DATA_DIR;
        system(command.c_str());
    }

    std::scoped_lock lock(map_mutex_, area_mutex_);
    std::string build_command = "cd " + std::string(USERDATA_MP_DATA_DIR) + " && tar -zcvf map.tar.gz iot_map.bin iot_bridge.bin area_setting.json time_setting.json";
    system(build_command.c_str());

    LOGD("BuildIotMapTarGz success");

    return true;
}

std::string RemoteMapManager::GetAreaId() {
    MapAreaJson::MapAreaInfo map_area_info;
    GetMapAreaInfo(map_area_info);

    return map_area_info.area_id;
}

void RemoteMapManager::NaviUpdateParam(void) {
    // shm 里没有地图（mpnav 尚未发布或加载失败）时不做重算和落盘：
    // 此时 GetCurID 全部返回 -1，会把 region_areas 过滤成空并持久化，造成划区丢失
    MapData map_data;
    if (PathUtil::Instance()->GetMapData(map_data) == false || map_data.GetId() == 0) {
        LOGE("NaviUpdateParam: no map in shm, skip update");
        return;
    }

    MapAreaJson::MapAreaInfo map_area_info;
    RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);

    // 1. 收集有效点（重新计算 id）
    std::vector<MapAreaJson::RegionArea> valid_areas;
    for (const auto& area : map_area_info.region_areas) {
        int new_id = SHM_NAVIMAP->GetCurID(area.x, area.y);
        LOGD("x:%d,y:%d,new_id:%d, old_id:%d", area.x, area.y, new_id, area.id);
        if (new_id >= 0 && new_id <= 99) {
            MapAreaJson::RegionArea new_area = area;
            new_area.id = new_id;
            valid_areas.push_back(new_area);
        }
    }

    // 2. 去重（保留第一个出现的相同 id）
    std::vector<MapAreaJson::RegionArea> unique_areas;
    for (const auto& area : valid_areas) {
        bool duplicate = false;
        for (const auto& exist : unique_areas) {
            if (exist.id == area.id && (exist.x != area.x || exist.y != area.y)) {
                duplicate = true;
                LOGD("duplicate id %d, discard (x=%d,y=%d)", area.id, area.x, area.y);
                break;
            }
        }
        if (!duplicate) {
            unique_areas.push_back(area);
        }
    }

    // 3. 更新时间戳
    char area_time_str[32] = {0};
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(area_time_str, sizeof(area_time_str), "%02d%02d%02d%02d%02d%02d",
             t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
             t->tm_hour, t->tm_min, t->tm_sec);

    map_area_info.region_areas = unique_areas;
    map_area_info.area_id = std::string(area_time_str);

    // 4. 保存
    RemoteMapManager::Instance()->SaveMapAreaInfo(map_area_info);

    if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
        FileParamInfo::cur_used_area_id = map_area_info.area_id;
        LOGD("FileParamInfo::cur_used_area_id = %s", FileParamInfo::cur_used_area_id().c_str());
        FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
    } else {
        LOGE("NaviUpdateRidableBorderParam build iot map tar gz failed");
    }
}

void RemoteMapManager::NaviUpdateRidableBorderParam(){
    MapAreaJson::MapAreaInfo map_area_info;
    RemoteMapManager::Instance()->GetMapAreaInfo(map_area_info);

    std::vector<uint32_t> invalid_ride_ids;
    if (SHM_NAVIMAP->GetInvalidRideIds(invalid_ride_ids) == false) {
        return;
    }

    // 判断骑线区域无效id
    auto ridable_areas = map_area_info.ridable_areas;
    std::vector<MapAreaJson::RidArea> tmp;
    for(auto area : ridable_areas){
        int id = area.id;
        LOGD("search_id:%d", id);
        bool is_invalid = false;  
        for (int i = 0; i < static_cast<int>(invalid_ride_ids.size()); i++) {
            if (invalid_ride_ids[i] == static_cast<unsigned int>(id)) {
                LOGD("find id:%d", invalid_ride_ids[i]);
                is_invalid = true;
                break;
            }
        }  
        if (is_invalid == false) {
            tmp.push_back(area);
        }    
    }

    char area_time_str[32] = {0};
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(area_time_str, sizeof(area_time_str), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    map_area_info.area_id = std::string(area_time_str);
    map_area_info.ridable_areas = tmp;
    RemoteMapManager::Instance()->SaveMapAreaInfo(map_area_info);

    if (RemoteMapManager::Instance()->BuildIotMapTarGz() == true) {
        FileParamInfo::cur_used_area_id = map_area_info.area_id; // 避免上报的area_id与文件里的不一致；
        LOGD("FileParamInfo::cur_used_area_id = %s",FileParamInfo::cur_used_area_id().c_str());
        FileParamInfo::sub_area_state = UPLOAD_IN_PROGRESS;
    } else {
        LOGE("NaviUpdateRidableBorderParam build iot map tar gz failed");
    }
}