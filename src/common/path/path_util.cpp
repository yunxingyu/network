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
#include "LDPathManager.h"
#include <fstream>
#include <filesystem>
#include <cstring>
#include <cstdint>
#include <nlohmann/json.hpp>

#define  MOW_RECORD_PATH_DIR "/mnt/UDISK/mow_record"  //割草记录文件存储位置
#define  MOW_MAP_PATH_DIR "/mnt/UDISK/mow_map"  //割草记录文件存储位置

namespace fs = std::filesystem;

bool PathUtil::GetPathData(uint32_t increment, MowPath &buffer, uint32_t &pos, bool is_new_path) {

    bool bret = true;
    // 获取全量路径点
    if (increment <= 0) {
        return SHM_PATH->GetAllPathPoint(buffer);
    }

    MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }
#if 0  // 把这个先屏蔽。防止出现下桩后一直不画路径的情况。
    if (mow_path_.path_len == pos) {
        return false;
    }
#endif 
    if (mow_path_.path_len <= 0) {
        return false;
    }

    // 新路径
    if (mow_path_.path_len < increment) {
        pos = 0;
    }

    if (mow_path_.path_len < pos) {
        pos = 0;
    }

    int32_t total_path_len = mow_path_.path_len;
    if (is_new_path) {
        if (SHM_PATH->GetPathPoint(increment, mow_path_) == false) {
            return false;
        } else {
            buffer = mow_path_;
            pos = total_path_len;
        }
    } else {
        std::vector<Point2D>::const_iterator First = mow_path_.path_points.begin() + pos; // 找到第二个迭代器
        std::vector<Point2D>::const_iterator Second;

        if (mow_path_.path_len <= (pos + increment)) {
            Second = mow_path_.path_points.end(); // 找到第三个迭代器
            pos = mow_path_.path_len;
            bret = false; // 最后一个包
        } else {
            Second = mow_path_.path_points.begin() + (pos + increment); // 找到第三个迭代器
            pos = pos + increment;
        }
        buffer.path_points.assign(First, Second);
        buffer.path_id = mow_path_.path_id;
        buffer.path_len = buffer.path_points.size();
    }

    return bret;
}

void PathUtil::ParsePathData(MowPath& mow_path, uint32_t start_pos, std::string& str_path)
{
    int32_t head_len = sizeof(file_data_head_t);
    int path_len = mow_path.path_len * sizeof(Point2D);

    // LOGD("ParsePathData path_len:%d", mow_path.path_len);
    // int end_id = mow_path.path_len - 1;
    // LOGD("ParsePathData point_x:%d, point_y:%d", mow_path.path_points[end_id].x, mow_path.path_points[end_id].y);

    file_data_head_t s3_file_head;
    s3_file_head.header_len     = head_len;
    s3_file_head.pack_index     = 0;
    s3_file_head.pack_max       = mow_path.path_len; // 有效路径点数
    s3_file_head.data_len       = path_len;     // 有效点数所占字节数单位B
    s3_file_head.time_stamp     = NowMs();
    s3_file_head.angle          = 0;
    s3_file_head.start_pos      = start_pos; // 起始点位 0[全部]
    s3_file_head.path_id        = mow_path.path_id;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    std::vector<char> lz4_buffer;
    lz4_buffer.resize(total_len);
    
    memcpy(lz4_buffer.data(), &s3_file_head, head_len);
    memcpy(lz4_buffer.data() + head_len, (const char *)mow_path.path_points.data(), mow_path.path_len * sizeof(Point2D));
    
    std::vector<char> base64_buffer;
    base64_buffer.resize(total_len * 2);
    base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());

    str_path = base64_buffer.data(); // 返回base64编码后的数据
}

void PathUtil::ParseHistoryPath(MowPath& mow_path, uint32_t start_pos, std::vector<char>& buffer, uint64_t& buffer_len)
{
    int32_t head_len = sizeof(file_data_head_t);
    int path_len = mow_path.path_len * sizeof(Point2D);

    file_data_head_t s3_file_head;
    s3_file_head.header_len     = head_len;
    s3_file_head.pack_index     = 0;
    s3_file_head.pack_max       = mow_path.path_len; // 有效路径点数
    s3_file_head.data_len       = path_len;     // 有效点数所占字节数单位B
    s3_file_head.time_stamp     = NowMs();
    s3_file_head.angle          = 0;
    s3_file_head.start_pos      = start_pos; // 起始点位 0[全部]
    s3_file_head.path_id        = mow_path.path_id;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    buffer.clear();
    buffer.resize(total_len);
    
    memcpy(buffer.data(), &s3_file_head, head_len);
    memcpy(buffer.data() + head_len, (const char *)mow_path.path_points.data(), mow_path.path_len * sizeof(Point2D));

    buffer_len = total_len;
}

bool PathUtil::GetMowRecordData(nlohmann::json& root_json, std::string str_time, int mode)
{
    ModMowRecordFb mow_record_fb;
    if (mode == 1) {
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_ZONE_MOW_STATUS_FB, &mow_record_fb);
    } else {
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_GLOBAL_MOW_STATUS_FB, &mow_record_fb);
    }
    //DevShmObj::dev_mod_shm.GetModByID(MOD_ID_MOW_RECORD, &mow_record_fb);
    ModFusionPoseFb fusion_pose_fb;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_FUSION_POSE_FB, &fusion_pose_fb);

    mow_record_data mow_record;
    mow_record.pos              = Pose2D(fusion_pose_fb.trans_x / 1000.0f, fusion_pose_fb.trans_y / 1000.0f, fusion_pose_fb.yaw / 1000.0f);
    mow_record.sn               = MachineInfo::dev_sn;
   // mow_record.mow_cnt          = mow_record.mow_cnt + 1;
    mow_record.mow_cnt          = mow_record_fb.recharge_times + 1; // devlop分支是这样的
    mow_record.mowing_progress  = 100;
    mow_record.charge_time      = 0;
    mow_record.finish_cause     = 1;
    mow_record.mow_time         = mow_record_fb.mow_time;
    mow_record.mowing_area      = mow_record_fb.mow_area;
    mow_record.charge_cnt       = mow_record_fb.recharge_times;
    mow_record.start_cause      = mow_record_fb.start_reason;
    mow_record.mow_mode         = mode;//mow_record_fb.mow_type;
    mow_record.map_name         = str_time + "_map.txt";
    mow_record.path_name        = str_time + "_path.txt";
    mow_record.area_name        = str_time + "_area.txt";

    uint64_t start_time     = mow_record_fb.start_time;
    tm *utc_tm              = gmtime((const time_t *)&start_time); 

    mow_record.rtc.Year     = utc_tm->tm_year + 1900 - 2000;
    mow_record.rtc.Month    = utc_tm->tm_mon + 1;
    mow_record.rtc.Date     = utc_tm->tm_mday;
    mow_record.rtc.Hours    = utc_tm->tm_hour;
    mow_record.rtc.Minutes  = utc_tm->tm_min;
    mow_record.rtc.Seconds  = utc_tm->tm_sec;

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

    // 记录结束时间
    nlohmann::json end_tm;
    if (mow_record_fb.end_time > 1) {
        auto utc_end_tm = gmtime((const time_t *)&mow_record_fb.end_time);
        end_tm["year"] = utc_end_tm->tm_year + 1900 - 2000;
        end_tm["month"] = utc_end_tm->tm_mon + 1;
        end_tm["date"] = utc_end_tm->tm_mday;
        end_tm["hour"] = utc_end_tm->tm_hour;
        end_tm["min"] = utc_end_tm->tm_min;
        end_tm["sec"] = utc_end_tm->tm_sec;
    }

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
    mow_record_data["area_name"]        = mow_record.area_name.c_str();
    mow_record_data["pos"]              = pos;
    mow_record_data["tm"]               = rtc;
    mow_record_data["end_tm"]           = end_tm;

    // 将mow_record_data添加到根对象中
    root_json["mow_record_data"] = mow_record_data;
    return true;
}

bool PathUtil::GetMapData(MapData& map_data)
{
    return SHM_NAVIMAP->getRemoteMapFromShm(map_data);
}

bool PathUtil::GetRemoteMapArea(uint32_t &area)
{
    uint32_t map_area_temp = 0;
    bool ret = SHM_NAVIMAP->GetRemoteMapArea(map_area_temp);
    area = int(map_area_temp * 0.05f * 0.05f);
    return ret;
}

void PathUtil::ParseMapData(MapData& map_data, uint64_t path_id, std::vector<char>& buffer, uint64_t& buffer_len)
{
    uint32_t map_len = map_data.MapSize();
    MapParam map_param = map_data.GetMapParam();
    uint32_t has_one = 0;
    for (uint32_t i = 0; i < map_len; i++) {
        if (map_data.GetMapDataPtr()[i] != 0) {
            has_one++;
        }
    }
    LOGD("one has:%u,map_len:%u,map_id:%lu,width:%u,height:%u,resolution::%f",has_one, map_len, map_data.GetId(), map_data.Width(), map_data.Height(), map_data.GetMapParam().resolution_);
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

    int32_t lz4_out_len = LZ4_compress_default((const char *)map_data.GetMapDataPtr(), (char *)(buffer.data() + head_len + info_len), map_len, new_size);
    buffer_len = lz4_out_len + head_len + info_len;

    if (FileUtils::WriteBinaryFile(IOT_MAP_FILE_DIR, buffer.data(), static_cast<int32_t>(buffer_len)) == static_cast<int32_t>(buffer_len)) {
        LOGW("GetRemoteMapArea save success");

        // 压缩：地图和电子桥文件压缩，一块上传
        if (FileUtils::FileExist(ELEC_BRIDGE_FILE_DIR)) {
            char command[512] = {0};
            snprintf(command, sizeof(command), "cp %s %s", ELEC_BRIDGE_FILE_DIR, MNT_UDISK_MP_DATA);
            system(command);
            memset(command, 0, sizeof(command));

            snprintf(command, sizeof(command), "cd %s && tar -zcvf map.tar.gz map.txt elec_bridge.json", MNT_UDISK_MP_DATA);
            system(command);
        } else {
            // iot兜底操作
            char command[512] = {0};
            snprintf(command, sizeof(command), "cd %s && tar -zcvf map.tar.gz map.txt", MNT_UDISK_MP_DATA);
            system(command);
        }
    }
}

void PathUtil::ParseMapData()
{
    std::string map_file = "/oem/mowpack_2/bin/map_24217HGE001A0020.txt";

    int data_len = FileUtils::GetFileSize(map_file.c_str());
    if (data_len <= 0) {
        LOGD("file size is 0");
        return;
    }

    std::vector<char> buffer;
    buffer.resize(data_len);
    FileUtils::ReadBinaryFile(map_file.c_str(), buffer.data(), data_len);

    int head_len = sizeof(file_data_head_t);
    int info_len = sizeof(MapParam);

    int lz4_out_len = data_len-head_len-info_len;
    int new_size = 19804;

    file_data_head_t s3_file_head_1;
    memcpy(&s3_file_head_1, buffer.data(), head_len);

    // s3_file_head.header_len     = head_len + info_len;
    //     s3_file_head.pack_index     = head_len;
    //     s3_file_head.pack_max       = info_len;
    //     s3_file_head.data_len       = map_len;
    //     s3_file_head.time_stamp     = NowMs();
    //     s3_file_head.angle          = 0;
    //     s3_file_head.start_pos      = 0;
    //     s3_file_head.path_id        = path_id;
    LOGD("head_len:%d,info_len:%d,map_len:%u,new_size:%d", s3_file_head_1.pack_index, s3_file_head_1.pack_max, s3_file_head_1.data_len, s3_file_head_1.header_len);

    MapParam map_param_1;
    memcpy((void*)(&map_param_1), buffer.data() + head_len, info_len);

    uint8_t map_data_1[new_size] = {0};
    int32_t map_len_1 = LZ4_decompress_safe((const char *)(buffer.data() + head_len + info_len), (char *)map_data_1, lz4_out_len, new_size);

    LOGD("%d, %d", map_len_1, new_size);
    //     int width_;
    // int height_;
    // float resolution_;
    // float x_min_;
    // float y_min_;
    LOGD("id:%llu, width: %d, height: %d, x_min:%f, y_min:%f", map_param_1.GetId(), map_param_1.width_, map_param_1.height_, map_param_1.x_min_, map_param_1.y_min_);
        
}

bool PathUtil::GetMowPathData(uint32_t increment, std::string& str_path) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    static MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }

    uint32_t total_pos_old = mow_path_.path_len, total_pos_new = 0, cur_send_pos_old = 0, cur_send_pos_new = 0;
    uint32_t total_pos = total_pos_old;
    if (last_start_pos + last_send_pos == total_pos) {
        return false;
    }

    if (SHM_PATH->GetPathPoint(increment, mow_path_) == false) {
        return false;
    }

    // 这里对路径进行降采样
    MowPath pathTemp;
    LDSpace::PathDownsamplingMowPath(mow_path_, pathTemp);
    {
        // std::lock_guard<std::mutex> lock(mMutexMowPath_);
        mow_path_ = pathTemp;
        total_pos_new = mow_path_.path_len;
    }

    cur_send_pos_old = mow_path_.path_len;
    cur_send_pos_new = mow_path_.path_len;
    uint32_t cur_send_pos = cur_send_pos_old;  

    uint32_t all_path_len = mow_path_.path_len;
    uint32_t cur_start_pos = (total_pos <= increment) ? 0 : total_pos - mow_path_.path_len; // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数
    LOGI("total_pos_old[%d]-total_pos_new[%d], cur_send_pos_old[%d]-cur_send_pos_new[%d], last_start_pos[%d],cur_start_pos[%d],cur_send_pos[%d]", 
        total_pos_old, total_pos_new, cur_send_pos_old, cur_send_pos_new, last_start_pos, cur_start_pos, cur_send_pos);

    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return false;
    }
    LOGD("total_pos:%d,last_start_pos:%d,cur_start_pos:%d",total_pos, last_start_pos, cur_start_pos);

    int32_t head_len = sizeof(file_data_head_t);
    int path_len = all_path_len * sizeof(Point2D);
    file_data_head_t s3_file_head;
    s3_file_head.header_len     = head_len;
    s3_file_head.pack_index     = 0;
    s3_file_head.pack_max       = all_path_len; // 有效路径点数
    s3_file_head.data_len       = path_len;     // 有效点数所占字节数单位B
    s3_file_head.time_stamp     = NowMs();
    s3_file_head.angle          = 0;
    s3_file_head.start_pos      = cur_start_pos; // 起始点位 0[全部]
    s3_file_head.path_id        = mow_path_.path_id;
    last_start_pos = s3_file_head.start_pos;
    last_send_pos = s3_file_head.pack_max;
    // 使用std::vector来存储合并后的数据
    // size_t total_len = head_len + path_len;
    // std::vector<char> lz4_buffer;
    // std::vector<char> base64_buffer;
    // lz4_buffer.resize(total_len);
    // base64_buffer.resize(total_len * 2);
    // memcpy(lz4_buffer.data(), &s3_file_head, head_len);
    // memcpy(lz4_buffer.data() + head_len, (const char *)mow_path_.path_points.data(), path_len);
    // LOGI("head_len:%d, all_path_len:%d, path_len:%d, total_len:%d, path_id:%ld", head_len, all_path_len, path_len, total_len, s3_file_head.path_id);

    std::vector<char> lz4_buffer;
    std::vector<char> base64_buffer;
    LDSpace::LDPath_v1 newPath;
    LDSpace::PathConversion(s3_file_head, mow_path_.path_points, 0, newPath);
    LDSpace::SerializationPath(newPath, lz4_buffer);
    int oldPtSize = mow_path_.path_points.size();
    int newPtSize = newPath.vecPt.size();
    int lz4size = lz4_buffer.size();
    LOGD("GlobalPathConversion. cur_start_pos:%d PointCount:[%d] -> [%d]. lz4size:[%d] ", cur_start_pos, oldPtSize, newPtSize, lz4size);
    size_t total_len = sizeof(LDSpace::file_data_head_t_v1) + (newPath.vecPt.size() * sizeof(LDSpace::Point2D_v1));
    LOGD("total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld ", total_len,
         newPath.head.point_size, newPath.head.path_point_count, newPath.head.start_pos, newPath.head.phi, newPath.head.path_id);
    base64_buffer.clear();
    base64_buffer.resize(total_len * 2);

    base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());
    str_path = base64_buffer.data();
    return true;
}

bool PathUtil::GetZonePathData(uint32_t increment, std::string& str_path) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    static MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }

    uint32_t total_pos_old = mow_path_.path_len, total_pos_new = 0, cur_send_pos_old = 0, cur_send_pos_new = 0; 
    uint32_t total_pos = total_pos_old;
    if (SHM_PATH->GetPathPoint(increment, mow_path_) == false) {
        return false;
    }

    // 这里对路径进行降采样
    MowPath pathTemp;
    LDSpace::PathDownsamplingMowPath(mow_path_, pathTemp);
    {
        // std::lock_guard<std::mutex> lock(mMutexMowPath_);
        mow_path_ = pathTemp;
        total_pos_new = mow_path_.path_len;
    }   

    cur_send_pos_old = mow_path_.path_len;
    cur_send_pos_new = mow_path_.path_len;
    uint32_t all_path_len = mow_path_.path_len;
    if (last_start_pos + last_send_pos == total_pos) {
        return false;
    }

    uint32_t cur_start_pos = (total_pos <= increment) ? 0 : total_pos - mow_path_.path_len; // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数
    LOGI("total_pos_old[%d]-total_pos_new[%d], cur_send_pos_old[%d]-cur_send_pos_new[%d], last_start_pos[%d],cur_start_pos[%d]", 
        total_pos_old, total_pos_new, cur_send_pos_old, cur_send_pos_new, last_start_pos, cur_start_pos);
  
    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return false;
    }
    LOGD("total_pos:%d,last_start_pos:%d,cur_start_pos:%d",total_pos, last_start_pos, cur_start_pos);

    int32_t head_len = sizeof(file_data_head_t);
    int path_len = all_path_len * sizeof(Point2D);
    file_data_head_t s3_file_head;
    s3_file_head.header_len     = head_len;
    s3_file_head.pack_index     = 0;
    s3_file_head.pack_max       = all_path_len; // 有效路径点数
    s3_file_head.data_len       = path_len;     // 有效点数所占字节数单位B
    s3_file_head.time_stamp     = NowMs();
    s3_file_head.angle          = 0;
    s3_file_head.start_pos      = cur_start_pos; // 起始点位 0[全部]
    s3_file_head.path_id        = mow_path_.path_id;
    last_start_pos = s3_file_head.start_pos;
    last_send_pos = s3_file_head.pack_max;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    std::vector<char> lz4_buffer;
    std::vector<char> base64_buffer;
    // lz4_buffer.resize(total_len);
    // base64_buffer.resize(total_len * 2);
    // memcpy(lz4_buffer.data(), &s3_file_head, head_len);
    // memcpy(lz4_buffer.data() + head_len, (const char *)mow_path_.path_points.data(), path_len);
    // LOGI("head_len:%d, all_path_len:%d, path_len:%d, total_len:%d, path_id:%ld", head_len, all_path_len, path_len, total_len, s3_file_head.path_id);

    LDSpace::LDPath_v1 newPath;
    LDSpace::PathConversion(s3_file_head, mow_path_.path_points, 0, newPath); // 先降采样
    LDSpace::SerializationPath(newPath, lz4_buffer); // 再序列化
    int oldPtSize = mow_path_.path_points.size();
    int newPtSize = newPath.vecPt.size();
    int lz4size = lz4_buffer.size();
    LOGD("ZonePathConversion. PointCount:[%d] -> [%d]. lz4size:%d ", oldPtSize, newPtSize, lz4size);
    total_len = sizeof(LDSpace::file_data_head_t_v1) + (newPath.vecPt.size() * sizeof(LDSpace::Point2D_v1));
    LOGD("total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld ", total_len,
         newPath.head.point_size, newPath.head.path_point_count, newPath.head.start_pos, newPath.head.phi, newPath.head.path_id);
    base64_buffer.clear();
    base64_buffer.resize(total_len * 2);

    base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());
    str_path = base64_buffer.data();
    return true;
}


bool PathUtil::GetBleMowPathData(uint32_t increment, std::string& str_path) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    static MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }
    uint32_t total_pos = mow_path_.path_len;
    if (SHM_PATH->GetPathPoint(increment, mow_path_) == false) {
        return false;
    }
    if (last_start_pos + last_send_pos == total_pos) {
        return false;
    }

    uint32_t cur_start_pos = (total_pos <= increment) ? 0 : total_pos - mow_path_.path_len; // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数
    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return false;
    }

    uint32_t cur_send_pos       = mow_path_.path_len;
    uint32_t headlen            = sizeof(mow_path_head);
    uint32_t datalen            = cur_send_pos * sizeof(Point2D);
    mow_path_head app_mow_head_;
    app_mow_head_.header_len    = headlen;
    app_mow_head_.data_len      = datalen;
    app_mow_head_.total_pos     = cur_send_pos;
    app_mow_head_.start_pos     = cur_start_pos;
    app_mow_head_.path_id       = mow_path_.path_id;

    LOGD("PushMowPath: path_id[%ld],last_start:%d,cur_start:%d,last_send:%d,cur_send:%d,headlen:%d,datalen:%d,totallen:%d",
        mow_path_.path_id, last_start_pos, cur_start_pos, last_send_pos, cur_send_pos, headlen, datalen, headlen + datalen);

    std::vector<char> global_buffer;
    global_buffer.resize(headlen + datalen);
    memcpy(global_buffer.data(), &app_mow_head_, headlen);
    memcpy(global_buffer.data() + headlen, mow_path_.path_points.data(), datalen);

    last_start_pos = cur_start_pos;
    last_send_pos  = cur_send_pos;
    str_path.assign(global_buffer.data(), global_buffer.size());
    return true;
}

bool PathUtil::GetBleZonePathData(uint32_t increment, std::string& str_path) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    static MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }
    uint32_t total_pos = mow_path_.path_len;
    if (SHM_PATH->GetPathPoint(increment, mow_path_) == false) {
        return false;
    }
    if (last_start_pos + last_send_pos == total_pos) {
        return false;
    }

    uint32_t cur_start_pos = (total_pos <= increment) ? 0 : total_pos - mow_path_.path_len; // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数
    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return false;
    }

    uint32_t cur_send_pos       = mow_path_.path_len;
    uint32_t headlen            = sizeof(mow_path_head);
    uint32_t datalen            = cur_send_pos * sizeof(Point2D);
    mow_path_head app_mow_head_;
    app_mow_head_.header_len    = headlen;
    app_mow_head_.data_len      = datalen;
    app_mow_head_.total_pos     = cur_send_pos;
    app_mow_head_.start_pos     = cur_start_pos;
    app_mow_head_.path_id       = mow_path_.path_id;

    LOGD("PushMowPath: path_id[%ld],last_start:%d,cur_start:%d,last_send:%d,cur_send:%d,headlen:%d,datalen:%d,totallen:%d",
        mow_path_.path_id, last_start_pos, cur_start_pos, last_send_pos, cur_send_pos, headlen, datalen, headlen + datalen);

    std::vector<char> global_buffer;
    global_buffer.resize(headlen + datalen);
    memcpy(global_buffer.data(), &app_mow_head_, headlen);
    memcpy(global_buffer.data() + headlen, mow_path_.path_points.data(), datalen);

    last_start_pos = cur_start_pos;
    last_send_pos  = cur_send_pos;
    str_path.assign(global_buffer.data(), global_buffer.size());
    return true;
}

bool PathUtil::GetIfAccAvailable(bool &can_acc)
{
    return SHM_NAVIMAP->GetIfAccAvailable(can_acc);
}

bool PathUtil::GetHistoryPathData() {
    MowPath mow_path;
    std::vector<char> totalpath_buffer;
    if (SHM_PATH->GetAllPathPoint(mow_path) == false) {
        LOGE("GetAllPathPoint failed");
        return false;
    }

    uint32_t cur_send_pos       = mow_path.path_len;
    int32_t head_len            = sizeof(file_data_head_t);
    int path_len                = cur_send_pos * sizeof(Point2D);
    file_data_head_t s3_file_head;
    s3_file_head.header_len     = head_len;
    s3_file_head.pack_index     = 0;
    s3_file_head.pack_max       = cur_send_pos; // 有效路径点数
    s3_file_head.data_len       = path_len;     // 有效点数所占字节数单位B
    s3_file_head.start_pos      = 0; // 起始点位 0[全部]
    s3_file_head.time_stamp     = NowMs();
    s3_file_head.angle          = 0;
    s3_file_head.path_id        = mow_path.path_id;

    LDSpace::LDPath_v1 newPath;
    LDSpace::PathConversion(s3_file_head, mow_path.path_points, 0, newPath);
    LDSpace::SerializationPath(newPath, totalpath_buffer);
    int oldPtSize = mow_path.path_points.size();
    int newPtSize = newPath.vecPt.size();
    int lz4size = totalpath_buffer.size();  
    LOGD("HistoryPathConversion. PointCount:[%d] -> [%d]. lz4size:%d ", oldPtSize, newPtSize, lz4size);
    int32_t total_len = sizeof(LDSpace::file_data_head_t_v1) + (newPath.vecPt.size() * sizeof(LDSpace::Point2D_v1));
    LOGD("total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld ",total_len,
        newPath.head.point_size,newPath.head.path_point_count,newPath.head.start_pos,newPath.head.phi,newPath.head.path_id);

    if (FileUtils::WriteBinaryFile(IOT_PATH_FILE_DIR, totalpath_buffer.data(), total_len) == total_len) {
        LOGW("GetHistoryPathData save success");
        return true;
    }
    return false;
}

