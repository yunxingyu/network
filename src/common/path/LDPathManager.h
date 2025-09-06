#pragma once
#ifdef _WIN32
#include "DataFormat.h"
#else
#include "base_component.h"
#include "navi_stat.h"
#endif

namespace LDSpace {
#pragma pack(push, 1)
    // 优化后的协议
    typedef struct {
        uint8_t header_len;
        uint8_t ver_info;         // 版本号。1->2->3 ...
        uint8_t task_type;        // 0-全局割草  1-区域割草
        uint8_t point_size;       // 单个路径点大小。sizeof(Point2D)
        int32_t path_point_count; // 路径点个数。（历史路径时会比较大）
        int32_t start_pos;        // 当前包路径起始点
        int16_t phi;              // -3140 - 3140
        uint64_t path_id;         // 与一次清扫id绑定
    } file_data_head_t_v1;

    typedef struct {
        int16_t x;         //[cm]
        int16_t y;         //[cm]
        ShowPoseType type; //  每隔20cm一个点
    } Point2D_v1;
#pragma pack(pop)

    struct LDPath_v1 {
        file_data_head_t_v1 head;
        std::vector<Point2D_v1> vecPt;
    };

    // 路径转换
    //  original_head：为原始路径头 。
    //  original_point：原始路径集合
    //  out_path：输出参数。
    bool PathConversion(const file_data_head_t &original_head, const std::vector<Point2D> &original_point, const uint8_t &task_type,
                          LDPath_v1 &out_path);

    // 对MowPath降采样
    // 注意：
    //      降采样后要保留拐点，同时要保留顺序。点的type不一致时也要保留。
    //      路径点距离由5cm变成了10cm一个。
    void PathDownsamplingMowPath(const MowPath &original_path, MowPath& out_path);

    // 将     path 序列化到         vecData中
    void SerializationPath(const LDPath_v1 &path, std::vector<char> &vecData);
}