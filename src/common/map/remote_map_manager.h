#pragma once

#include <string>
#include <mutex>
#include <cstdint>
#include <vector>

class RemoteMapManager
{
private:
    RemoteMapManager() {}

public:
    static RemoteMapManager* Instance()
    {
        static RemoteMapManager instance;
        return &instance;
    }

    ~RemoteMapManager() {}

    void OnInit();

    uint64_t GetMapId();

    void DeleteMap();

    bool LoadShmMapDataToFile(std::string& str_map_id);

    bool LoadShmMapForbidToFile();

    bool SaveMapAreaToFile(std::string str_area_info);

    bool GetPathAndMapInfo(std::string& str_path_data, std::vector<char>& map_buffer, uint64_t& map_buffer_len);

    void GetForbidInfo(std::string& str_forbid_info);

    void GetAreaInfo(std::string& str_area_info);

private:
    uint64_t cur_map_id_;
    uint64_t cur_map_path_id_;

    std::mutex area_mutex_;
    std::mutex forbid_mutex_;
    std::mutex map_mutex_;
};