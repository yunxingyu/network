#pragma once
#ifdef _WIN32
#include "DataFormat.h"
#else
#include "navi_stat.h"
#include "path_util.h"
#endif

namespace LDSpace {
#pragma pack(push, 1)
    // 路径点压缩协议
    typedef struct {
        int16_t x;         //[cm]
        int16_t y;         //[cm]
        ShowPoseType type; //  每隔20cm一个点
    } Point2D_v1;

    typedef struct {
        int16_t x;                  //[cm]
        int16_t y;                  //[cm]
        ShowPoseType type;          //  每隔20cm一个点
        int8_t clean_time = 0;      // 0 默认值 1 第一次弓扫 2 第二次弓扫
    } Point2DForShow_v2;
#pragma pack(pop)

    struct LDPath_v1 {
        LdPathDataHead head;
        std::vector<Point2D_v1> vecPt;
    };

    struct LDPath_v2 {
        LdPathDataHead head;
        std::vector<Point2DForShow_v2> vecPt;
    };

    /**
     * @brief 路径转换
     * 
     * @param original_head 原始路径头
     * @param original_point 原始路径集合
     * @param out_path 输出参数
     * @return true 转换成功
     * @return false 转换失败
     */
    bool PathConversion(const LdPathDataHead &original_head, const std::vector<Point2DForShow> &original_point, LDPath_v2 &out_path);

    /**
     * @brief 对MowPath降采样
     * 降采样后要保留拐点，同时要保留顺序。点的type不一致时也要保留
     * 路径点距离由5cm变成了10cm一个
     * @param original_path 原始路径
     * @param out_path 输出路径
     */
    void PathDownsamplingMowPath(const MowPath &original_path, MowPath &out_path);

    /**
     * @brief 将路径序列化到vecData中
     * @param path 路径
     * @param vecData 序列化后的数据
     */
    void SerializationPath(const LDPath_v2 &path, std::vector<char> &vecData);
}