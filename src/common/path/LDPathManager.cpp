#include "LDPathManager.h"
#include "file_utils.h"
#include "dev_model_status.h"
#include <cmath>
#include <vector>
#include <atomic>

namespace LDSpace {

// 手动定义 M_PI 如果没有定义的话
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define DOWNSAMPLING_FILE_DIR "downsampling"

    // 将数据点以特定格式写入文本文件当中，方便调试；
    void WirtePoint2File(const MowPath& original_point,const std::string& fn)
    {
        char buf[128] = {0};
        static std::atomic<bool> once(false);
        if (FileUtils::FileDirExists(DOWNSAMPLING_FILE_DIR) && !once)
        {
            once = true;
            FileUtils::RemoveDir(DOWNSAMPLING_FILE_DIR);
        }
        FileUtils::CreateDir(DOWNSAMPLING_FILE_DIR);
        
        std::string file_name = std::string(DOWNSAMPLING_FILE_DIR) + std::string("/") + fn;
        if (!FileUtils::FileExist(file_name))
        {
            FileUtils::CreateEmptyFile(file_name);
            snprintf(buf, sizeof(buf), "[path_id]   [path_len]  [x] [y] [w] [type]\n");
            FileUtils::AppendTextToFile(file_name.c_str(), buf, strlen(buf));
        }

        for (auto i = original_point.path_points.begin(); i != original_point.path_points.end(); i++)
        {
            memset(buf,0,sizeof(buf));
            auto item = *i;
            if (i == original_point.path_points.begin())
            {
                snprintf(buf, sizeof(buf), "%lu  %lu  %d  %d  %d  %d\n",\
                        original_point.path_id, \
                        original_point.path_points.size(), \
                        item.x,item.y,item.phi,(int32_t)item.type);
                FileUtils::AppendTextToFile(file_name.c_str(), buf, strlen(buf));
                continue;
            }
            snprintf(buf, sizeof(buf), "%lu  %lu  %d  %d  %d  %d\n",\
                    (uint64_t)0, \
                    (uint64_t)0, \
                    item.x,item.y,item.phi,(int32_t)item.type);
            FileUtils::AppendTextToFile(file_name.c_str(), buf, strlen(buf));   
        }    
    }

    // 判断是否为拐点（基于方向变化）
    bool IsSharpTurn(const Point2D &prev, const Point2D &curr, double threshold_deg = 30) {
        //return false;
        // 计算当前点相对于前一点的方向角（弧度制）
        double dx = curr.x - prev.x;
        double dy = curr.y - prev.y;
        double dist = std::sqrt(dx * dx + dy * dy);
        if (dist < 1e-6) return false;

        // double angle_rad = std::atan2(dy, dx);
        double angle_deg = std::atan2(dy, dx) * 180.0 / M_PI;

        // 前一点的方向角（来自 phi）
        // double prev_angle_rad = prev.phi / 1000.0; // phi 是 3140 表示 π
        // double prev_angle_deg = prev.phi / 1000.0 * 180.0 / M_PI;
        static double prev_angle_deg = 0.0;

        double diff = std::abs(angle_deg - prev_angle_deg);
        // LOGI("angle_deg[%f] prev_angle_deg[%f] diff[%f]", angle_deg,prev_angle_deg,diff);
        diff = fmod(diff, 360.0); // 归一化到 [0, 360)
        // LOGI("fmod[%f]",diff);
        diff = std::min(diff, 360.0 - diff);
        // LOGI("std::min(diff, 360.0 - diff)[%f] threshold_deg[%f]", diff,threshold_deg);
        prev_angle_deg = angle_deg;

        return diff > threshold_deg;
    }

    // 对MowPath降采样
    void PathDownsamplingMowPath(const MowPath &original_path, MowPath &out_path) {

        if (FileUtils::FileExist("NoDownsampling.txt"))
        {
            out_path = original_path; // 测试代码。存在文件则不进行降采样。
            return;
        }
        out_path.path_points.clear();
        // 原路径数据与降采样后的路径数据记录，文件命名分开，方便调试；
        static std::atomic<int> atomic_id(0);
        atomic_id.fetch_add(1);
        char buf[128] = {0};
        snprintf(buf, sizeof(buf), "original_path_%d.txt",atomic_id.load());
        std::string original_path_file_name(buf);
        memset(buf,0, sizeof(buf));
        snprintf(buf, sizeof(buf), "downsampling_path_%d.txt",atomic_id.load());
        std::string downsampling_file_name(buf);
        // 记录原路径数据；
        // WirtePoint2File(original_path,original_path_file_name);

        const auto &in_points = original_path.path_points;
        if (in_points.empty()) {
            out_path.path_id = original_path.path_id;
            out_path.path_len = 0;
            return;
        }

        out_path.path_points.push_back(in_points[0]);
        size_t last_index = 0;

        for (size_t i = 1; i < (in_points.size()-1); ++i) {
            const auto &prev_save = in_points[last_index]; // 上一个已经保留的点
            const auto &curr = in_points[i]; 
            const auto &next = in_points[i+1]; // 下一个点

            // 假设 Point2D 的 x/y 单位为 mm，因此除以 10 得到 cm
            double dx = curr.x - prev_save.x;
            double dy = curr.y - prev_save.y;
            double distance_cm = std::sqrt(dx * dx + dy * dy) / 10.0;
            // LOGI("curr.x[%lu] prev_save.x[%lu] dx[%f] curr.y[%lu] prev_save.y[%lu] dy[%f]",
            //     curr.x,prev_save.x,dx,curr.y,prev_save.y,dy);

            // 如果距离 >= 20 cm 或者是拐点 或者类型不一致，则保留该点
            // if ((distance_cm >= 10.0) || IsSharpTurn(prev, curr) || (prev.type != curr.type)) {
            //     out_path.path_points.push_back(curr);
            //     last_index = i;
            // }

            if ((distance_cm >= 10.0) || IsSharpTurn(next, curr) || (next.type != curr.type)) {
                out_path.path_points.push_back(curr);
                last_index = i;
            }
        }

        // 强制添加最后一个点以确保路径完整性
        // if (last_index != in_points.size() - 1) {
        //     out_path.path_points.push_back(in_points.back());
        // }

        out_path.path_id = original_path.path_id;
        out_path.path_len = static_cast<uint32_t>(out_path.path_points.size());
        // 记录降采样之后的路径数据；
        // WirtePoint2File(out_path,downsampling_file_name);
    }

    // 路径转换
    static std::atomic<uint8_t> task_type_ = 0; //记录路径任务状态
    bool PathConversion(const LdPathDataHead &original_head,
                        const std::vector<Point2D> &original_point,
                        LDPath_v1 &out_path) {
        const auto &in_points = original_point;

        if (in_points.empty()) {
            return false;
        }

        out_path.vecPt.clear();

        LOGD("PathConversion original_head.path_id[%lu]",original_head.path_id);
        auto it = DevModelStatus::pathid_type_map.find(original_head.path_id);
        if (it != DevModelStatus::pathid_type_map.end()) {
            if (it->second == NaviSubMode::NAVI_MOW_TOTAL) {
                task_type_.store(0, std::memory_order_release);
            } else if(it->second == NaviSubMode::NAVI_MOW_AREA) {
                task_type_.store(1, std::memory_order_release);
            } else if(it->second == NaviSubMode::NAVI_MOW_REGION) {
                task_type_.store(2, std::memory_order_release);
            } else if(it->second == NaviSubMode::NAVI_MOW_TARGET) {
                task_type_.store(3, std::memory_order_release);
            } else if(it->second == NaviSubMode::NAVI_MOW_RIDE_ON_BORDER) {
                task_type_.store(4, std::memory_order_release);
            } else if(it->second == NaviSubMode::NAVI_MOW_CHARGER_REGION) {
                task_type_.store(5, std::memory_order_release);
            } else {
                task_type_.store(0, std::memory_order_release);
                LOGE("PathConversion task_type[%d] is wrong!!!",it->second);
                return false;
            }
        } else {
            LOGE("PathConversion original_head.path_id[%lu] dont have a type!!!",original_head.path_id);
            return false;
        }
        LOGD("PathConversion task_type[%d] (0:GLOBAL_MOWING,1:ZONE_MOWING,2:MOW_REGION,3:POINT_MOWING,4:MOW_BORDER,5:MOW_NEST)",task_type_.load());


        // 初始化新版 header
        LdPathDataHead &out_head = out_path.head;
        out_head.head_len = sizeof(LdPathDataHead);
        out_head.version = original_head.version;
        out_head.start_pos = original_head.start_pos;
        out_head.path_id = original_head.path_id;
        out_head.phi = 0; // 后面更新
        out_head.task_type = task_type_;
        for (size_t i = 0; i < in_points.size(); ++i) {
            const auto &curr = in_points[i];
            // 由于已经是降采样后的，这里直接填就好了。
            out_path.vecPt.push_back({static_cast<int16_t>(curr.x / 10),
                                      static_cast<int16_t>(curr.y / 10),
                                      curr.type});
        }
        // 更新 header 字段
        out_head.total_pos = static_cast<int32_t>(out_path.vecPt.size());
        out_head.point_size = sizeof(Point2D_v1);
        out_head.phi = static_cast<int16_t>(in_points.back().phi); // 更新最后一个角度
        return true;
    }

    // 将 path 序列化到 vecData 中
    void SerializationPath(const LDPath_v1 &path, std::vector<char> &vecData) {
        const size_t head_len = sizeof(LdPathDataHead);
        const size_t point_size = sizeof(Point2D_v1);
        const size_t path_len = path.vecPt.size() * point_size;
        const size_t total_len = head_len + path_len;

        vecData.resize(total_len);

        // 拷贝头部
        memcpy(vecData.data(), &path.head, head_len);

        // 拷贝路径点数据
        if (!path.vecPt.empty()) {
            memcpy(vecData.data() + head_len,
                   reinterpret_cast<const char *>(path.vecPt.data()),
                   path_len);
        }
    }

}
