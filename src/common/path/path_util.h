#pragma once

#include <stdint.h>
#include <data_protocol.h>
#include <pose2d.h>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <navi_stat.h>
#include "data_common.h"
#include "map_data.h"
#include <utility>
#pragma pack(push, 1)

#define MNT_UDISK_MP_DATA           "/mnt/UDISK/mp_data/"
#define IOT_MAP_FILE_DIR            "/mnt/UDISK/mp_data/map.txt"
#define IOT_PATH_FILE_DIR           "/mnt/UDISK/mp_data/path.txt"

/**
 * @brief 修改LdPathDataHead需要增加版本号
 * 1.初始版本
 * 2.增加了task_type
 * 3.增加了clean_time
 */
#define LD_PATH_DATA_HEAD_VERSION 3
#define MAPPING_PATH_DATA_HEAD_VERSION 1 // 建图路径协议版本号 初版1
/**
 * @brief 路径数据头
 * 实时路径与历史路径复用
 */
typedef struct {
	uint8_t head_len;     // 头部长度 sizeof(LdPathDataHead)
	uint8_t version;      // 协议版本号 LD_PATH_DATA_HEAD_VERSION
	uint8_t point_size;   // 单个路径点大小 sizeof(Point2DForShow_v2)
    uint8_t task_type;    // 参考NaviSubMode
    uint16_t phi;         // -3140 - 3140
    uint32_t total_pos;   // 本包路径点个数 历史路径为全部路径点个数
	uint32_t start_pos;   // 当前包路径起始点数 0[全部]
	uint64_t path_id;     // 与一次清扫id绑定
} LdPathDataHead;

// 建图路径
typedef struct {
    uint8_t header_len;     // 头部长度
    uint8_t data_len;       // 有效数据长度
    uint32_t total_pos;     // 本包数据全部路径点数
    uint32_t start_pos;     // 本包数据起始路径点位数
    uint8_t version;        // 协议版本号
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

#define BLE_SEND_CUR_PATH_POINT_NUM 12      // 实时路径滑窗发送的点数
#define BLE_SEND_PATH_PERIOD_MS     500     // 路径增量上报周期，决定 App 端机器位置/轨迹的刷新频率
#define BLE_SEND_PATH_MAX_PACK      2       // 单轮上报最多连发的包数（追赶能力 = 周期 × 包数 × 12 点 = 48 点/s，限制单轮突发的 BLE 通知数）

class PathUtil
{
private:
    PathUtil(){}

    /**
     * @brief 从mow_path_src中获取path_num个路径点，并赋值给mow_path_dst
     * 
     * @param path_num 路径点个数
     * @param mow_path_src 路径点赋值前的路径
     * @param mow_path_dst 路径点赋值后的路径
     * @return true 
     * @return false 
     */
    bool GetPathPoint(uint32_t path_num, const MowPath &mow_path_src, MowPath &mow_path_dst);

    /**
     * @brief 从二进制文件中读取路径数据
     * 
     * @param file_name 
     * @return MowPath 路径数据
     */
    MowPath ReadFromBinary(const std::string &file_name);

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

    bool GetMapData(MapData& map_data);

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

    // 将GetMowPathData和GetZonePathData统一，合成一个函数；
    bool GetCurPathData(uint32_t increment, std::string& str_path);
    uint32_t last_start_pos_ {0};
    uint32_t last_all_path_point_len_ {0};
    uint64_t last_path_id_{0},new_path_id_{0};
    uint32_t start_send_pos_ {0},record_cur_pos_base_{0};
    std::string last_path_str;
    std::map<uint64_t, std::pair<uint32_t, uint32_t>> pathid_curpose_map_;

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

    bool GetCloseDumpRegionWarn(bool &is_bridge_in_dump_region);

    bool GetEditBorderStart(bool &is_border_start);

    bool GetEditBorderEnd(bool &is_border_close);
    bool GetHistoryPathData(MowPath &mow_path);

    /**
     * @brief 获取割草记录历史路径数据
     * @param mow_record_fb 割草记录对象
     * @return true 成功
     * @return false 失败
     */
    bool GetMowRecordHistoryPathData(const ModMowRecordFb &mow_record_fb);

    void LogCoordinate(MowPath& mow_path,const std::string& tag);

    void SetNewPathid(uint64_t path_id);

    bool GetCanCreateDumpRegion(uint8_t &can_create);
};

#define PATH_UTIL_OBJ PathUtil::Instance()