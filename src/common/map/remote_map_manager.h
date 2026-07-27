#pragma once

#include <string>
#include <mutex>
#include <cstdint>
#include <vector>
#include <nlohmann/json.hpp>
#include "map_area_json.h"

#define REMOTE_MAP_MANAGER_OBJ RemoteMapManager::Instance()

#pragma pack(push, 1)

#define MAP_PROTOCOL_VERSION        1   // 地图协议版本号
#define BRIDGE_PROTOCOL_VERSION     1   // 电子桥协议版本号

/**
 * @brief 地图文件协议头
 * 
 */
typedef struct {
    uint8_t header_len;         // 头部长度 sizeof(LdBleMapProtocolHead)
    uint8_t version;            // 协议版本号
    uint8_t contour_count;      // 轮廓数量
    uint16_t total_pos;         // 全部路径点数
    uint16_t total_size;        // 文件大小
    uint32_t width;             // 地图宽度
    uint32_t height;            // 地图高度
    float resolution;           // 分辨率
    float x_min;                // 原地图参数
    float y_min;                // 原地图参数
    uint64_t map_id;            // 地图ID，目前该ID和原始地图ID一致
} LdBleMapProtocolHead;

/**
 * @brief 电子桥文件协议头
 * 
 */
typedef struct {
    uint8_t header_len;         // 头部长度 sizeof(LdBleBridgeProtocolHead)
    uint8_t version;            // 协议版本号
    uint8_t bridge_count;       // 电子桥数量
    uint16_t total_pos;         // 全部路径点数
    uint16_t total_size;        // 文件大小
    uint64_t map_id;            // 地图ID，目前该ID和原始地图ID一致
} LdBleBridgeProtocolHead;

#define USERDATA_MP_DATA_DIR              "/userdata/mp_data/maps"                  // 用户数据目录
#define IOT_MAP_ZIP_FILE_DIR              "/userdata/mp_data/maps/map.tar.gz"       // iot地图压缩包
#define EXTENSION_BLUETOOTH_MAP_DIR       "/userdata/mp_data/maps/iot_map.bin"      // 处理后地图文件 协议头+数据体
#define EXTENSION_BLUETOOTH_BRIDGE_DIR    "/userdata/mp_data/maps/iot_bridge.bin"   // 处理后电子桥文件 协议头+数据体

#pragma pack(pop)

class RemoteMapManager
{
private:
    RemoteMapManager() : cur_map_id_(0), cur_map_path_id_(0) {}

public:
    static RemoteMapManager* Instance()
    {
        static RemoteMapManager instance;
        return &instance;
    }

    ~RemoteMapManager() {}

    void OnInit();

    /*
     * 获取地图id
    */
    uint64_t GetMapId();

    /**
     * 删除地图所有数据
     */
    void DeleteMap();

    /**
     * @brief 从共享内存写入地图路径数据到文件中
     * @param str_map_id 
     * @return true 
     * @return false 
     */
    bool LoadShmMapDataToFile(std::string& str_map_id);

    /**
     * @brief 从共享内存写入远程禁区到文件中
     * @return true 
     * @return false 
     */
    bool LoadShmMapForbidToFile();

    /**
     * @brief 修改地图数据
     * @param forbid_areas  添加的禁区信息
     * @param custom_areas  添加的自定义区域信息
     * @param dump_grass_areas  添加的倒草区域信息
     * @param ridable_areas  添加的骑线区域信息
     * @param edge_cutting_areas  添加的打边区域信息
     * @param delete_custom_areas  删除的自定义区域信息
     * @param delate_forbid_areas   删除的禁区信息
     * @param delete_remote_forbid_areas  删除的远程禁区信息
     * @param delete_dump_areas  删除的倒草区域信息
     * @param delete_ridable_areas  删除的骑线区域信息
     * @param delete_edge_cutting_areas  删除的打边区域信息
     * @param restore_custom_areas  划区割草模式参数恢复默认值
     * @param restore_region_areas  分区割草模式参数恢复默认值
     * @param restore_ridable_areas  骑线割草模式参数恢复默认值
     */
    void LoadMapAreaToFile(
        std::vector<MapAreaJson::ForbidArea>& forbid_areas,
        std::vector<MapAreaJson::CustomArea>& custom_areas,
        std::vector<MapAreaJson::DumpArea>& dump_grass_areas,
        std::vector<int>& delete_custom_areas,
        std::vector<int>& delete_forbid_areas,
        std::vector<int>& delete_remote_forbid_areas,
        std::vector<int>& delete_dump_areas,
        std::vector<MapAreaJson::RegionArea>& region_areas,
        std::vector<MapAreaJson::RidArea>& ridable_areas,
        std::vector<int>& delete_ridable_areas,
        const std::vector<MapAreaJson::EdgeCuttingArea>& edge_cutting_areas,
        const std::vector<int>& delete_edge_cutting_areas,
        std::vector<MapAreaJson::RestoreDefaultParam>& restore_custom_areas,
        std::vector<MapAreaJson::RestoreDefaultParam>& restore_region_areas, 
        std::vector<MapAreaJson::RestoreDefaultParam>& restore_ridable_areas
    );
 
    /**
     * @brief 修改骑线区域
     * 
     * @param ridable_areas 
     * @param delete_ridable_area 
     */
    void LoadMapRidAreaToFile(std::vector<MapAreaJson::RidArea> &ridable_areas, std::vector<int>& delete_ridable_area);

    /**'
     * 获取地图区域数据
     */
    void GetMapAllAreaInfo(std::string& str_map_area_info);

    /**'
     * 获取骑线区域数据
     */
    void GetMapAllRidAreaInfo(std::string& str_map_rid_area_info);
    
    /**
     * @brief 修改倒草区域
     * 
     * @param dump_grass_areas 
     * @param delete_dump_areas 
     */
    void LoadMapDumpAreaToFile(std::vector<MapAreaJson::DumpArea>& dump_grass_areas, std::vector<int>& delete_dump_areas);

    /**
     * @brief 打包地图
     * 
     * @return true 
     * @return false 
     */
    bool BuildMapFilePacket();

    /**
     * @brief 打包电子桥
     * 
     * @return true 
     * @return false 
     */
    bool BuildBridgeFilePacket();

    /**
     * @brief 打包iot地图压缩包
     * 包含地图文件、电子桥文件、区域文件
     * @return true 
     * @return false 
     */
    bool BuildIotMapTarGz(bool ignore_map_file = false);

    /**
     * @brief 获取区域文件id
     * @return std::string 区域文件id
     */
    std::string GetAreaId();

    void NaviUpdateParam();

    void NaviUpdateRidableBorderParam();

    void GetMapAreaInfo(MapAreaJson::MapAreaInfo& map_area_info);

    int SaveMapAreaInfo(MapAreaJson::MapAreaInfo& map_area_info);

private:
    void GetMapRidAreaInfo(MapAreaJson::MapRidAreaInfo& rid_area_info);

    void SaveMapRidAreaInfo(MapAreaJson::MapRidAreaInfo& rid_area_info);

private:
    uint64_t cur_map_id_;
    uint64_t cur_map_path_id_;

    std::mutex area_mutex_;
    std::mutex map_mutex_;
};