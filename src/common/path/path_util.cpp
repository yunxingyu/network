#include "path_util.h"
#include "shm_path.h"
#include "shm_navi_map.h"
#include "base64_encode.h"
#include "lz4.h"
#include "file_utils.h"
#include "default_config.h"
#include "ld_log.h"
#include "data_common.h"
#include "dev_shm.h"
#include "dev_param_info.h"
#include "machine_info.h"
#include <fstream>
#include <filesystem>

#define  MAP_EDGE_PATH_FILE "/tmp/run/config/map_edge_path.bin"
#define  MOW_RECORD_PATH_DIR "/mnt/UDISK/mow_record"  //割草记录文件存储位置
#define  MOW_MAP_PATH_DIR "/mnt/UDISK/mow_map"  //割草记录文件存储位置

namespace fs = std::filesystem;

bool PathUtil::GetTaskPathData(uint32_t increment, std::string& buffer, uint32_t& pos, uint64_t& path_id)
{
    MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }

    uint32_t total_path_len = mow_path_.path_len;
    uint32_t cur_start_pos = 0;
    if(increment > 0){
        
        if(pos == total_path_len){
            return false;
        }
        if(pos + increment == total_path_len){
            pos = mow_path_.path_len;
            return false;
        }

        if (SHM_PATH->GetPathPoint(increment, mow_path_) == false) {
            return false;
        }

        LOGD("total_path_len:%d, increment:%d, pos:%d", total_path_len, increment, pos);
        
        pos = total_path_len - mow_path_.path_len;
        cur_start_pos = (total_path_len - mow_path_.path_len) <=0 ? 0 : (total_path_len - mow_path_.path_len) ;
    }

    int32_t head_len = sizeof(file_data_head_t);
    //超限问题？
    int path_len = mow_path_.path_len * sizeof(Point2D);
    file_data_head_t s3_file_head;
    s3_file_head.header_len     = head_len;
    s3_file_head.pack_index     = 0;
    s3_file_head.pack_max       = mow_path_.path_len; // 有效路径点数
    s3_file_head.data_len       = path_len;     // 有效点数所占字节数单位B
    s3_file_head.time_stamp     = NowMs();
    s3_file_head.angle          = 0;
    s3_file_head.start_pos      = cur_start_pos; // 起始点位 0[全部]
    s3_file_head.path_id        = mow_path_.path_id;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    std::vector<char> lz4_buffer;
    lz4_buffer.resize(total_len);
    
    memcpy(lz4_buffer.data(), &s3_file_head, head_len);
    memcpy(lz4_buffer.data() + head_len, (const char *)mow_path_.path_points.data(), mow_path_.path_len * sizeof(Point2D));
    
    std::vector<char> base64_buffer;
    base64_buffer.resize(total_len * 2);
    base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());

    buffer = base64_buffer.data(); // 返回base64编码后的数据
    return true;
}

bool PathUtil::GetPathData(uint32_t increment, MowPath& buffer, uint32_t& pos, bool is_new_path)
{
    // LOGD("PathUtil::GetPathData: increment:%d pos:%d is_new_path:%d", increment, pos, is_new_path);
    bool bret = true; 
    if(increment == 0){
        return false;
    }

    MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }

    if(mow_path_.path_len <= pos){
        return false;
    }

    if(is_new_path){
        if (SHM_PATH->GetPathPoint(increment, buffer) == false) {

            return false;
        }else{
            pos = mow_path_.path_len;
        }
    }else{
        std::vector<Point2D>::const_iterator First = mow_path_.path_points.begin() + pos; // 找到第二个迭代器
        std::vector<Point2D>::const_iterator Second;

        if(mow_path_.path_len <= (pos + increment)){
            Second = mow_path_.path_points.end(); // 找到第三个迭代器
            pos = mow_path_.path_len;
            bret = false; // 最后一个包
        }else{
            Second = mow_path_.path_points.begin() + (pos + increment); // 找到第三个迭代器
            pos = pos + increment;
        }
        buffer.path_points.assign(First,Second);
        buffer.path_id = mow_path_.path_id;
        buffer.path_len = buffer.path_points.size() * sizeof(Point2D);
    }

    // for(size_t i = 0; i < buffer.path_points.size(); i++){
    //     LOGD("pos %d, path_len %d, path_points[%d].x:%d, path_points[%d].y:%d , path_points[%d].phi:%d",pos, buffer.path_len, i, buffer.path_points[i].x, i, buffer.path_points[i].y, i, buffer.path_points[i].phi);
    // }
    return bret;
}

bool PathUtil::GetMowRecordData(nlohmann::json& root_json, std::string str_time)
{
    ModMowRecordFb mow_record_fb;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_MOW_RECORD, &mow_record_fb);
    ModFusionPoseFb fusion_pose_fb;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_FUSION_POSE_FB, &fusion_pose_fb);

    mow_record_data mow_record;
    mow_record.pos              = Pose2D(fusion_pose_fb.trans_x / 1000.0f, fusion_pose_fb.trans_y / 1000.0f, fusion_pose_fb.yaw / 1000.0f);
    mow_record.sn               = MachineInfo::dev_sn;
    mow_record.mow_cnt          = mow_record.mow_cnt + 1;
    mow_record.mowing_progress  = 100;
    mow_record.charge_time      = 0;
    mow_record.finish_cause     = 1;
    mow_record.mow_time         = mow_record_fb.mow_time;
    mow_record.mowing_area      = mow_record_fb.mow_area;
    mow_record.charge_cnt       = mow_record_fb.recharge_times;
    mow_record.start_cause      = mow_record_fb.start_reason;
    mow_record.mow_mode         = mow_record_fb.mow_type;
    mow_record.map_name         = str_time + "map.txt";
    mow_record.path_name        = str_time + "path.txt";
    
    nlohmann::json pos;
    pos["x"]        = mow_record.pos.x;
    pos["y"]        = mow_record.pos.y;
    pos["angle"]    = 0;
    nlohmann::json rtc;
    rtc["year"]     = mow_record.rtc.Year;
    rtc["month"]    = mow_record.rtc.Month;
    rtc["date"]     = mow_record.rtc.Date;
    rtc["weekday"]  = mow_record.rtc.WeekDay;
    rtc["hour"]     = mow_record.rtc.Hours;
    rtc["min"]      = mow_record.rtc.Minutes;
    rtc["sec"]      = mow_record.rtc.Seconds;
    rtc["rtc"]      = mow_record.rtc.power;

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
    mow_record_data["map_name"]         = mow_record.map_name.c_str();
    mow_record_data["path_name"]        = mow_record.path_name.c_str();
    mow_record_data["pos"]              = pos;
    mow_record_data["tm"]               = rtc;

    // 将mow_record_data添加到根对象中
    root_json["mow_record_data"] = mow_record_data;
    return true;
}

bool PathUtil::GetRemoteMapData(std::vector<char>& buffer, uint64_t& buffer_len, uint64_t path_id)
{
    MapData map_data_; // 获取地图数据
    int32_t ret = SHM_NAVIMAP->getRemoteMapFromShm(map_data_);
    LOGD("map data get ret = %d", ret);
    if (ret) {
        uint32_t map_len = map_data_.MapSize();
        MapParam map_param = map_data_.GetMapParam();
        uint32_t has_one = 0;
        for (uint32_t i = 0; i < map_len; i++) {
            if (map_data_.GetMapDataPtr()[i] != 0) {
                has_one++;
            }
        }
        LOGD("one has:%u,map_len:%u,map_id:%lu,width:%u,height:%u,resolution::%f",has_one, map_len, map_data_.GetId(), map_data_.Width(), map_data_.Height(), map_data_.GetMapParam().resolution_);
        LOGD("id:%d,x_min:%f,y_min:%f", map_param.GetId(), map_param.x_min_, map_param.y_min_);
 
        int32_t head_len = sizeof(file_data_head_t);
        int32_t info_len = sizeof(MapParam);
        size_t new_size = (map_len + info_len + head_len);
        file_data_head_t s3_file_head;
        s3_file_head.header_len     = head_len + info_len;
        s3_file_head.pack_index     = head_len;
        s3_file_head.pack_max       = info_len;
        s3_file_head.data_len       = map_len;
        s3_file_head.time_stamp     = NowMs();
        s3_file_head.angle          = 0;
        s3_file_head.start_pos      = 0;
        s3_file_head.path_id        = path_id;

        // std::vector<char> map_buffer;
        LOGD("head_len:%d,info_len:%d,map_len:%u,new_size:%d", head_len, info_len, map_len, new_size);
        buffer.clear();
        buffer.resize(new_size);
        memcpy(buffer.data(), &s3_file_head, head_len);
        memcpy(buffer.data() + head_len, &map_param, info_len);

        int32_t lz4_out_len = LZ4_compress_default((const char *)map_data_.GetMapDataPtr(), (char *)(buffer.data() + head_len + info_len), map_len, new_size);
        buffer_len = lz4_out_len + head_len + info_len;
        return true;
    }
    return false;
}

bool PathUtil::SaveMowRecordData(std::string mow_report_time)
{
    LOGI("PathUtil::LoadMowRecordData====");
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    if(!fs::exists(mow_record_dir)){
        fs::create_directory(mow_record_dir);
    }

    // 写入割草记录数据
    nlohmann::json mow_record_json;
    GetMowRecordData(mow_record_json, mow_report_time); // 获取割草记录数据
    std::string mow_data = mow_record_json.dump();
    std::string mow_record_file = mow_record_dir + "/" + "record_data_" + mow_report_time + ".txt";
    if (FileUtils::FileExist(mow_record_file.c_str()) == false) {
        FileUtils::CreateEmptyFile(mow_record_file.c_str());
        FileUtils::WriteBinaryFile(mow_record_file.c_str(), mow_data.c_str(), mow_data.length());
    }else{
        FileUtils::WriteBinaryFile(mow_record_file.c_str(), mow_data.c_str(), mow_data.length());
    }

    // 写入割草路径数据
    std::string str_path_data;
    uint64_t path_id;
    uint32_t pos = 0;
    if(GetTaskPathData(0, str_path_data, pos, path_id))
    {
        std::string mow_record_path_file = mow_record_dir + "/" + mow_report_time + "_path.txt";
        if (FileUtils::FileExist(mow_record_path_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(mow_record_path_file.c_str());
            FileUtils::WriteBinaryFile(mow_record_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }else{
            FileUtils::WriteBinaryFile(mow_record_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }
    }

    // 写入割草地图数据
    std::vector<char> map_buffer;
    uint64_t map_len;
    if(GetRemoteMapData(map_buffer, map_len, path_id))
    {
        std::string mow_record_map_file = mow_record_dir + "/" + mow_report_time + "_map.txt";

        if (FileUtils::FileExist(mow_record_map_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(mow_record_map_file.c_str());
            FileUtils::WriteBinaryFile(mow_record_map_file.c_str(), map_buffer.data(), map_len);
        }else{
            FileUtils::WriteBinaryFile(mow_record_map_file.c_str(), map_buffer.data(), map_len);
        }
    }
    return true;
}

void PathUtil::DeleteMowRecordData()
{
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    if(!fs::exists(mow_record_dir)){
        fs::create_directory(mow_record_dir);
    }else{
        fs::remove_all(mow_record_dir);
    }

    fs::create_directory(mow_record_dir);
}

bool PathUtil::SaveMapData(uint64_t& path_id)
{
    std::string map_path_dir = MOW_MAP_PATH_DIR;
    if(!fs::exists(map_path_dir)){
        fs::create_directory(map_path_dir);
    }

    // 写入割草地图数据
    uint64_t t_path_id = 0;
    uint32_t pos = 0;
    std::string str_path_data;
    if(GetTaskPathData(0, str_path_data, pos, t_path_id)){
        std::string map_path_file = map_path_dir + "/path_" + MachineInfo::dev_sn + ".txt";
        if (FileUtils::FileExist(map_path_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(map_path_file.c_str());
            FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }else{
            FileUtils::WriteBinaryFile(map_path_file.c_str(), str_path_data.c_str(), str_path_data.size());
        }
    }
    path_id = t_path_id;

    std::vector<char> map_buffer;
    uint64_t map_len;
    if(GetRemoteMapData(map_buffer, map_len, path_id)){
        std::string map_data_file = map_path_dir + "/map_" + MachineInfo::dev_sn + ".txt";
        if (FileUtils::FileExist(map_data_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(map_data_file.c_str());
            FileUtils::WriteBinaryFile(map_data_file.c_str(), map_buffer.data(), map_len);
        }else{
            FileUtils::WriteBinaryFile(map_data_file.c_str(), map_buffer.data(), map_len);
        }
    }else{
        return false;
    }
    return true;
}

void PathUtil::DeleteMapData()
{
    std::string map_path_dir = MOW_MAP_PATH_DIR;
    if(!fs::exists(map_path_dir)){
        fs::create_directory(map_path_dir);
    }

    std::string map_path_file = map_path_dir + "/path_" + MachineInfo::dev_sn + ".txt";
    std::string map_data_file = map_path_dir + "/map_" + MachineInfo::dev_sn + ".txt";

    if (FileUtils::FileExist(map_path_file.c_str()) == true) {
        FileUtils::RemoveFile(map_path_file.c_str());
    }

    if (FileUtils::FileExist(map_data_file.c_str()) == true) {
        FileUtils::RemoveFile(map_data_file.c_str());
    }
}

bool PathUtil::SaveRemoteForbidData()
{
    MowPath forbid_path_; // 获取禁止区域
    if (SHM_PATH->GetForbidPathPoint(forbid_path_) == false) {
        LOGE("GetForbidPathPoint fail\n");
        return false;
    }

    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == false) {
        FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
        std::string area_info_json = "{\"forbid_areas\":[]}";
        LOGD("Area set:%s", area_info_json.c_str());
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }

    nlohmann::json root_json;
    try{
        std::ifstream area_file(REMOTE_FORBID_AREA);
        area_file >> root_json;
        area_file.close();
    }catch (nlohmann::json::parse_error& e){
        LOGE("parse get remote forbid data error");
        return false;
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
    LOGI("%s", buffer.c_str());
    FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, buffer.c_str(), strlen(buffer.c_str()));
    return true;
}

void PathUtil::ClearRemoteForbidData()
{
    if (FileUtils::FileExist(REMOTE_FORBID_AREA) == false) {
        FileUtils::CreateEmptyFile(REMOTE_FORBID_AREA);
        std::string area_info_json = "{\"forbid_areas\":[]}";
        LOGD("Area set:%s", area_info_json.c_str());
        FileUtils::WriteBinaryFile(REMOTE_FORBID_AREA, area_info_json.c_str(), area_info_json.size());
    }
}

void PathUtil::GetRemoteForbidData(nlohmann::json& root_json)
{
    std::string str_data;
    try{
        std::ifstream area_file(REMOTE_FORBID_AREA);
        area_file >> str_data;
        area_file.close();

        if(str_data.empty()){
            return;
        }
        root_json = nlohmann::json::parse(str_data);

    }catch (nlohmann::json::parse_error& e){
        LOGE("parse get remote forbid data error");
        return;
    }
}

bool PathUtil::GetForbidData(nlohmann::json& root_json)
{
    std::string str_data;
    try{
        std::ifstream area_file(AREA_SETTING);
        area_file >> str_data;
        area_file.close();

        if(str_data.empty()){
            return false;
        }
        root_json = nlohmann::json::parse(str_data);
    }catch (nlohmann::json::parse_error& e){
        LOGE("parse get forbid data error: %s", str_data);
        return false;
    }
    return true;
}