#include "record_file_manager.h"
#include <filesystem>
#include "path_util.h"
#include "map_data.h"
#include "file_utils.h"
#include "remote_map_manager.h"

#define  MOW_RECORD_PATH_DIR "/mnt/UDISK/mow_record"  //割草记录文件存储位置

namespace fs = std::filesystem;

void RecordFileManager::OnInit()
{
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    if(!fs::exists(mow_record_dir)){
        fs::create_directory(mow_record_dir);
    }

    // 超过10个删除
    std::set<std::string> file_list;
    EntryRecordFile(file_list);

    int file_list_size = file_list.size();
    if(file_list_size > 10){
        for(auto it = file_list.begin(); it != file_list.end(); it++){
            file_list_size --;
            fs::remove(*it);

            if(file_list_size <= 10){
                break;
            }
        }
    }
}

void RecordFileManager::SaveRecordFile(const std::string& mow_report_time, int mode)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    // 超过10个删除
    std::set<std::string> file_list;
    EntryRecordFile(file_list);

    try{
        int file_list_size = file_list.size();
        if(file_list_size > 10){
            for(auto it = file_list.begin(); it != file_list.end(); it++){
                file_list_size --;
                fs::remove(*it);

                if(file_list_size <= 10){
                    break;
                }
            }
        }
    }catch(std::filesystem::filesystem_error& e){
        
    }

    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    if(!fs::exists(mow_record_dir)){
        fs::create_directory(mow_record_dir);
    }

    std::string mow_record_root_dir = mow_record_dir + "/record_data_" + mow_report_time;
    if(!fs::exists(mow_record_root_dir)){
        fs::create_directory(mow_record_root_dir);
    }

    std::string mow_record_file = mow_record_root_dir + "/" + "record_data_" + mow_report_time + ".txt";
    std::string mow_record_path_file = mow_record_root_dir + "/" + mow_report_time + "_path.txt";
    std::string mow_record_map_file = mow_record_root_dir + "/" + mow_report_time + "_map.txt";
    std::string mow_record_map_area_file = mow_record_root_dir + "/" + mow_report_time + "_area.txt";

    SaveMowRecordFile(mow_record_file, mow_report_time, mode);
    SaveMapDataFile(mow_record_map_file, mow_record_path_file);
    SaveMapAreaFile(mow_record_map_area_file);

    LOGI("mow_record_file exists:%d ...", fs::exists(mow_record_file));
    LOGI("mow_record_path_file exists:%d ...", fs::exists(mow_record_path_file));
    LOGI("mow_record_map_file exists:%d ...", fs::exists(mow_record_map_file));
    LOGI("mow_record_map_area_file exists:%d ...", fs::exists(mow_record_map_area_file));

    char command[612] = {0};
    std::string zip_name = "record_data_" + mow_report_time;
    snprintf(command, sizeof(command), "cd %s && tar -zcvf %s.tar.gz %s", mow_record_dir.c_str(), zip_name.c_str(), zip_name.c_str());
    system(command);
    memset(command, 0, sizeof(command));
    snprintf(command, sizeof(command), "cd %s && rm -rf %s", mow_record_dir.c_str(), zip_name.c_str());
    system(command);
}

void RecordFileManager::EntryRecordFile(std::set<std::string>& file_list)
{
    std::string mow_record_dir = MOW_RECORD_PATH_DIR;
    
    try{
        for (auto const& dir_entry : std::filesystem::directory_iterator(mow_record_dir))
        {
            if(dir_entry.status().type() == std::filesystem::file_type::regular){
                std::string extension = dir_entry.path().extension().string();
                // LOGD("========extension====%s", extension.c_str());
                if(extension == ".gz"){
                    file_list.insert(dir_entry.path().string());
                }

            }
        }
    }catch(std::filesystem::filesystem_error& e){
        
    }
}

void RecordFileManager::DeleteAllRecordFile()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    try{
        std::string mow_record_dir = MOW_RECORD_PATH_DIR;
        fs::remove_all(mow_record_dir);
        fs::create_directory(mow_record_dir);
    }catch(std::filesystem::filesystem_error& e){
        
    }
}

void RecordFileManager::SaveMowRecordFile(const std::string& file_name, const std::string& mow_report_time,int ntype)
{
    nlohmann::json mow_record_json;
    PathUtil::Instance()->GetMowRecordData(mow_record_json, mow_report_time, ntype); // 获取割草记录数据
    std::string mow_data = mow_record_json.dump();
    if (FileUtils::FileExist(file_name.c_str()) == false) {
        FileUtils::CreateEmptyFile(file_name.c_str());
        FileUtils::WriteBinaryFile(file_name.c_str(), mow_data.c_str(), mow_data.length());
    }else{
        FileUtils::WriteBinaryFile(file_name.c_str(), mow_data.c_str(), mow_data.length());
    }
}

void RecordFileManager::SaveMapDataFile(const std::string& map_data_file, const std::string& map_path_file)
{
    MowPath mow_path;
    uint64_t path_id = 0;
    uint32_t start_pos = 0;
    if(PathUtil::Instance()->GetPathData(0, mow_path, start_pos, false)){
        path_id = mow_path.path_id;
        std::vector<char> buffer;
        uint64_t buffer_len = 0;
        PathUtil::Instance()->ParseHistoryPath(mow_path, 0, buffer, buffer_len);

        if (FileUtils::FileExist(map_path_file.c_str()) == false) {
            FileUtils::CreateEmptyFile(map_path_file.c_str());
            FileUtils::WriteBinaryFile(map_path_file.c_str(), buffer.data(), buffer_len);
        }else{
            FileUtils::WriteBinaryFile(map_path_file.c_str(), buffer.data(), buffer_len);
        }
    }

    MapData map_data;
    if(PathUtil::Instance()->GetMapData(map_data)){
        uint64_t map_id = map_data.GetId();
        if(map_id == 0){
            LOGE("shm map id is 0!");
        }else{
            std::vector<char> map_buffer;
            uint64_t map_buffer_len;
            PathUtil::Instance()->ParseMapData(map_data, path_id, map_buffer, map_buffer_len);

            if (FileUtils::FileExist(map_data_file.c_str()) == false) {
                FileUtils::CreateEmptyFile(map_data_file.c_str());
                FileUtils::WriteBinaryFile(map_data_file.c_str(), map_buffer.data(), map_buffer_len);
            }else{
                FileUtils::WriteBinaryFile(map_data_file.c_str(), map_buffer.data(), map_buffer_len);
            }
        }
    }
}

void RecordFileManager::SaveMapAreaFile(const std::string& map_area_file)
{
    std::string str_map_area_data;
    RemoteMapManager::Instance()->GetMapAllAreaInfo(str_map_area_data);

    if (FileUtils::FileExist(map_area_file.c_str()) == false) {
        FileUtils::CreateEmptyFile(map_area_file.c_str());
        FileUtils::WriteBinaryFile(map_area_file.c_str(), str_map_area_data.c_str(), str_map_area_data.length());
    }else{
        FileUtils::WriteBinaryFile(map_area_file.c_str(), str_map_area_data.c_str(), str_map_area_data.length());
    }
}