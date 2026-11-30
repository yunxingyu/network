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
#include "dev_model_status.h"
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
        auto ret = SHM_PATH->GetAllPathPoint(buffer);
        LogCoordinate(buffer,std::string("GetPathData increment <= 0 SHM_PATH->GetAllPathPoint"));
        LOGE("SHM_PATH->GetAllPathPoint ret[%d]",ret ? 1 : 0);
        return ret;
    }
    
    MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        LOGE("SHM_PATH->GetAllPathPoint ret[false]");
        return false;
    }
    LogCoordinate(mow_path_,std::string("GetPathData SHM_PATH->GetAllPathPoint"));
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
            LOGE("SHM_PATH->GetPathPoint ret[false]");
            return false;
        } else {
            buffer = mow_path_;
            pos = total_path_len;
        }
        LogCoordinate(mow_path_,std::string("GetPathData is_new_path SHM_PATH->GetPathPoint"));
    } else {
        std::vector<Point2DForShow>::const_iterator First = mow_path_.path_points.begin() + pos; // 找到第二个迭代器
        std::vector<Point2DForShow>::const_iterator Second;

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
        LogCoordinate(buffer,std::string("GetPathData not_new_path"));
    }

    return bret;
}

void PathUtil::ParsePathData(MowPath& mow_path, uint32_t start_pos, std::string& str_path)
{
    int32_t head_len = sizeof(LdPathDataHead);
    int path_len = mow_path.path_len * sizeof(Point2DForShow);

    // LOGD("ParsePathData path_len:%d", mow_path.path_len);
    // int end_id = mow_path.path_len - 1;
    // LOGD("ParsePathData point_x:%d, point_y:%d", mow_path.path_points[end_id].x, mow_path.path_points[end_id].y);

    LdPathDataHead s3_file_head;
    s3_file_head.head_len       = head_len;
    s3_file_head.version        = LD_PATH_DATA_HEAD_VERSION;
    s3_file_head.point_size     = sizeof(Point2DForShow);
    s3_file_head.total_pos      = mow_path.path_len;
    s3_file_head.start_pos      = start_pos;
    s3_file_head.path_id        = mow_path.path_id;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    std::vector<char> lz4_buffer;
    lz4_buffer.resize(total_len);
    
    memcpy(lz4_buffer.data(), &s3_file_head, head_len);
    memcpy(lz4_buffer.data() + head_len, (const char *)mow_path.path_points.data(), mow_path.path_len * sizeof(Point2DForShow));
    
    std::vector<char> base64_buffer;
    base64_buffer.resize(total_len * 2);
    base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());

    str_path = base64_buffer.data(); // 返回base64编码后的数据
}

void PathUtil::ParseHistoryPath(MowPath& mow_path, uint32_t start_pos, std::vector<char>& buffer, uint64_t& buffer_len)
{
    int32_t head_len = sizeof(LdPathDataHead);
    int path_len = mow_path.path_len * sizeof(Point2DForShow);

    LdPathDataHead s3_file_head;
    s3_file_head.head_len       = head_len;
    s3_file_head.version        = LD_PATH_DATA_HEAD_VERSION;
    s3_file_head.point_size     = sizeof(Point2DForShow);
    s3_file_head.total_pos      = mow_path.path_len;
    s3_file_head.start_pos      = start_pos;
    s3_file_head.path_id        = mow_path.path_id;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    buffer.clear();
    buffer.resize(total_len);
    
    memcpy(buffer.data(), &s3_file_head, head_len);
    memcpy(buffer.data() + head_len, (const char *)mow_path.path_points.data(), mow_path.path_len * sizeof(Point2DForShow));

    buffer_len = total_len;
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

bool PathUtil::GetMowPathData(uint32_t increment, std::string& str_path) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    static MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        // LOGE("PathUtil::GetMowPathData SHM_PATH->GetAllPathPoint failed!!!");
        return false;
    }
    uint32_t total_pos_old = mow_path_.path_len;
    LogCoordinate(mow_path_,std::string("GetMowPathData SHM_PATH->GetAllPathPoint"));

    MowPath pathTemp;
    LDSpace::PathDownsamplingMowPath(mow_path_, pathTemp);
    {
        mow_path_ = pathTemp;
    }

    uint32_t total_pos = mow_path_.path_len;
    // if (last_start_pos + last_send_pos == total_pos) { // 这里会导致机器静止不动时没有上报curpath；
    //     return false;
    // }
    // LogCoordinate(mow_path_,std::string("GetMowPathData PathDownsamplingMowPath"));
    MowPath mow_path_new = mow_path_;
    if (GetPathPoint(increment, mow_path_, mow_path_new) == false) {
        LOGE("PathUtil::GetMowPathData GetPathPoint failed!!!");
        return false;
    }
    
    uint32_t total_pos_new = mow_path_new.path_len;
    mow_path_ = mow_path_new;
    // LogCoordinate(mow_path_,std::string("GetMowPathData GetPathPoint"));
    uint32_t cur_send_pos = mow_path_.path_len;
    uint32_t cur_start_pos = (total_pos <= increment) ? 0 : total_pos - mow_path_.path_len; // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数

    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        // LOGE("PathUtil::GetMowPathData last_start_pos[%lu] == cur_start_pos[%lu] !!!",last_start_pos,cur_start_pos);
        return false;
    }
    LOGD("total_pos:%d,total_pos_old:%d,total_pos_new:%d,last_start_pos:%d,last_send_pos:%d,cur_start_pos:%d,cur_send_pos:%d,shmpath_len:%d",
        total_pos, total_pos_old, total_pos_new, last_start_pos, last_send_pos, cur_start_pos, cur_send_pos, sizeof(Point2DForShow));

    LogCoordinate(mow_path_,std::string("GetMowPathData"));

    int32_t head_len = sizeof(LdPathDataHead);
    // int path_len = all_path_len * sizeof(Point2DForShow);
    LdPathDataHead s3_file_head;
    s3_file_head.head_len       = head_len;
    s3_file_head.version        = LD_PATH_DATA_HEAD_VERSION;
    s3_file_head.point_size     = sizeof(Point2DForShow);
    s3_file_head.total_pos      = cur_send_pos;
    s3_file_head.start_pos      = cur_start_pos;
    s3_file_head.path_id        = mow_path_.path_id;
    last_start_pos = s3_file_head.start_pos;
    last_send_pos = s3_file_head.total_pos;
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
    LDSpace::LDPath_v2 newPath{0};
    if (!LDSpace::PathConversion(s3_file_head, mow_path_.path_points, newPath)) {
        LOGE("LDSpace::PathConversion failed!!!");
        return false;
    }
    
    LDSpace::SerializationPath(newPath, lz4_buffer);
    int oldPtSize = mow_path_.path_points.size();
    int newPtSize = newPath.vecPt.size();
    int lz4size = lz4_buffer.size();
    LOGD("GlobalPathConversion. cur_start_pos:%d PointCount:[%d] -> [%d]. lz4size:[%d] ", cur_start_pos, oldPtSize, newPtSize, lz4size);
    size_t total_len = sizeof(LdPathDataHead) + (newPath.vecPt.size() * sizeof(LDSpace::Point2DForShow_v2));
    LOGD("total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld ", total_len,
         newPath.head.point_size, newPath.head.total_pos, newPath.head.start_pos, newPath.head.phi, newPath.head.path_id);
    base64_buffer.clear();
    base64_buffer.resize(total_len * 2);

    base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());
    str_path = base64_buffer.data();

    // last_start_pos = newPath.head.start_pos;
    // last_send_pos = newPath.head.total_pos;
    return true;
}

void PathUtil::LogCoordinate(MowPath& mow_path, const std::string& tag) {
    static uint32_t last_path_len = 0;
    static uint64_t last_path_id = 0;
    static std::string last_tag;
    
    if (DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::IDLE ||
        DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::PAUSE ||
        DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::CHARGE ||
        DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::SLEEP ||
        DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::DORMANT ||
        DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::CAMERA_CLEANING ||
        DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::SHUTDOWN) {
        return;
    }
    LOGD("[%s]path_id[%lu],path_len[%lu]\n",tag.c_str(),mow_path.path_id,mow_path.path_len);

    // 减少重复打印：路径长度、ID 和 tag 均未变化时跳过
    if (last_path_len == mow_path.path_len && last_path_id == mow_path.path_id && last_tag == tag) {
        return;
    }
    last_path_len = mow_path.path_len;
    last_path_id = mow_path.path_id;
    last_tag = tag;

    const size_t total_points = mow_path.path_points.size();
    const size_t max_points_to_print = 20; // 只打印最新的20个点，不需要打印所有点坐标，减少日志打印；
    // 计算起始索引：只取最后 max_points_to_print 个点
    const size_t start_idx = (total_points > max_points_to_print) ? (total_points - max_points_to_print) : 0;
    const size_t points_to_print = total_points - start_idx;

    std::string buf;
    buf.reserve(points_to_print * 20);   // 预分配，每个点约 20 字符

    for (size_t i = start_idx; i < total_points; ++i) {
        const auto& p = mow_path.path_points[i];
        buf += "(" + std::to_string(p.x) + ',' +
               std::to_string(p.y) + ',' +
               std::to_string(p.phi) + ',' +
               std::to_string(static_cast<int>(p.type)) + "), ";
    }
    // 去掉末尾多余的 ", "
    if (!buf.empty()) {
        buf.pop_back();  // 去掉空格
        buf.pop_back();  // 去掉逗号
    }

    // 分块打印（避免单条日志过长）
    const std::size_t chunk = 4096;
    const std::size_t total = buf.size();
    const std::size_t parts = (total + chunk - 1) / chunk;
    for (std::size_t i = 0; i < parts; ++i) {
        std::size_t off = i * chunk;
        std::size_t len = (off + chunk < total) ? chunk : total - off;
        LOGD("************************ %s path_points[%.*s]", tag.c_str(), static_cast<int>(len), buf.data() + off);
    }
}

void PathUtil::SetNewPathid(uint64_t path_id) {
    new_path_id_ = path_id;
}

bool PathUtil::GetCurPathData(uint32_t increment, std::string& str_path) {
    MowPath mow_all_path, mow_path_new;
    uint32_t cur_send_pos = 0,cur_start_pos = 0;
    if (SHM_PATH->GetAllPathPoint(mow_all_path) == false) {
        LOGE("SHM_PATH->GetAllPathPoint failed!");
        return false;
    }

    bool is_work_mode = (DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::IDLE && 
                        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::PAUSE && 
                        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::CHARGE && 
                        DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::SLEEP);
    uint32_t mow_all_path_len = mow_all_path.path_len;   
    if (is_work_mode && (mow_all_path.path_id != 0 || mow_all_path.path_len != 0 || mow_all_path.path_points.size() != 0)) { // 减少日志打印
        LOGD("GetCurPathData path_id[%lu] path_len[%lu] path_points_size[%lu]", \
            mow_all_path.path_id,mow_all_path.path_len,mow_all_path.path_points.size());
    }

    if (last_path_id_ == mow_all_path.path_id && last_all_path_point_len_ == mow_all_path.path_len) {
        if (is_work_mode && (last_path_id_ != 0 || last_all_path_point_len_ != 0)) { // 减少日志打印
            LOGE("The path remains unchanged. The robot may be stationary and not report path information. \
                path_id[%lu] path_len[%lu]",last_path_id_,last_all_path_point_len_);
        }
        
        if (last_path_str.empty()) { // 减少日志打印
            if (is_work_mode && (last_path_id_ != 0 || last_all_path_point_len_ != 0)) {
                LOGE("last_path_str is empty!");
            }    
        }
        return false; // 如果机器静止不动，不要重复上报路径点； 
        // str_path = last_path_str;  // 如果机器静止不动，则上报上一次的路径点，不需要再降采样、序列化等流程； 
    } else {
        LogCoordinate(mow_all_path,std::string("GetCurPathData SHM_PATH->GetAllPathPoint"));
        
        // 每次切换pathid时，需要从新的pathid最新路径点开始上报数据，避免跳点；
        if ( last_path_id_ != new_path_id_&& new_path_id_ == mow_all_path.path_id) {
            // 获取pathid对应的上一次路径坐标的索引；
            auto it = pathid_curpose_map_.find(mow_all_path.path_id);
            if (it == pathid_curpose_map_.end()) {
                start_send_pos_ = 0;
                record_cur_pos_base_ = 0;
                // LOGD("PathUtil::GetCurPathData record_cur_pos_base_[%u]",record_cur_pos_base_);
            } else {
                // 在割草过程中触发了重定位，会把重定位的路径点加入当前pathid，但是当切回当前pathid时，之前的重定位路径点会被去除，导致pathid路径数据回退。
                if (it->second.first > mow_all_path.path_len) {
                    LOGW("Path coordinate count rollback! start_send_pos_[%lu] < mow_all_path.path_len[%lu]",it->second.first,mow_all_path.path_len);
                    it->second.first = mow_all_path.path_len;
                }
                
                start_send_pos_ = it->second.first;
                record_cur_pos_base_ = it->second.second;
                LOGD("PathUtil::GetCurPathData record_cur_pos_base_[%u] new pathid: %lu start_send_pos_ :%lu",record_cur_pos_base_,new_path_id_,start_send_pos_);
            }
        }
        
        last_all_path_point_len_  = mow_all_path.path_len;
        last_path_id_             = mow_all_path.path_id;
        LOGD("GetCurPathData mow_all_path path_len[%u] path_points.size[%lu]",mow_all_path.path_len,mow_all_path.path_points.size());
        if (start_send_pos_ > 0 && start_send_pos_ <= mow_all_path.path_points.size()) {
            uint32_t erase_num = 0;
            if (start_send_pos_ == mow_all_path.path_points.size()) {
                erase_num = start_send_pos_ - 1; // 避免路径点全部被清空，至少保留一个点
            } else {
                erase_num = start_send_pos_;
            }
            mow_all_path.path_points.erase(mow_all_path.path_points.begin(), mow_all_path.path_points.begin() + erase_num);
            mow_all_path.path_len = mow_all_path.path_points.size();
            LOGD("GetCurPathData after erase size[%lu]",mow_all_path.path_points.size());
            // LogCoordinate(mow_all_path,std::string("GetCurPathData after erase"));
        }
        
        // 路径数据降采样,数据量太小不要降采样，容易导致跳点
        MowPath mow_path_downsampling;
        if (mow_all_path.path_len > increment) {
            LDSpace::PathDownsamplingMowPath(mow_all_path, mow_path_downsampling);
            if (mow_path_downsampling.path_len == 0 || mow_path_downsampling.path_points.size() == 0) {
                LOGE("PathDownsamplingMowPath failed! path_len[%lu] path_points.size[%lu]", \
                    mow_path_downsampling.path_len,mow_path_downsampling.path_points.size());
                return false;
            }
            // 降采样后路径长度低于增量时，就获取原始路径最新的增量路径上报；
            if(mow_path_downsampling.path_len < increment) {
                mow_path_downsampling = mow_all_path;
            }
        } else {
            mow_path_downsampling = mow_all_path;
        }
        uint32_t total_pos = mow_path_downsampling.path_len;
        LogCoordinate(mow_path_downsampling,std::string("GetCurPathData PathDownsamplingMowPath"));

        // 获取路径最新的增量数据
        if (mow_path_downsampling.path_len < increment) {
            increment = mow_path_downsampling.path_len;
        }
        LOGD("GetPathPoint increment[%u]",increment);
        
        mow_path_new = mow_path_downsampling;
        if (GetPathPoint(increment, mow_path_downsampling, mow_path_new) == false) {
            LOGE("GetPathPoint failed!");
            return false;
        }
        if (mow_path_new.path_len == 0 || mow_path_new.path_points.size() == 0) {
            LOGE("GetPathPoint failed! path_len[%lu] path_points.size[%lu]", \
                mow_path_new.path_len,mow_path_new.path_points.size());
            return false;
        }
        LogCoordinate(mow_path_new,std::string("GetCurPathData GetPathPoint"));
 
        cur_send_pos   = mow_path_new.path_len;
        cur_start_pos  = (total_pos <= mow_path_new.path_len) ? record_cur_pos_base_ : record_cur_pos_base_ + (total_pos - mow_path_new.path_len); 
        LOGD("GetCurPathData mow_all_path.path_id[%lu] mow_all_path.path_len[%lu] mow_path_downsampling.path_len[%lu] mow_path_new.path_len[%lu] cur_start_pos[%u] cur_send_pos[%u]", \
            mow_all_path.path_id,mow_all_path_len,mow_path_downsampling.path_len,mow_path_new.path_len,cur_start_pos,cur_send_pos);
        
        // 记录pathid对应的当前路径坐标的索引；
        pathid_curpose_map_[mow_path_new.path_id] = {mow_all_path_len,cur_start_pos + cur_send_pos};
        LOGD("GetCurPathData pathid_curpose_map_ pathid[%lu] mow_all_path_len[%u] cur_start_pos[%u]",
            mow_path_new.path_id,pathid_curpose_map_[mow_path_new.path_id].first,pathid_curpose_map_[mow_path_new.path_id].second);
        
        LdPathDataHead s3_file_head;
        s3_file_head.head_len       = sizeof(LdPathDataHead);
        s3_file_head.version        = LD_PATH_DATA_HEAD_VERSION;
        s3_file_head.point_size     = sizeof(Point2DForShow);
        s3_file_head.total_pos      = cur_send_pos;
        s3_file_head.start_pos      = cur_start_pos;
        s3_file_head.path_id        = mow_path_new.path_id;
        // 路径点序列化
        std::vector<char> lz4_buffer;
        std::vector<char> base64_buffer;
        LDSpace::LDPath_v2 newPath;
        if (!LDSpace::PathConversion(s3_file_head, mow_path_new.path_points, newPath)) {
            LOGE("LDSpace::PathConversion failed!!!");
            return false;
        }
        LDSpace::SerializationPath(newPath, lz4_buffer); 
        int oldPtSize = mow_path_new.path_points.size();
        int newPtSize = newPath.vecPt.size();
        int lz4size = lz4_buffer.size();
        auto total_len = sizeof(LdPathDataHead) + (newPath.vecPt.size() * sizeof(LDSpace::Point2DForShow_v2));
        LOGD("PathConversion. PointCount:[%d] -> [%d]. lz4size:%d total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld", \
            oldPtSize, newPtSize, lz4size,total_len, newPath.head.point_size, newPath.head.total_pos, newPath.head.start_pos, newPath.head.phi, newPath.head.path_id);
        base64_buffer.clear();
        base64_buffer.resize(total_len * 2);

        base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());
        str_path        = base64_buffer.data();
        last_path_str   = str_path;
    }
    // LOGD("GetCurPathData str_path[%s]",str_path.c_str());

    return true;
}

bool PathUtil::GetZonePathData(uint32_t increment, std::string& str_path) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    static MowPath mow_path_;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }
    uint32_t total_pos_old = mow_path_.path_len;
    LogCoordinate(mow_path_,std::string("GetZonePathData SHM_PATH->GetAllPathPoint"));

    MowPath pathTemp;
    LDSpace::PathDownsamplingMowPath(mow_path_, pathTemp);
    {
        mow_path_ = pathTemp;
    }
    LogCoordinate(mow_path_,std::string("GetZonePathData PathDownsamplingMowPath"));

    uint32_t total_pos = mow_path_.path_len;
    if (last_start_pos + last_send_pos == total_pos) {
        return false;
    }

    MowPath mow_path_new = mow_path_;
    if (GetPathPoint(increment, mow_path_, mow_path_new) == false) {
        return false;
    }
    
    
    uint32_t total_pos_new = mow_path_new.path_len;
    mow_path_ = mow_path_new;
    LogCoordinate(mow_path_,std::string("GetZonePathData GetPathPoint"));

    uint32_t cur_send_pos = mow_path_.path_len;
    uint32_t cur_start_pos = (total_pos <= increment) ? 0 : total_pos - mow_path_.path_len; // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数

    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return false;
    }
    LOGD("total_pos:%d,total_pos_old:%d,total_pos_new:%d,last_start_pos:%d,last_send_pos:%d,cur_start_pos:%d,cur_send_pos:%d",total_pos, total_pos_old, total_pos_new, last_start_pos, last_send_pos, cur_start_pos, cur_send_pos);

    int32_t head_len = sizeof(LdPathDataHead);
    int path_len = cur_send_pos * sizeof(Point2DForShow);
    LdPathDataHead s3_file_head;
    s3_file_head.head_len       = head_len;
    s3_file_head.version        = LD_PATH_DATA_HEAD_VERSION;
    s3_file_head.point_size     = sizeof(Point2DForShow);
    s3_file_head.total_pos      = cur_send_pos;
    s3_file_head.start_pos      = cur_start_pos;
    s3_file_head.path_id        = mow_path_.path_id;
    last_start_pos = s3_file_head.start_pos;
    last_send_pos = s3_file_head.total_pos;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    std::vector<char> lz4_buffer;
    std::vector<char> base64_buffer;
    // lz4_buffer.resize(total_len);
    // base64_buffer.resize(total_len * 2);
    // memcpy(lz4_buffer.data(), &s3_file_head, head_len);
    // memcpy(lz4_buffer.data() + head_len, (const char *)mow_path_.path_points.data(), path_len);
    // LOGI("head_len:%d, all_path_len:%d, path_len:%d, total_len:%d, path_id:%ld", head_len, all_path_len, path_len, total_len, s3_file_head.path_id);

    LDSpace::LDPath_v2 newPath;

    LDSpace::PathConversion(s3_file_head, mow_path_.path_points, newPath); // 先降采样
    LDSpace::SerializationPath(newPath, lz4_buffer); // 再序列化
    int oldPtSize = mow_path_.path_points.size();
    int newPtSize = newPath.vecPt.size();
    int lz4size = lz4_buffer.size();
    LOGD("ZonePathConversion. PointCount:[%d] -> [%d]. lz4size:%d ", oldPtSize, newPtSize, lz4size);
    total_len = sizeof(LdPathDataHead) + (newPath.vecPt.size() * sizeof(LDSpace::Point2DForShow_v2));
    LOGD("total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld ", total_len,
         newPath.head.point_size, newPath.head.total_pos, newPath.head.start_pos, newPath.head.phi, newPath.head.path_id);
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
    uint32_t datalen            = cur_send_pos * sizeof(Point2DForShow);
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
    uint32_t datalen            = cur_send_pos * sizeof(Point2DForShow);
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

bool PathUtil::GetIfAccAvailable(bool &can_acc) {
    return SHM_NAVIMAP->GetIfAccAvailable(can_acc);
}

bool PathUtil::GetCreateElecBridgeStart(bool &is_bridge_start) {
    return SHM_NAVIMAP->GetCreateElecBridgeStart(is_bridge_start);
}

bool PathUtil::GetCreateElecBridgeDone(bool &is_bridge_close) {
    return SHM_NAVIMAP->GetCreateElecBridgeDone(is_bridge_close);
}

bool PathUtil::GetCloseDumpRegionWarn(bool &is_bridge_in_dump_region) {
    return SHM_NAVIMAP->GetCloseDumpRegionWarn(is_bridge_in_dump_region);
}

bool PathUtil::GetCanCreateDumpRegion(uint8_t &can_create) {
    return SHM_NAVIMAP->GetCanCreateDumpRegion(can_create);
}

bool PathUtil::GetEditBorderStart(bool &is_border_start) {
    return SHM_NAVIMAP->GetEditBorderStart(is_border_start);
}

bool PathUtil::GetEditBorderEnd(bool &is_border_close) {
    return SHM_NAVIMAP->GetEditBorderEnd(is_border_close);
}
bool PathUtil::GetHistoryPathData(MowPath &mow_path) {
    std::vector<char> totalpath_buffer;
    if (SHM_PATH->GetAllPathPoint(mow_path) == false) {
        LOGE("GetAllPathPoint failed");
        return false;
    }

    MowPath pathTemp;
    LDSpace::PathDownsamplingMowPath(mow_path, pathTemp);
    mow_path = pathTemp;

    int32_t head_len = sizeof(LdPathDataHead);
    LdPathDataHead s3_file_head;
    s3_file_head.head_len       = head_len;
    s3_file_head.version        = LD_PATH_DATA_HEAD_VERSION;
    s3_file_head.point_size     = sizeof(Point2DForShow);
    s3_file_head.total_pos      = mow_path.path_len;
    s3_file_head.start_pos      = 0;
    s3_file_head.path_id        = mow_path.path_id;

    LDSpace::LDPath_v2 newPath;
    if (!LDSpace::PathConversion(s3_file_head, mow_path.path_points,newPath)) {
        LOGE("PathConversion failed");
        return false;
    }
    
    LDSpace::SerializationPath(newPath, totalpath_buffer);
    int oldPtSize = mow_path.path_points.size();
    int newPtSize = newPath.vecPt.size();
    int lz4size = totalpath_buffer.size();  
    LOGD("HistoryPathConversion. PointCount:[%d] -> [%d]. lz4size:%d ", oldPtSize, newPtSize, lz4size);
    int32_t total_len = sizeof(LdPathDataHead) + (newPath.vecPt.size() * sizeof(LDSpace::Point2DForShow_v2));
    LOGD("total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld ",total_len,
        newPath.head.point_size,newPath.head.total_pos,newPath.head.start_pos,newPath.head.phi,newPath.head.path_id);

    if (FileUtils::WriteBinaryFile(IOT_PATH_FILE_DIR, totalpath_buffer.data(), total_len) == total_len) {
        LOGW("GetHistoryPathData save success");
        return true;
    }
    return false;
}

bool PathUtil::GetPathPoint(uint32_t path_num, const MowPath &mow_path_src, MowPath &mow_path_dst) {
    if (path_num == 0 || path_num > mow_path_src.path_len) {
        path_num = mow_path_src.path_len;
    }

    uint32_t path_offset = mow_path_src.path_len - path_num;
    
    if (mow_path_dst.path_id == mow_path_src.path_id) {
        if (path_offset >= mow_path_src.path_len) {
            LOGE("get path offset out of bounds");
            return false;
        }

        mow_path_dst.path_points.resize(path_num);
        memcpy(mow_path_dst.path_points.data(), (mow_path_src.path_points.data() + path_offset), path_num * sizeof(Point2DForShow));
        mow_path_dst.path_len = path_num;
    } else { // path id change
        mow_path_dst.path_points.resize(mow_path_src.path_len);
        memcpy(mow_path_dst.path_points.data(), mow_path_src.path_points.data(), mow_path_src.path_len * sizeof(Point2DForShow));
        mow_path_dst.path_id = mow_path_src.path_id;
        mow_path_dst.path_len = mow_path_src.path_len;
    }

    return true;
}

bool PathUtil::GetMowRecordHistoryPathData(const ModMowRecordFb &mow_record_fb) {
    std::string mow_path_dir = "";

    uint8_t mow_type = mow_record_fb.mow_type;
    switch (mow_type)
    {
    case MOW_TOTAL:
        mow_path_dir = TOTAL_TASK_MOW_PATH_FILE;
        break;
    case MOW_AREA:
        mow_path_dir = AREA_TASK_MOW_PATH_FILE;
        break;
    case MOW_AUTO_ZONE:
        mow_path_dir = REGION_TASK_MOW_PATH_FILE;
        break;
    default:
        LOGE("mow_type[%d] error,don`t need mow_record", mow_type);
        break;
    }

    if (mow_path_dir == "") {
        LOGE("mow_type[%d] error,don`t need mow_record", mow_type);
        return false;
    }

    // 检查路径文件是否存在，超时时间3秒，导航不更新路径报错
    uint64_t start_check_time_ms = GetSystemTickMs();
    uint64_t max_check_time_ms = 3 * 1000;
    while (FileUtils::FileExist(mow_path_dir) == false) {
        if (GetSystemTickMs() - start_check_time_ms > max_check_time_ms) {
            LOGE("mow_type[%d] error, mow_path_dir[%s] file not exist", mow_type, mow_path_dir.c_str());
            return false;
        }
        SleepMs(100);
    }
    if (FileUtils::FileExist(mow_path_dir) == false) {
        LOGE("mow_type[%d] error, mow_path_dir[%s] file not exist", mow_type, mow_path_dir.c_str());
        return false;
    }

    MowPath mow_path_old = ReadFromBinary(mow_path_dir);
    MowPath mow_path_new;
    LdPathDataHead s3_file_head;
    LDSpace::PathDownsamplingMowPath(mow_path_old, mow_path_new);
    int32_t head_len            = sizeof(LdPathDataHead);
    s3_file_head.head_len       = head_len;
    s3_file_head.version        = LD_PATH_DATA_HEAD_VERSION;
    s3_file_head.point_size     = sizeof(Point2DForShow);
    s3_file_head.total_pos      = mow_path_new.path_len;
    s3_file_head.start_pos      = 0;
    s3_file_head.path_id        = mow_path_new.path_id;

    LDSpace::LDPath_v2 newPath;
    LDSpace::PathConversion(s3_file_head, mow_path_new.path_points,newPath);
    std::vector<char> totalpath_buffer;
    LDSpace::SerializationPath(newPath, totalpath_buffer);
    int oldPtSize = mow_path_old.path_points.size();
    int newPtSize = newPath.vecPt.size();
    int lz4size = totalpath_buffer.size();
    LOGD("GetMowRecordHistoryPathData. PointCount:[%d] -> [%d]. lz4size:%d ", oldPtSize, newPtSize, lz4size);
    int32_t total_len = sizeof(LdPathDataHead) + (newPath.vecPt.size() * sizeof(LDSpace::Point2DForShow_v2));
    LOGD("total_len:%d point_size:%d,path_point_count:%d,start_pos:%d phi:%d path_id:%lld ",total_len,
        newPath.head.point_size,newPath.head.total_pos,newPath.head.start_pos,newPath.head.phi,newPath.head.path_id);

    if (FileUtils::WriteBinaryFile(IOT_PATH_FILE_DIR, totalpath_buffer.data(), total_len) == total_len) {
        LOGW("GetHistoryPathData save success");
        return true;
    }
    return false;
}

MowPath PathUtil::ReadFromBinary(const std::string &file_name) {
    std::ifstream in(file_name, std::ios_base::in | std::ios_base::binary);
    MowPath path;

    // 读取 path_len 和 path_id
    in.read(reinterpret_cast<char *>(&path.path_len), sizeof(path.path_len));
    in.read(reinterpret_cast<char *>(&path.path_id), sizeof(path.path_id));

    // 读取 path_points 数量
    uint32_t points_count;
    in.read(reinterpret_cast<char *>(&points_count), sizeof(points_count));

    LOGI("ReadFromBinary path_len:%d, path_id:%lld, points_count:%d", path.path_len, path.path_id, points_count);

    // 读取每个 Point2DForShow
    path.path_points.resize(points_count);
    for (auto &point : path.path_points) {
        in.read(reinterpret_cast<char *>(&point.x), sizeof(point.x));
        in.read(reinterpret_cast<char *>(&point.y), sizeof(point.y));
        in.read(reinterpret_cast<char *>(&point.phi), sizeof(point.phi));
        in.read(reinterpret_cast<char *>(&point.type), sizeof(point.type));
        in.read(reinterpret_cast<char *>(&point.clean_time), sizeof(point.clean_time));
    }

    return path;
}