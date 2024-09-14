#include "remote_map_manager.h"
#include <filesystem>
#include <fstream>
#include "shm_navi_map.h"
#include "shm_path.h"
#include "path_util.h"
#include "file_utils.h"
#include "ld_log.h"
#include "file_param_info.h"

#define  MOW_MAP_PATH_DIR "/mnt/UDISK/mow_map"  //地图文件文件缓存存储位置

namespace fs = std::filesystem;

void RemoteMapManager::OnInit()
{
    bool is_map_null = false;
    MapData map_data;
    if(PathUtil::Instance()->GetMapData(map_data) == false){
        LOGE("form shm get map data failed!");
        cur_map_id_ = 0;
        cur_map_path_id_ = 0;
        is_map_null = true;
        return;
    }

    uint64_t map_id = map_data.GetId();
    uint64_t map_size = map_data.MapSize();
    LOGD("RemoteMapManager::OnInit(): map id is %llu, path_size id is %llu", map_id, map_size);
    if(map_id == 0){
        LOGE("shm map id is 0!");
        cur_map_id_ = 0;
        cur_map_path_id_ = 0;
        is_map_null = true;
        return;
    }

    if(is_map_null == true){
        DeleteMap();
    }

    if(FileParamInfo::cur_used_map_id().empty()){
        std::string str_map_id = std::to_string(map_id);
        FileParamInfo::cur_used_map_id = str_map_id;
    }

    PathUtil::Instance()->ParseMapData();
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
    std::scoped_lock lock(map_mutex_, forbid_mutex_, area_mutex_);
    LOGD("RemoteMapManager::DeleteMap()");

    cur_map_id_ = 0;
    cur_map_path_id_ = 0;
    // 清空缓存区文件
    LOGD("RemoteMapManager::DeleteMap(): DELETED MAP_PATH");
    std::string map_data_dir = MOW_MAP_PATH_DIR;
    if(fs::exists(map_data_dir)){
        fs::remove_all(map_data_dir);
    }

    std::string area_info_json = "{\"custom_areas\":[],\"forbid_areas\":[]}";
    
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

    // 清空缓存区文件
    std::string map_data_dir = MOW_MAP_PATH_DIR;
    if(fs::exists(map_data_dir)){
        fs::remove_all(map_data_dir);
    }

    fs::create_directory(map_data_dir);
    std::string map_path = map_data_dir + "/" + std::to_string(map_id);

    fs::create_directory(map_path);

    // 获取路径数据
    MowPath mow_path;
    uint32_t start_pos = 0;
    if(!PathUtil::Instance()->GetPathData(0, mow_path, start_pos, false)){
        cur_map_path_id_ = 0;
        LOGE("form shm get path data failed!");
        return true;
    }

    if(mow_path.path_len == 0){
        cur_map_path_id_ = 0;
        LOGE("path len is 0!");
        return true;
    }

    cur_map_path_id_ = mow_path.path_id;
    std::string str_path_data;
    PathUtil::Instance()->ParsePathData(mow_path, 0, str_path_data);
    // 写入到缓存区
    std::string map_path_file = map_path + "/path_" + std::to_string(map_id) + ".txt";
    if (FileUtils::FileExist(map_path_file.c_str()) == false) {
        FileUtils::CreateEmptyFile(map_path_file.c_str());
        FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
    }else{
        FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
    }

    return true;
}

bool RemoteMapManager::LoadShmMapForbidToFile()
{
    std::lock_guard<std::mutex> lock(forbid_mutex_);

    MowPath forbid_path_; // 获取禁止区域
    if (SHM_PATH->GetForbidPathPoint(forbid_path_) == false) {
        LOGE("GetForbidPathPoint fail\n");
        return false;
    }

    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == false) {
        FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
        std::string area_info_json = "{\"forbid_areas\":[]}";
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }

    nlohmann::json root_json;
    try{
        std::ifstream area_file(REMOTE_FORBID_AREA);
        area_file >> root_json;
        area_file.close();
    }catch (nlohmann::json::parse_error& e){
        LOGE("parse get remote forbid data error");
        root_json = {{"forbid_areas", nlohmann::json::array()}};
    }

    //获取id
    int max_id = 0;
    if(root_json.contains("forbid_areas")){
        nlohmann::json remote_forbid_json = root_json["forbid_areas"];
        if(remote_forbid_json.is_array()){
            int size = remote_forbid_json.size();
            if(size > 0){
                max_id = remote_forbid_json[size - 1]["id"].get<int>();
            }
        }
    }

    //载入禁区数据
    nlohmann::json vertex_json;
    for(auto& path_point: forbid_path_.path_points){
        nlohmann::json vertex_pos;
        vertex_pos.push_back(path_point.x);
        vertex_pos.push_back(path_point.y);

        vertex_json.push_back(vertex_pos);
    }

    nlohmann::json forbid_json;
    forbid_json["type"] = "remote_forbid";
    forbid_json["id"] = max_id + 1;
    forbid_json["vertexs"] = vertex_json;

    root_json["forbid_areas"].push_back(forbid_json);

    std::string buffer = root_json.dump();
    FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, buffer.c_str(), strlen(buffer.c_str()));

    return true;
}

bool RemoteMapManager::SaveMapAreaToFile(std::string str_area_info)
{
    std::lock_guard<std::mutex> lock(area_mutex_);

    if (FileUtils::FileExist(AREA_SETTING) == true) {
        if (FileUtils::RemoveFile(AREA_SETTING) == false) {
            LOGE("remove %s fail", AREA_SETTING);
            return false;
        }
    }
    if (FileUtils::CreateEmptyFile(AREA_SETTING) == false) {
        LOGE("create %s fail", AREA_SETTING);
        return false;
    }

    int len = str_area_info.length();
    if(FileUtils::WriteBinaryFile(AREA_SETTING, str_area_info.c_str(), len) != len){
        return false;
    }
    return true;
}

bool RemoteMapManager::GetPathAndMapInfo(std::string& str_path_data, std::vector<char>& map_buffer, uint64_t& map_buffer_len)
{
    std::lock_guard<std::mutex> lock(map_mutex_);

    uint64_t map_id = -1;
    uint64_t path_id = 0;
    MapData map_data;
    if(PathUtil::Instance()->GetMapData(map_data) == false){
        LOGE("form shm get map data failed!");
    }
    map_id = map_data.GetId();
    if(map_id == 0){
        return false;
    }

    std::string root_dir = MOW_MAP_PATH_DIR;
    std::string map_path = root_dir + "/" + std::to_string(map_id);
    if(fs::exists(map_path)){

        std::filesystem::directory_iterator dir_itor(map_path);
        for (auto& ite : dir_itor)
        {
            if (ite.status().type() == std::filesystem::file_type::regular) //is file
            {
                std::string file_name = ite.path().extension().string();
                
                if(file_name.find("path_") == 0){
                    std::string str_path_id = file_name.substr(5, file_name.length() - 5);
                    path_id = std::stoull(str_path_id);

                    std::ifstream file(ite.path().string().c_str());
                    std::stringstream buffer;
                    buffer << file.rdbuf(); // 读取整个文件内容到buffer
                    str_path_data = buffer.str(); // 将读取的内容转换为字符串
                    file.close();
                }
            }
        }
    }

    PathUtil::Instance()->ParseMapData(map_data, path_id, map_buffer, map_buffer_len);
    return true;
}

void RemoteMapManager::GetForbidInfo(std::string& str_forbid_info)
{
    std::lock_guard<std::mutex> lock(forbid_mutex_);

    std::ifstream file(REMOTE_FORBID_AREA);
    std::stringstream buffer;
    buffer << file.rdbuf(); // 读取整个文件内容到buffer
    str_forbid_info = buffer.str(); // 将读取的内容转换为字符串
    file.close();
}

void RemoteMapManager::GetAreaInfo(std::string& str_area_info)
{
    std::lock_guard<std::mutex> lock(area_mutex_);

    std::ifstream file(AREA_SETTING);
    std::stringstream buffer;
    buffer << file.rdbuf(); // 读取整个文件内容到buffer
    str_area_info = buffer.str(); // 将读取的内容转换为字符串
    file.close();
}