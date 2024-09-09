#pragma once

#include <stdint.h>
#include <data_protocol.h>
#include <pose2D.h>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <navi_stat.h>

#pragma pack(push, 1)
typedef struct {           // 为了兼容一代的app尽量不修改一代的结构体，修改变量的含义
    int32_t header_len;    // sizeof(file_data_head_t)
    int32_t pack_index;    // 当前路径包
    int32_t pack_max;      // 单包有效路径点数
    int32_t data_len;      // 路径数据pathdata总的大小，为pack_max*sizeof(pose2D)
    int32_t start_pos;     // 本包路径数据起始计数，//全量为0增量为动态变化的第n个路径点
    int32_t angle;         // 位姿角度
    uint32_t time_stamp;   // 发送时候的时间戳
    uint64_t path_id;      // 与一次清扫id绑定
} file_data_head_t;
#pragma pack(pop)

typedef struct {
    uint32_t mow_cnt;         // 割草次数，单位次
    uint32_t mow_time;        // 割草时间，单位ms
    uint16_t mowing_area;     // 割草面积
    float mowing_progress;    // 割草进度
    uint16_t charge_cnt;      // 割草任务中的充电次数
    uint64_t charge_time;     // 割草任务充电时长，单位ms
    Pose2D pos;               // 当前机器位置
    ModRtcFb rtc;             // 割草开始时间，RTC
    std::string sn;           // 机器的SN
    uint16_t start_cause;     // 此次割草任务开始的原因:按键，app，预约割草
    uint16_t finish_cause;    // 此次割草任务结束原因:割草完成，人为按键关机，被困休眠关机
    uint16_t mow_mode;        // 割草类型:全局割草，划区割草，预约割草
    std::string map_name;     // 地图名字
    std::string path_name;    // 路径名字
} mow_record_data;

class PathUtil
{
private:
    PathUtil(){}
public:
    ~PathUtil(){}

    static PathUtil* Instance()
    {
        static PathUtil instance;
        return &instance;
    }

    /**
     * @brief Get the Path Data object; base64编码
     * @param increment 路径点个数， increment=0，获取全部路径点
     * @param len 返回数据长度
     * @return char* 返回数据
     */
    bool GetTaskPathData(uint32_t increment, std::string& buffer, uint32_t& pos, uint64_t& path_id);

   /**
    * @brief Get the Mapping Path Data object
    * @param increment 
    * @param len 
    * @return char* 
    */
    bool GetPathData(uint32_t increment, MowPath& buffer, uint32_t& pos, bool is_new_path);

    /**
     * @brief Get the Mow Record Data object；json字符串
     * @param len 
     * @return char* 
     */
    bool GetMowRecordData(nlohmann::json& root_json, std::string str_time);

    /**
     * @brief Get the Remote Map Data object；zip压缩
     * @param len 
     * @return char* 
     */
    bool GetRemoteMapData(std::vector<char>& buffer, uint64_t& len, uint64_t path_id);

    /**
     * @brief 保存割草记录到缓存区，防止上传失败，任务更新导致割草记录丢失
     * @return true 
     * @return false 
     */
    bool SaveMowRecordData(std::string mow_report_time);

    void DeleteMowRecordData();

    /** 
     * 保存当前地图到缓存文件，防止上传地图包失败后，任务更新地图导致，原生地图数据丢失
    */
    bool SaveMapData(uint64_t& path_id);

    void DeleteMapData();

    /**
     * @brief 判断禁区地图字段非法，重置数据
     * @return char* 
     */
    bool SaveRemoteForbidData();

    void ClearRemoteForbidData();

    /**
     * @brief 获取禁区地图  
     * @return true 
     * @return false 
     */
    void GetRemoteForbidData(nlohmann::json& root_json);

    /**
     * @brief Get the Forbid Data object
     * @param buffer 
     * @return true 
     * @return false 
     */
    bool GetForbidData(nlohmann::json& root_json);
};

#define PATH_UTIL_OBJ PathUtil::Instance()