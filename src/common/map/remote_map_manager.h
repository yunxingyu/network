#pragma once

#include <string>
#include <mutex>
#include <cstdint>
#include <vector>
#include <nlohmann/json.hpp>
#include "map_area_json.h"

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
     * @param delete_custom_areas  删除的自定义区域信息
     * @param delate_forbid_areas   删除的禁区信息
     * @param delete_remote_forbid_areas  删除的远程禁区信息
     */
    void LoadMapAreaToFile(std::vector<MapAreaJson::ForbidArea>& forbid_areas, std::vector<MapAreaJson::CustomArea>& custom_areas,
        std::vector<MapAreaJson::DumpArea>& dump_grass_areas, std::vector<int>& delete_custom_areas, std::vector<int>& delate_forbid_areas, 
        std::vector<int>& delete_remote_forbid_areas, std::vector<int>& delete_dump_areas);
    
    /**
     * @brief 修改骑线区域
     * 
     * @param ridable_areas 
     * @param delete_ridable_area 
     */
    void LoadMapRidAreaToFile(std::vector<MapAreaJson::RidArea> &ridable_areas, std::vector<int>& delete_ridable_area);

    /**
     * @brief 获取地图以及建图路径数据
     * @param str_path_data 
     * @param map_buffer 
     * @param map_buffer_len 
     * @return true 
     * @return false 
     */
    bool GetPathAndMapInfo(std::string& str_path_data, std::vector<char>& map_buffer, uint64_t& map_buffer_len);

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

private:
    void GetMapAreaInfo(MapAreaJson::MapAreaInfo& map_area_info);

    void SaveMapAreaInfo(MapAreaJson::MapAreaInfo& map_area_info);

    void GetMapRidAreaInfo(MapAreaJson::MapRidAreaInfo& rid_area_info);

private:
    uint64_t cur_map_id_;
    uint64_t cur_map_path_id_;

    std::mutex area_mutex_;
    std::mutex map_mutex_;
};