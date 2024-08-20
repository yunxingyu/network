#include "param_handle.h"
#include "event_service.h"
#include "dev_param_info.h"
#include "dev_shm.h"
#include "cloud_download_inf.h"
#include "ld_log.h"
#include "md5.h"
#include <chrono>
#include <filesystem>

#define VOICE_PACK_DEST_PATH "/tmp/mowpack_tmp/voice_pack.bin"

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
    if(data.volume){
        int value = data.volume.value();
        int ret = EventBusService::Instance()->SendEvent(EV_VOLUME_CTRL, &value, sizeof(value));
        if(ret == 0)
        {
            DevParamInfo::volume = value;
        }else{
            LOGE("send volume_ctrl event failed: ret[%d]", ret);
        }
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
        int ret = EventBusService::Instance()->SendEvent(EV_CUTTER_HIGH_CHANGE, &value, sizeof(value));
        if(ret == 0)
        {
            DevParamInfo::cutter_height = value;
        }else{
            LOGE("send cutter_height event failed: ret[%d]", ret);
        }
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
    }
    return 0;
}

int ParamHandle::exec_handle(LDCtrlCmd::VoiceSet& data)
{
    int ret = -1;
#if IOT_PLATFORM == AWS_IOT
    ret = aws_s3_download_voice(data);
#endif
    if(ret == 0){
        // 发送UI “下载完成”屏显
        EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS);
    }
    return -1;
}

void ParamHandle::voice_download_progress(int progress)
{
    LOGI("voice download progress[%d]", progress);
}

int ParamHandle::aws_s3_download_voice(LDCtrlCmd::VoiceSet& data)
{
    int ret = 0;
    LDCtrlCmd::Language language = data.music_package;
    std::string category = data.category;
    std::string music_url = data.music_url;
    std::string music_md5 = data.music_md5;

    std::string str_dest_file = VOICE_PACK_DEST_PATH;
    std::string str_dest_temp_file = str_dest_file + "_tmp";

    CloudDownloadInf cloud_download_inf;
    cloud_download_inf.RegisterDownloadProgressCallback([this](int progress){
        voice_download_progress(progress);
    });
    cloud_download_inf.StartDownLoad(music_url, str_dest_temp_file);

    auto start_clock = std::chrono::steady_clock::now();
    bool is_download_finished = false;
    bool is_download_success = false;
    while (is_download_finished)
    {
        is_download_finished = cloud_download_inf.IsDownloadFinished(is_download_success);
        std::chrono::duration<double> diff = std::chrono::steady_clock::now() - start_clock;
        if(diff.count() > 600){
            cloud_download_inf.StopDownload();
            LOGE("voice download timeout %2f> 600", diff.count());
            is_download_success = false;
            ret = -1;
        }
        std::this_thread::sleep_for(std::chrono::seconds(30));
    }
    
    // 下载失败，删除临时文件
    fs::path dest_temp_path = str_dest_temp_file;
    if(!is_download_success){
        LOGE("voice download failed");
        ret = -1;
    }

    // MD5校验
    MD5 md5_t;
    char *md5out = md5_t.digestFile(str_dest_temp_file.c_str());

    if(strcmp(md5out, music_md5.c_str()) != 0){
        LOGE("voice download md5 check failed");
        ret = -1;
    }

    // 下载成功，重命名文件
    fs::path dest_path = str_dest_file;
    try {
        fs::copy(dest_temp_path, dest_path, fs::copy_options::update_existing);
        DevParamInfo::music_package = (int)language;
    } catch (const fs::filesystem_error& e) {
        std::cerr << e.what() << std::endl;
        LOGE("voice download copy file failed: %s", e.what());
        ret = -1;
    }

    // 删除临时文件
    try {
        if(fs::exists(dest_temp_path)){
            fs::remove(dest_temp_path);
        }
    }catch (const fs::filesystem_error& e) {
        std::cerr << e.what() << std::endl;
    }

    return ret;
}

