#include "param_handle.h"
#include "event_service.h"
#include "dev_param_info.h"
#include "dev_shm.h"
#include "ld_log.h"
#include "md5.h"
#include "file_utils.h"
#include "status_manager_service.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

#define MUSIC_PATH  "/userdata/user_cfg/music"
#define MUSIC_DEFAULT_PATH "/userdata/user_cfg/music/default"
#define TMP_MUSIC_PATH "/tmp/music"
#define VOICE_PACK_DEST_PATH "/tmp/mowpack_tmp"

//#define MAX_VOICE_FILE_NUM 8
const std::array<std::string, MAX_VOICE_FILE_NUM> g_music_name = {"null", "girl_zh", "girl_en", "girl_de", "girl_it", "girl_es", "girl_au", "girl_fr"};

namespace fs = std::filesystem;

ParamHandle::ParamHandle()
{
    
}

ParamHandle::~ParamHandle()
{

}

void ParamHandle::OnInit()
{

}

int ParamHandle::exec_handle(LDCtrlCmd::ParamSet& data)
{
    int nret = -1;
    LOGD("ParamHandle::exec_handle ParamSet");
    if(data.volume){
        int value = data.volume.value();
        EventBusService::Instance()->SendEvent(EV_VOLUME_CTRL, &value, sizeof(value));
        DevParamInfo::volume = value;
        nret = 1;
    }
    if(data.mow_count){
        int value = data.mow_count.value();
        DevParamInfo::mow_count = value;
        nret = 1;
    }
    if(data.mow_mode){
        int value = data.mow_mode.value();
        DevParamInfo::mow_mode = value;
        nret = 1;
    }
    if(data.cutter_height){
        int value = data.cutter_height.value();
        EventBusService::Instance()->SendEvent(EV_CUTTER_HIGH_CHANGE, &value, sizeof(value));
        DevParamInfo::cutter_height = value;
        nret = 1;
    }
    if(data.rain_switch){
        int value = data.rain_switch.value();
        DevParamInfo::rain_switch = value;
        nret = 1;
    }
    if(data.rain_continue_time){
        int value = data.rain_continue_time.value();
        DevParamInfo::rain_continue_time = value;
        nret = 1;
    }
    if(data.anti_loss_switch){
        int value = data.anti_loss_switch.value();
        DevParamInfo::anti_loss_switch = value;
        nret = 1;
    }
    if(data.log_switch){
        int value = data.log_switch.value();
        DevParamInfo::log_switch = value;
        nret = 1;
    }
    if(data.indoor_switch){
        int value = data.indoor_switch.value();
        DevParamInfo::indoor_switch = value;
        if(value == 1){
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_ENTER);
        }else{
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_EXIT);
        }
        nret = 1;
    }
    if(data.drc_switch){
        int value = data.drc_switch.value();
        DevParamInfo::drc_switch = value;
        nret = 1;
    }
    return nret;
}

int ParamHandle::exec_handle(LDCtrlCmd::VoiceSet& data)
{
    int ret = -1;
#if IOT_PLATFORM == AWS_IOT
    std::unique_lock<std::mutex> lock(voice_mutex_, std::defer_lock);
    if(!lock.try_lock()){
        LOGE("voice_set is busy, operation not allow");
        return -1;
    }
    
    ret = aws_s3_download_voice(data);
#endif
    if(ret == 0){
        // 发送UI “下载完成”屏显
        EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS);
        return 1;
    }
    return -1;
}

int ParamHandle::exec_handle(LDCtrlCmd::GetAllProperty& data)
{
    LOGD("ParamHandle::exec_handle GetAllProperty");
    StatusManagerService::Instance()->ReqUpdateAllStatus();
    return 0;
}

int ParamHandle::aws_s3_download_voice(LDCtrlCmd::VoiceSet& data)
{
    int ret = 0;
    LDCtrlCmd::Language language = data.music_package;
    std::string category = data.category;
    std::string music_url = data.music_url;
    std::string music_md5 = data.music_md5;

    if((int)language > MAX_VOICE_FILE_NUM){
        LOGE("not support music_package[%d]", (int)language);
        return -1;
    }

    std::string str_voice_root_dir = VOICE_PACK_DEST_PATH;
    if (fs::exists(str_voice_root_dir) == false) {
        // mowpack_tmp目录不存在 创建
        fs::create_directories(str_voice_root_dir);
    }

    std::string str_voice_down_file = str_voice_root_dir + "/voice_pack.bin";
    LOGD("str_voice_down_file: %s", str_voice_down_file.c_str());
    if (fs::exists(str_voice_down_file)) {
        // voice_pack.bin文件存在 删除
        fs::remove_all(str_voice_down_file);
    }

    CloudDownloadInf cloud_download_inf;
    std::string download_param = "";

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::DownLoadFileRequest s3_download_file_request;
    s3_download_file_request.url = music_url;
    s3_download_file_request.file_path = str_voice_down_file;
    s3_download_file_request.is_silent = 0;

    download_param = nlohmann::json(s3_download_file_request).dump();

#endif

    DevParamInfo::voice_progress = 0;
    DevParamInfo::voice_status = "downloading";
    DevParamInfo::voice_status_id = (int)language;
    
    int down_load_timeout = 600 * 2;  // 超时时间改为20min
    cloud_download_inf.StartDownLoad(download_param, [this](int progress){
        voice_download_progress(progress);
    }, down_load_timeout);

    auto start_clock = std::chrono::steady_clock::now();
    bool is_download_finished = false;
    bool is_download_success = false;
    while (!is_download_finished)
    {
        is_download_finished = cloud_download_inf.IsDownloadFinished(is_download_success);
        std::chrono::duration<double> diff = std::chrono::steady_clock::now() - start_clock;
        if(diff.count() > down_load_timeout){
            // cloud_download_inf.StopDownload();
            LOGE("voice download timeout %2f> 600", diff.count());
            is_download_success = false;
            ret = -1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    LOGD("voice download end");
    
    if(!is_download_success){
        LOGE("voice download failed");
        DevParamInfo::voice_status = "download_failed";
        DevParamInfo::voice_progress = 0;
        return -1;
    }
    // MD5校验
    MD5 md5_t;
    char *md5out = md5_t.digestFile(str_voice_down_file.c_str());

    if(strcmp(md5out, music_md5.c_str()) != 0){
        LOGE("voice download md5 check failed");
        DevParamInfo::voice_status = "md5_error";
        DevParamInfo::voice_progress = 0;
        return -1;
    }

    ret = voice_file_config((int)language, str_voice_down_file);
    return ret;
}

int ParamHandle::voice_file_config(int music_package, const std::string& download_file_path)
{
    try{
        std::string music_path = MUSIC_PATH;
        std::string temp_music_path = TMP_MUSIC_PATH;
        // std::string music_default_path = MUSIC_DEFAULT_PATH;

        for(auto& p: fs::directory_iterator(music_path))
        {
            fs::path p_path = p.path();
            std::string file_name = p_path.filename().string();

            // 删除girl和boy开头文件
            if(strncmp(file_name.c_str(), "girl", 4) == 0 || strncmp(file_name.c_str(), "boy", 3) == 0){
                fs::remove(p_path);
            }
        }
        FileUtils::RemoveAllFile(TMP_MUSIC_PATH);
        // FileUtils::RemoveAllFile(MUSIC_DEFAULT_PATH);

        // 2. 更新语音包
        char command[512] = {0};
        snprintf(command, sizeof(command), "chmod -R 777 %s", download_file_path.c_str());
        //LOGD("voice_file_config. cmd:[%s]", command);
        int rett = system(command);
        LOGD("voice_file_config. cmd:[%s] ret:[%d]", command, rett);
        memset(command, 0, sizeof(command));
        snprintf(command, sizeof(command), "cp %s %s/%s", download_file_path.c_str(), MUSIC_PATH, g_music_name[music_package].c_str());
        //LOGD("%s", command);
        rett = system(command);
        LOGD("voice_file_config. cmd:[%s] ret:[%d]", command, rett);
        // memset(command, 0, sizeof(command));
        // snprintf(command, sizeof(command), "cp %s %s/%s", download_file_path.c_str(), MUSIC_DEFAULT_PATH, music_name[music_package].c_str());
        // LOGD("%s", command);
        // system(command);
        memset(command, 0, sizeof(command));
        snprintf(command, sizeof(command), "tar -zxf %s -C %s", download_file_path.c_str(), TMP_MUSIC_PATH);
        //LOGD("%s", command);
        rett = system(command);
        LOGD("voice_file_config. cmd:[%s] ret:[%d]", command, rett);

        // 更新 music_cfg
        const std::string music_cfg = "/userdata/user_cfg/music/music_cfg"; 
        std::ofstream outfile(music_cfg.c_str());
        if (outfile.is_open()) {
            outfile << "{\"music_language\" : \"" << g_music_name[music_package] << "\"}";
            outfile.close();
            LOGD("voice_file_config. write music_cfg success music_name:[%s] .... ", g_music_name[music_package].c_str());
        } else {
            LOGE("voice_file_config. write music_cfg error music_name:[%s] .... ", g_music_name[music_package].c_str());
        }       

    }
    catch (const fs::filesystem_error& e)
    {
       DevParamInfo::voice_status = "failed";
       DevParamInfo::voice_progress = 0;
       LOGE("voice file config file failed: %s", e.what());
       return -1;
    }
    DevParamInfo::voice_status = "success";
    DevParamInfo::music_package = music_package;
    return 0;
}

void ParamHandle::voice_download_progress(int progress)
{
    if(cur_download_voice_progress_ != progress){
        cur_download_voice_progress_ = progress;
        LOGD("voice download progress[%d]", progress);
        DevParamInfo::voice_progress = progress;
        //DevParamInfo::voice_status = "downloading";
    }
}


