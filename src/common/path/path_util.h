#pragma once

#include <stdint.h>
#include <data_protocol.h>
#include <pose2d.h>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <navi_stat.h>
#include "map_data.h"

#pragma pack(push, 1)

#define MNT_UDISK_MP_DATA           "/mnt/UDISK/mp_data/"
#define IOT_MAP_FILE_DIR            "/mnt/UDISK/mp_data/map.txt"
#define IOT_MAP_ZIP_FILE_DIR        "/mnt/UDISK/mp_data/map.tar.gz"
#define IOT_PATH_FILE_DIR           "/mnt/UDISK/mp_data/path.txt"

/**
 * @brief 路径数据头
 * 实时路径与历史路径复用
 */
typedef struct {
	uint8_t head_len;     // 头部长度 sizeof(LdPathDataHead)
	uint8_t version;      // 协议版本号 1->2->3...
	uint8_t point_size;   // 单个路径点大小 sizeof(Point2D)
    uint32_t total_pos;   // 本包路径点个数 历史路径为全部路径点个数
	uint32_t start_pos;   // 当前包路径起始点数 0[全部]
	uint64_t path_id;     // 与一次清扫id绑定
} LdPathDataHead;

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

// 建图路径
typedef struct {
    uint8_t header_len;     // 头部长度
    uint8_t data_len;       // 有效数据长度
    uint32_t total_pos;     // 本包数据全部路径点数
    uint32_t start_pos;     // 本包数据起始路径点位数
} MappingPathDataHead;

/**
 * @brief 蓝牙割草路径协议头
 * 
 */
typedef struct {
    uint8_t header_len;     // 头部长度
    uint8_t data_len;       // 有效数据长度
    uint32_t total_pos;     // 本包数据全部路径点数
    uint32_t start_pos;     // 本包数据起始路径点位数
    uint64_t path_id;       // 与一次清扫id绑定
} mow_path_head;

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
    std::string area_name;    // 区域名字
} mow_record_data;

#define BLE_SEND_CUR_PATH_POINT_NUM 12      // 实时路径滑窗发送的点数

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
    * @brief Get the Mapping Path Data object
    * @param increment 
    * @param len 
    * @return char* 
    */
    bool GetPathData(uint32_t increment, MowPath& buffer, uint32_t& pos, bool is_new_path);

    /**
     * @brief 封装路径数据
     * @param mow_path 
     * @param start_pos 
     * @param str_path 
     */
    void ParsePathData(MowPath& mow_path, uint32_t start_pos, std::string& str_path);
    
    /**
     * @brief 封装历史路径
     * @param mow_path 
     * @param start_pos 
     */
    void ParseHistoryPath(MowPath& mow_path, uint32_t start_pos, std::vector<char>& buffer, uint64_t& buffer_len);

    /**
     * @brief Get the Mow Record Data object；json字符串
     * @param len 
     * @return char* 
     */
    bool GetMowRecordData(nlohmann::json& root_json, std::string str_time, int mode);


    bool GetMapData(MapData& map_data);
    
    /**
     * @brief 测试使用，解压S3上面的MAP地图
     * @param map_data 
     * @param path_id 
     * @param buffer 
     * @param buffer_len 
     */
    void ParseMapData(MapData& map_data, uint64_t path_id, std::vector<char>& buffer, uint64_t& buffer_len);

    // 测试使用
    void ParseMapData();

    /**
     * @brief 网络发送路径接口
     * 
     * @param increment 
     * @param str_path 
     * @return true 
     * @return false 
     */
    bool GetMowPathData(uint32_t increment, std::string& str_path);

    bool GetZonePathData(uint32_t increment, std::string& str_path);

    /**
     * @brief 蓝牙发送割草路径获取接口
     * 
     * @param increment 
     * @param str_path 
     * @return true 
     * @return false 
     */
    bool GetBleMowPathData(uint32_t increment, std::string& str_path);

    bool GetBleZonePathData(uint32_t increment, std::string& str_path);

    
    bool GetRemoteMapArea(uint32_t &area);

    bool GetIfAccAvailable(bool &can_acc);

    bool GetCreateElecBridgeStart(bool &is_bridge_start);

    bool GetCreateElecBridgeDone(bool &is_bridge_close);

    bool GetEditBorderStart(bool &is_border_start);

    bool GetEditBorderEnd(bool &is_border_close);
    bool GetHistoryPathData(void);
};

#define PATH_UTIL_OBJ PathUtil::Instance()