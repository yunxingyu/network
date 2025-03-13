#pragma once

#include <vector>
#include <string>
#include <set>
#include <mutex>

class RecordFileManager {
public:
    RecordFileManager() {}
    ~RecordFileManager() {}

    void OnInit();

    void SaveRecordFile(const std::string& mow_report_time, int mode);

    void EntryRecordFile(std::set<std::string>& file_list);

    void DeleteAllRecordFile();

private:
    void SaveMowRecordFile(const std::string& file_path, const std::string& mow_report_time, int mode);

    void SaveMapDataFile(const std::string& map_data_file, const std::string& map_path_file);

    void SaveMapAreaFile(const std::string& map_area_file);
private:
    std::mutex m_mutex;
};