#include "param_handle.h"
#include "event_service.h"
#include "dev_param_info.h"
#include "dev_shm.h"
#include "ld_log.h"
#include "md5.h"
#include "status_manager_service.h"
#include <chrono>
#include <filesystem>
#include <nlohmann/json.hpp>

#define MUSIC_PATH  "/userdata/user_cfg/music"
#define MUSIC_DEFAULT_PATH "/userdata/user_cfg/music/default"
#define TMP_MUSIC_PATH "/tmp/music"
#define VOICE_PACK_DEST_PATH "/tmp/mowpack_tmp/voice_pack.bin"

#define MAX_VOICE_FILE_NUM 7
const std::array<std::string, MAX_VOICE_FILE_NUM> music_name = {"null", "girl_zh", "girl_en", "girl_de", "girl_it", "girl_es", "girl_au"};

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
    LOGD("ParamHandle::exec_handle ParamSet");
    if(data.volume){
        int value = data.volume.value();
        EventBusService::Instance()->SendEvent(EV_VOLUME_CTRL, &value, sizeof(value));
        DevParamInfo::volume = value;
    }
    if(data.mow_count){
        int value = data.mow_count.value();
        DevParamInfo::mow_count = value;
    }
    if(data.mow_mode){
        int value = data.mow_mode.value();
        DevParamInfo::mow_mode = value;
    }
    if(data.cutter_height){
        int value = data.cutter_height.value();
        EventBusService::Instance()->SendEvent(EV_CUTTER_HIGH_CHANGE, &value, sizeof(value));
        DevParamInfo::cutter_height = value;
    }
    if(data.rain_switch){
        int value = data.rain_switch.value();
        DevParamInfo::rain_switch = value;
    }
    if(data.rain_continue_time){
        int value = data.rain_continue_time.value();
        DevParamInfo::rain_continue_time = value;
    }
    if(data.anti_loss_switch){
        int value = data.anti_loss_switch.value();
        DevParamInfo::anti_loss_switch = value;
    }
    if(data.log_switch){
        int value = data.log_switch.value();
        DevParamInfo::log_switch = value;
    }
    if(data.indoor_switch){
        int value = data.indoor_switch.value();
        DevParamInfo::indoor_switch = value;
        if(value == 1){
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_ENTER);
        }else{
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_EXIT);
        }
        
    }
    if(data.drc_switch){
        LOGD("ParamHandle::exec_handle drc_switch");
        int value = data.drc_switch.value();
        DevParamInfo::drc_switch = value;
    }
    return 0;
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
    std::cout << "language: " << (int)language << std::endl;
    std::string music_md5 = data.music_md5;

    if((int)language > MAX_VOICE_FILE_NUM){
        LOGE("not support music_package[%d]", (int)language);
        return -1;
    }

    std::string str_dest_file = VOICE_PACK_DEST_PATH;
    std::string str_dest_temp_file = str_dest_file + "_tmp";

    // 新建临时文件
    if(fs::exists(str_dest_temp_file)){
        fs::remove_all(str_dest_temp_file);
    }
    std::ofstream os(str_dest_temp_file.c_str(), std::ios::binary);
    os.close();

    CloudDownloadInf cloud_download_inf;
    std::string download_param = "";

#if IOT_PLATFORM == AWS_IOT
    S3Protocol::DownLoadFileRequest s3_download_file_request;
    s3_download_file_request.url = music_url;
    s3_download_file_request.file_path = str_dest_temp_file;
    s3_download_file_request.is_silent = 0;

    download_param = nlohmann::json(s3_download_file_request).dump();

#endif

    cloud_download_inf.StartDownLoad(download_param, [this](int progress){
        voice_download_progress(progress);
    });

    auto start_clock = std::chrono::steady_clock::now();
    bool is_download_finished = false;
    bool is_download_success = false;
    while (!is_download_finished)
    {
        is_download_finished = cloud_download_inf.IsDownloadFinished(is_download_success);
        std::chrono::duration<double> diff = std::chrono::steady_clock::now() - start_clock;
        if(diff.count() > 600){
            cloud_download_inf.StopDownload();
            LOGE("voice download timeout %2f> 600", diff.count());
            is_download_success = false;
            ret = -1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    LOGD("voice download success");
    
    // 下载失败，删除临时文件
    fs::path dest_temp_path = str_dest_temp_file;
    if(!is_download_success){
        LOGE("voice download failed");
        return -1;
    }

    // MD5校验
    MD5 md5_t;
    char *md5out = md5_t.digestFile(str_dest_temp_file.c_str());

    if(strcmp(md5out, music_md5.c_str()) != 0){
        LOGE("voice download md5 check failed");
        return -1;
    }

    fs::path dest_path = str_dest_file;
    try {
        if(fs::exists(dest_path)){
            fs::remove_all(dest_path);
        }
        // 下载成功，重命名文件
        fs::copy(dest_temp_path, dest_path, fs::copy_options::update_existing);
        LOGD("voice language %d", (int)language);
        DevParamInfo::music_package = (int)language;

        // 删除临时文件
        if(fs::exists(dest_temp_path)){
            fs::remove(dest_temp_path);
        }
    } catch (const fs::filesystem_error& e) {
        std::cerr << e.what() << std::endl;
        LOGE("voice download copy file failed: %s", e.what());
        ret = -1;
    }

    if(ret == 0){
        ret = voice_file_config((int)language);
    }

    return ret;
}

int ParamHandle::voice_file_config(int music_package)
{
    try{
        std::string music_path = MUSIC_PATH;
        std::string temp_music_path = TMP_MUSIC_PATH;
        std::string music_default_path = MUSIC_DEFAULT_PATH;

        // 1. 删除旧缓冲文件
        for(auto& p: fs::directory_iterator(music_path))
        {
            fs::path p_path = p.path();
            std::string file_name = p_path.filename().string();

            if(strncmp(file_name.c_str(), "girl", 4) == 0 || strncmp(file_name.c_str(), "boy", 3) == 0){
                fs::remove(p_path);
            }
        }

        fs::remove_all(temp_music_path);
        fs::remove_all(music_default_path);

        if(!fs::exists(music_path)){
            fs::create_directories(music_path);
        }

        if(!fs::exists(music_default_path)){
            fs::create_directories(music_default_path);
        }

        if(!fs::exists(temp_music_path)){
            fs::create_directories(temp_music_path);
        }

        // 更新语音包
        // std::string download_path = VOICE_PACK_DEST_PATH;
        // std::string copy_path = temp_music_path + "/" + music_name.at(music_package);
        // std::string copy_default_path = music_default_path + "/" + music_name.at(music_package);

        // fs::copy(download_path, copy_path, fs::copy_options::update_existing);
        // fs::copy(download_path, copy_default_path, fs::copy_options::update_existing);

        // std::string tar_shell = "tar -zxf " + download_path + " -C " +temp_music_path;
        // system(tar_shell.c_str());

        char command[512] = {0};
        snprintf(command, sizeof(command), "chmod -R 777 %s", VOICE_PACK_DEST_PATH);
        LOGD("%s", command);
        system(command);
        memset(command, 0, sizeof(command));
        snprintf(command, sizeof(command), "cp -r %s %s/%s", VOICE_PACK_DEST_PATH, MUSIC_PATH, music_name[music_package].c_str());
        LOGD("%s", command);
        system(command);
        memset(command, 0, sizeof(command));
        snprintf(command, sizeof(command), "cp -r %s %s/%s", VOICE_PACK_DEST_PATH, MUSIC_DEFAULT_PATH, music_name[music_package].c_str());
        LOGD("%s", command);
        system(command);
        memset(command, 0, sizeof(command));
        snprintf(command, sizeof(command), "tar -zxf %s -C %s", VOICE_PACK_DEST_PATH, TMP_MUSIC_PATH);
        LOGD("%s", command);
        system(command);
    }
    catch (const fs::filesystem_error& e)
    {
       LOGE("voice file config file failed: %s", e.what());
       return -1;
    }
    return 0;
}

void ParamHandle::voice_download_progress(int progress)
{
    LOGI("voice download progress[%d]", progress);
}


