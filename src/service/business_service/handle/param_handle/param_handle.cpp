#include "param_handle.h"
#include "model_info.h"
#include "connect_status.h"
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
#include <dirent.h>

#define MUSIC_PATH  "/userdata/user_cfg/music"
#define MUSIC_DEFAULT_PATH "/userdata/user_cfg/music/default"
#define MUSIC_CONFIG_PATH   "/userdata/user_cfg/music/music_cfg"
#define TMP_MUSIC_PATH "/tmp/music"
#define VOICE_PACK_DEST_PATH "/tmp/mowpack_tmp"

//#define MAX_VOICE_FILE_NUM 8
const std::array<std::string, MAX_VOICE_FILE_NUM> g_music_name = {"null", "girl_zh", "girl_en", "girl_de", "girl_it", "girl_es", "girl_au", "girl_fr"};

namespace fs = std::filesystem;

bool ReadNlohmannJson(const std::string &file_path, nlohmann::json &json_data) {
    std::ifstream infile(file_path);
    if (!infile.is_open()) {
        LOGE("ReadNlohmannJson open file[%s] error...", file_path.c_str());
        return false;
    }
    infile >> json_data;
    infile.close();
    return true;
}
bool WriteNlohmannJson(const std::string &file_path, const nlohmann::json &json_data) {
    // return (-1 == FileUtils::WriteBinaryFile(file_path, json_data.dump(4),json_data.dump(4).size()));
    std::ofstream outfile(file_path);
    if (!outfile.is_open()) {
        LOGE("WriteNlohmannJson open file[%s] error...", file_path.c_str());
        return false;
    }
    outfile << json_data.dump(4);
    outfile << "\n";
    outfile.flush();
    outfile.close();
    return true;
}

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
    if (data.volume) {
        int value = data.volume.value();
        EventBusService::Instance()->SendEvent(EV_VOLUME_CTRL, &value, sizeof(value));
        DevParamInfo::volume = value;
        nret = 1;
        LOGD("volume:%d", value);
    }
    if (data.mow_count) {
        int value = data.mow_count.value();
        DevParamInfo::mow_count = value;
        nret = 1;
        LOGD("mow_count:%d", value);
    }
    if (data.mow_mode) {
        int value = data.mow_mode.value();
        DevParamInfo::mow_mode = value;
        nret = 1;
        LOGD("mow_mode:%d", value);
    }
    if (data.cutter_height) {
        int value = data.cutter_height.value();
        EventBusService::Instance()->SendEvent(EV_CUTTER_HIGH_CHANGE, &value, sizeof(value));
        DevParamInfo::cutter_height = value;
        nret = 1;
        LOGD("cutter_height:%d", value);
    }
    if (data.mow_head) {
        int value = data.mow_head.value();
        DevParamInfo::mow_head = value;
        nret = 1;
        LOGD("mow_head:%d", value);
    }
    if (data.rid_switch) {
        int value = data.rid_switch.value();
        EventBusService::Instance()->SendEvent(EV_SET_MOW_RIDE_BORDER_CMD, &value, sizeof(value));
        DevParamInfo::rid_switch = value;
        nret = 1;
        LOGD("rid_switch:%d", value);
    }
    if (data.enable_adaptive_head) {
        int value = data.enable_adaptive_head.value();
        DevParamInfo::enable_adaptive_head = value;
        nret = 1;
        LOGD("enable_adaptive_head:%d", value);
    }
    if (data.nest_switch) {
        int value = data.nest_switch.value();
        EventBusService::Instance()->SendEvent(EV_SET_MOW_NEST_CMD, &value, sizeof(value));
        DevParamInfo::nest_switch = value;
        nret = 1;
        LOGD("nest_switch:%d", value);
    }
    if (data.rain_switch) {
        int value = data.rain_switch.value();
        DevParamInfo::rain_switch = value;
        nret = 1;
        LOGD("rain_switch:%d", value);
    }
    if (data.rain_continue_time) {
        int value = data.rain_continue_time.value();
        DevParamInfo::rain_continue_time = value;
        nret = 1;
        LOGD("rain_continue_time:%d", value);
    }
    if (data.anti_loss_switch) {
        int value = data.anti_loss_switch.value();
        DevParamInfo::anti_loss_switch = value;
        nret = 1;
        LOGD("anti_loss_switch:%d", value);
    }
    if (data.log_switch) {
        int value = data.log_switch.value();
        DevParamInfo::log_switch = value;
        nret = 1;
        LOGD("log_switch:%d", value);
    }
    if (data.indoor_switch) {
        int value = data.indoor_switch.value();
        DevParamInfo::indoor_switch = value;
        if (value == 1) {
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_ENTER);
        } else {
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_EXIT);
        }
        nret = 1;
        LOGD("indoor_switch:%d", value);
    }
    if (data.work_mode) {
        int value = data.work_mode.value();
        DevParamInfo::work_mode = value;
        nret = 1;
        LOGD("work_mode:%d", value);
    }
    if (data.mow_collect) {
        if (data.mow_collect->mow_count) {
            int value = data.mow_collect->mow_count.value();
            DevParamInfo::grass_collect_mow_count = value;
            nret = 1;
            LOGD("grass_collect_mow_count:%d", value);
        }
        if (data.mow_collect->cutter_level) {
            int value = data.mow_collect->cutter_level.value();
            DevParamInfo::grass_collect_cutter_level = value;
            nret = 1;
            LOGD("grass_collect_cutter_level:%d", value);
        }
        if (data.mow_collect->mow_speed) {
            int value = data.mow_collect->mow_speed.value();
            DevParamInfo::grass_collect_mow_speed = value;
            nret = 1;
            LOGD("grass_collect_mow_speed:%d", value);
        }
        if (data.mow_collect->path_space) {
            int value = data.mow_collect->path_space.value();
            DevParamInfo::grass_collect_path_space = value;
            nret = 1;
            LOGD("grass_collect_path_space:%d", value);
        }
    }
    if (data.mow_sweep) {
        if (data.mow_sweep->mow_count) {
            int value = data.mow_sweep->mow_count.value();
            DevParamInfo::leaf_collect_mow_count = value;
            nret = 1;
            LOGD("leaf_collect_mow_count:%d", value);
        }
        if (data.mow_sweep->cutter_level) {
            int value = data.mow_sweep->cutter_level.value();
            DevParamInfo::leaf_collect_cutter_level = value;
            nret = 1;
            LOGD("leaf_collect_cutter_level:%d", value);
        }
        if (data.mow_sweep->mow_speed) {
            int value = data.mow_sweep->mow_speed.value();
            DevParamInfo::leaf_collect_mow_speed = value;
            nret = 1;
            LOGD("leaf_collect_mow_speed:%d", value);
        }
        if (data.mow_sweep->path_space) {
            int value = data.mow_sweep->path_space.value();
            DevParamInfo::leaf_collect_path_space = value;
            nret = 1;
            LOGD("leaf_collect_path_space:%d", value);
        }
    }
    if (data.mow_shred) {
        if (data.mow_shred->mow_count) {
            int value = data.mow_shred->mow_count.value();
            DevParamInfo::fragment_collect_mow_count = value;
            nret = 1;
            LOGD("fragment_collect_mow_count:%d", value);
        }
        if (data.mow_shred->cutter_level) {
            int value = data.mow_shred->cutter_level.value();
            DevParamInfo::fragment_collect_cutter_level = value;
            nret = 1;
            LOGD("fragment_collect_cutter_level:%d", value);
        }
        if (data.mow_shred->mow_speed) {
            int value = data.mow_shred->mow_speed.value();
            DevParamInfo::fragment_collect_mow_speed = value;
            nret = 1;
            LOGD("fragment_collect_mow_speed:%d", value);
        }
        if (data.mow_shred->path_space) {
            int value = data.mow_shred->path_space.value();
            DevParamInfo::fragment_collect_path_space = value;
            nret = 1;
            LOGD("fragment_collect_path_space:%d", value);
        }
    }
    if (data.restore_default) {
        int value = data.restore_default.value();
        // 全局集草、集落叶、碎草参数恢复默认
        if (value == 1) {
            DevParamInfo::grass_collect_mow_count = 1;
            DevParamInfo::grass_collect_cutter_level = 2;
            DevParamInfo::grass_collect_mow_speed = 400;
            DevParamInfo::grass_collect_path_space = 1;
        } else if (value == 2) {
            DevParamInfo::leaf_collect_mow_count = 2;
            DevParamInfo::leaf_collect_cutter_level = 2;
            DevParamInfo::leaf_collect_mow_speed = 300;
            DevParamInfo::leaf_collect_path_space = 0;
        } else if (value == 3) {
            DevParamInfo::fragment_collect_mow_count = 1;
            DevParamInfo::fragment_collect_cutter_level = 1;
            DevParamInfo::fragment_collect_mow_speed = 400;
            DevParamInfo::fragment_collect_path_space = 1;
        }
        nret = 1;
        LOGD("restore_default:%d", value);
    }
    return nret;
}

int ParamHandle::exec_handle(LDCtrlCmd::NestParamSet& data)
{
    int nret = -1;
    LOGD("ParamHandle::exec_handle NestParamSet");

    if (data.mow_count) {
        int value = data.mow_count.value();
        int cur_count = -1;
        cur_count = mp_cfg_.GetInt("nest_mow_count", cur_count);
        LOGD("+++++++++++++++++++++++=LDCtrlCmd::NestParamSet recv count, cur_count:%d, count:%d", cur_count, value);
        if (cur_count != value) {
            DevParamInfo::nest_mow_count = value;
            nret = 1;
            mp_cfg_.SetInt("nest_mow_count", value);
            EventBusService::Instance()->SendEvent(EV_CHANGE_CHARGER_MOW_COUNT, &value, sizeof(value));
        }
    }
    if (data.cutter_height) {
        int height = data.cutter_height.value();
        int cur_height = -1;
        cur_height = mp_cfg_.GetInt("nest_cutter_height", cur_height);
        LOGD("+++++++++++++++++++++++=LDCtrlCmd::NestParamSet recv height, cur_height:%d, height:%d", cur_height, height);
        if (cur_height != height) {
            DevParamInfo::nest_cutter_height = height;
            nret = 1;
            mp_cfg_.SetInt("nest_cutter_height", height);
            EventBusService::Instance()->SendEvent(EV_CHANGE_CHARGER_MOW_HEIGHT, &height, sizeof(height));
        }
    }
    if (data.pobctl_switch) {
        int pobctl_switch = data.pobctl_switch.value();
        int cur_pobctl_switch = -1;
        cur_pobctl_switch = mp_cfg_.GetInt("nest_visual_ignore_obstacle_switch", cur_pobctl_switch);
        LOGD("+++++++++++++++++++++++=LDCtrlCmd::NestParamSet recv pobctl_switch, cur_pobctl_switch:%d, pobctl_switch:%d", cur_pobctl_switch, pobctl_switch);
        if (cur_pobctl_switch != pobctl_switch) {
            DevParamInfo::nest_pobctl_switch = pobctl_switch;
            nret = 1;
            mp_cfg_.SetInt("nest_visual_ignore_obstacle_switch", pobctl_switch);
        }
    }
    if (data.pobctl_level) {
        int pobctl_level = data.pobctl_level.value();
        int cur_pobctl_level = 1;
        cur_pobctl_level = mp_cfg_.GetInt("nest_obstacle_avoid_level", cur_pobctl_level);
        LOGD("+++++++++++++++++++++++=LDCtrlCmd::NestParamSet recv pobctl_level, cur_pobctl_level:%d, pobctl_level:%d", cur_pobctl_level, pobctl_level);
        if (cur_pobctl_level != pobctl_level) {
            DevParamInfo::nest_pobctl_level = pobctl_level;
            nret = 1;
            mp_cfg_.SetInt("nest_obstacle_avoid_level", pobctl_level);
        }
    }
    if (data.cutter_level) {
        int cutter_level = data.cutter_level.value();
        int nest_cutter_level = -1;
        nest_cutter_level = mp_cfg_.GetInt("nest_cutter_level", nest_cutter_level);
        LOGD("+++++++++++++++++++++++=LDCtrlCmd::NestParamSet recv cutter_level, nest_cutter_level:%d, cutter_level:%d", nest_cutter_level, cutter_level);
        if (nest_cutter_level != cutter_level) {
            DevParamInfo::nest_cutter_level = cutter_level;
        }
    }
    return nret;
}

int ParamHandle::exec_handle(LDCtrlCmd::VoiceSet &data) {
    int ret = -1;
    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        std::unique_lock<std::mutex> lock(voice_mutex_, std::defer_lock);
        if (!lock.try_lock()) {
            LOGE("voice_set is busy, operation not allow");
            return -1;
        }

        if (VoiceVerCompare(data)) {
            // 版本相同，本地包已就绪，直接用 MUSIC_PATH 里的包切换。
            // 不能调 voice_file_config：它会先删本地包、再从 /tmp/mowpack_tmp/voice_pack.bin 恢复，导致切换失败或播错语音
            if (SwitchVoice(data)) {
                DevParamInfo::music_cfg_change = true;
                return 1;
            }
            LOGE("switch local voice pack failed, fallback to download");
            // 本地包缺失/损坏则继续下载重建
        }
        ret = aws_s3_download_voice(data); // 可能会阻塞
    }
    if (ret == 0) {
        if (voice_file_config(data.english_name + '_' + data.sex) != 1) { // 安装新下载的语音包
            LOGE("voice file config failed");
            DevParamInfo::voice_status = "failed";
            DevParamInfo::voice_progress = 0;
            return -1;
        }
        if (SwitchVoice(data)) // 修改配置文件 // 安装成功则切换
        {
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS); // 发送UI “下载完成”屏显
            DevParamInfo::music_cfg_change = true;
            return 1;
        }
        LOGE("download ok but switch voice failed");
        DevParamInfo::voice_status = "failed";
        DevParamInfo::voice_progress = 0;
    }
    return -1;
}

bool ParamHandle::VoiceVerCompare(LDCtrlCmd::VoiceSet& newdata)
{
    LOGD("VoiceVerCompare. +++++++ ");
    nlohmann::json j;
    if(!ReadNlohmannJson(MUSIC_CONFIG_PATH, j)) {
        return false;
    }
    std::string download_music_name = newdata.english_name + '_' + newdata.sex;
    std::string cur_music_name("");
    std::string cur_music_version("");
    if (j.contains("music_language")) {
        cur_music_name = j["music_language"].get<std::string>();
        LOGD("VoiceVerCompare. cur_music_name: [%s] download_music_name: [%s]", cur_music_name.c_str(), download_music_name.c_str());
    }

    if (j.contains(download_music_name.c_str())) {
        cur_music_version = j[download_music_name.c_str()].get<std::string>();
        LOGD("VoiceVerCompare. cur_music_version:[%s]", cur_music_version.c_str());
    }
    else{
        LOGD("VoiceVerCompare. no contains:[%s]", download_music_name.c_str());
    }

    bool bret = false;
    if (cur_music_version == newdata.version) {
        bret = true;
    }
    LOGD("VoiceVerCompare. bret:%d ------- ", bret);    
    return bret;
}

bool ParamHandle::SwitchVoice(LDCtrlCmd::VoiceSet &newdata) {
    LOGD("SwitchVoice. +++++++ ");
    auto download_music_name = newdata.english_name + '_' + newdata.sex;
    bool bret = false;
    DIR *dir = opendir(MUSIC_PATH);
    if (dir != nullptr) {
        struct dirent *entry;
        char file_path[512] = {0};
        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }
            if (strcmp(entry->d_name, download_music_name.c_str()) == 0) {
                snprintf(file_path, sizeof(file_path), "%s/%s", MUSIC_PATH, entry->d_name);
                LOGD("set_music_name:%s, file_path:%s", entry->d_name, file_path);

                FileUtils::RemoveAllFile(TMP_MUSIC_PATH);
                fs::create_directories(TMP_MUSIC_PATH); // /tmp 为 tmpfs，开机后可能无此目录，tar 前先创建

                char command[1024] = {0};
                snprintf(command, sizeof(command), "tar -zxf %s -C %s", file_path, TMP_MUSIC_PATH);
                LOGD("%s", command);
                int rett = system(command);
                LOGD("SwitchVoice. cmd:[%s] ret:[%d]", command, rett);
                if (rett != 0) {
                    // 解压失败（本地包损坏），清理残留，返回失败让上层走下载重建
                    LOGE("tar extract voice pack failed, ret:[%d]", rett);
                    FileUtils::RemoveAllFile(TMP_MUSIC_PATH);
                    break;
                }
                bret = true;
                break;
            }
        }
        closedir(dir);
    }
    if (bret) {
        LOGD("SwitchVoice music success ... ");
        nlohmann::json j;
        if (ReadNlohmannJson(MUSIC_CONFIG_PATH, j)) {
            j["music_language"] = download_music_name;
            j[download_music_name.c_str()] = newdata.version;
            bret = WriteNlohmannJson(MUSIC_CONFIG_PATH, j);
        } else {
            bret = false;
        }
    }
    LOGD("SwitchVoice. bret:%d ------- ", bret);
    return bret;
}

int ParamHandle::exec_handle(LDCtrlCmd::GetAllProperty& data)
{
    LOGD("ParamHandle::exec_handle GetAllProperty");
    StatusManagerService::Instance()->ReqUpdateAllStatus();
    return 1;
}

int ParamHandle::aws_s3_download_voice(LDCtrlCmd::VoiceSet& data)
{
    int ret = 0;
    std::string str_voice_root_dir = VOICE_PACK_DEST_PATH;
    if (fs::exists(str_voice_root_dir) == false) {       
        fs::create_directories(str_voice_root_dir);  // mowpack_tmp目录不存在 创建
    }

    std::string str_voice_down_file = str_voice_root_dir + "/voice_pack.bin";
    LOGD("str_voice_down_file: %s", str_voice_down_file.c_str());
    if (fs::exists(str_voice_down_file)) {        
        fs::remove_all(str_voice_down_file); // voice_pack.bin文件存在 删除
    }

    CloudDownloadInf cloud_download_inf;
    std::string download_param = "";

    if (PlatformUtils::GetCurrentPlatformType() == PlatformType::AWS_IOT) {
        S3Protocol::DownLoadFileRequest s3_download_file_request;
        s3_download_file_request.url = data.music_url;
        s3_download_file_request.file_path = str_voice_down_file;
        s3_download_file_request.is_silent = 0;
        s3_download_file_request.category = data.category;
        download_param = nlohmann::json(s3_download_file_request).dump();
    }

    DevParamInfo::voice_progress = 0;
    DevParamInfo::voice_status = "downloading";
    DevParamInfo::download_music_name = data.english_name + '_' + data.sex;
    int down_load_timeout = 600 * 2;  // 超时时间改为20min
    bool is_download_success = false;
    // 注意：StartDownLoad 里返回false代表下载成功。 返回true代表返回失败。
    if(!cloud_download_inf.StartDownLoad(download_param, [this](int progress){
        voice_download_progress(progress);
    }, down_load_timeout))
    {
        is_download_success = true;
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
    if (md5out == nullptr || data.music_md5.empty()) {
        LOGE("md5 check failed, md5out:%p, music_md5:[%s]", (void *)md5out, data.music_md5.c_str());
        DevParamInfo::voice_status = "md5_error";
        DevParamInfo::voice_progress = 0;
        return -1;
    }

    if(strcmp(md5out, data.music_md5.c_str()) != 0){
        LOGE("voice download md5 check failed");
        DevParamInfo::voice_status = "md5_error";
        DevParamInfo::voice_progress = 0;
        return -1;
    }
    return ret;
}

int ParamHandle::voice_file_config(const std::string& download_music_name)
{
    const std::string download_file_path  = "/tmp/mowpack_tmp/voice_pack.bin";
    if (!fs::exists(download_file_path)) {
        LOGE("voice pack not exist:[%s]", download_file_path.c_str());
        DevParamInfo::voice_status = "failed";
        DevParamInfo::voice_progress = 0;
        return -1;
    }
    try{
        std::string fileToRemove = MUSIC_PATH + std::string("/") + download_music_name;
        if (fs::exists(fileToRemove)) {
            if (!fs::remove(fileToRemove)) {
                LOGE("fs::remove:[%s] error ... ", fileToRemove.c_str());
            }
        }

        // 用新下载的包替换 MUSIC_PATH 里的旧包（解压到 /tmp/music 由 SwitchVoice 统一做，这里不重复解）
        char command[512] = {0};
        snprintf(command, sizeof(command), "cp %s %s/%s", download_file_path.c_str(), MUSIC_PATH, download_music_name.c_str());
        int rett = system(command);
        LOGD("voice_file_config. cmd:[%s] ret:[%d]", command, rett);
        if (rett != 0) {
            LOGE("copy voice pack failed");
            DevParamInfo::voice_status = "failed";
            DevParamInfo::voice_progress = 0;
            return -1;
        }
    }
    catch (const fs::filesystem_error& e)
    {
       DevParamInfo::voice_status = "failed";
       DevParamInfo::voice_progress = 0;
       DevParamInfo::download_music_name = "";
       LOGE("voice file config file failed: %s", e.what());
       return -1;
    }
    DevParamInfo::voice_status = "success";
    DevParamInfo::download_music_name = download_music_name;
    return 1;
}

void ParamHandle::voice_download_progress(int progress){
    if(cur_download_voice_progress_ != progress){
        cur_download_voice_progress_ = progress;
        LOGD("voice download progress[%d]", progress);
        DevParamInfo::voice_progress = progress;
    }
}

int ParamHandle::exec_handle(LDCtrlCmd::DeviceConfig& data) {
    int nret = -1;
    LOGD("ParamHandle::exec_handle DeviceConfig");
    if (data.log_switch) {
        int value = data.log_switch.value();
        DevParamInfo::log_switch = value;
        nret = 1;
        LOGD("log_switch:%d", value);
    }
    if (data.indoor_switch) {
        int value = data.indoor_switch.value();
        DevParamInfo::indoor_switch = value;
        if (value == 1) {
            LOGD("indoor_switch:1, send EV_INDOOR_MODE_ENTER");
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_ENTER);
        } else {
            LOGD("indoor_switch:0, send EV_INDOOR_MODE_EXIT");
            EventBusService::Instance()->SendEvent(EV_INDOOR_MODE_EXIT);
        }
        nret = 1;
        LOGD("indoor_switch:%d", value);
    }
    if (data.rain_switch) {
        int value = data.rain_switch.value();
        DevParamInfo::rain_switch = value;
        nret = 1;
        LOGD("rain_switch:%d", value);
    }
    if (data.rain_continue_time) {
        int value = data.rain_continue_time.value();
        DevParamInfo::rain_continue_time = value;
        nret = 1;
        LOGD("rain_continue_time:%d", value);
    }
    if (data.anti_loss_switch) {
        int value = data.anti_loss_switch.value();
        DevParamInfo::anti_loss_switch = value;
        nret = 1;
        LOGD("anti_loss_switch:%d", value);
    }
    if (data.anti_loss_radius) {
        int value = data.anti_loss_radius.value();
        DevParamInfo::anti_loss_radius = value;
        nret = 1;
        LOGD("anti_loss_radius:%d", value);
    }
    if (data.pobctl_switch) {
        int value = data.pobctl_switch.value();
        DevParamInfo::pobctl_switch = value;
        nret = 1;
        LOGD("pobctl_switch:%d", value);
    }
    if (data.pobctl_level) {
        int value = data.pobctl_level.value();
        DevParamInfo::pobctl_level = value;
        nret = 1;
        LOGD("pobctl_level:%d", value);
    }
    if (data.volume) {
        int value = data.volume.value();
        DevParamInfo::volume = value;
        EventBusService::Instance()->SendEvent(EV_VOLUME_CTRL, &value, sizeof(value));
        nret = 1;
        LOGD("volume:%d", value);
    }
    if (data.camera_switch) {
        int value = data.camera_switch.value();
        DevParamInfo::camera_switch = value;
        nret = 1;
        LOGD("camera_switch:%d", value);
    }
    if (data.child_lock_switch) {
        int value = data.child_lock_switch.value();
        DevParamInfo::child_lock_switch = value;
        nret = 1;
        LOGD("child_lock_switch:%d", value);
    }
    return nret;
}

int ParamHandle::exec_handle(LDCtrlCmd::NetConfig& data) {
    int nret = -1;
    LOGD("ParamHandle::exec_handle NetConfig");
    if (data.wifi_switch) {
        int value = data.wifi_switch.value();
        nret = 1;
        LOGD("wifi_switch:%d", value);
        ConnectedStatus::wifi_switch = value;
    }
    if (data.fourg_switch) {
        int value = data.fourg_switch.value();
        nret = 1;
        LOGD("fourg_switch:%d", value);
        ConnectedStatus::net4g_switch = value;
    }
    return nret;
}

int ParamHandle::exec_handle(LDCtrlCmd::CtlRtkBaseSet& data) {
    if (!model_info::HasModule(model_info::ModuleType::kRtk) || !model_info::HasModule(model_info::ModuleType::kLora)) {
        return -1;
    }
    int nret = -1;
    LOGD("ParamHandle::exec_handle CtlRtkBaseSet rtk_base_state:%d, nrtk_base_sdk:%d ...", data.rtk_base_state, data.nrtk_base_sdk);
    if (data.rtk_base_state) {
        int value = data.rtk_base_state.value();
        DevParamInfo::rtk_base_state = value;
        nret = 1;
        LOGD("rtk_base_state:%d", value);
    }
    if (data.nrtk_base_sdk) {
        int value = data.nrtk_base_sdk.value();
        DevParamInfo::nrtk_base_sdk = value;
        nret = 1;
        LOGD("nrtk_base_sdk:%d", value);
    }
    if (nret == 1) {
        EventBusService::Instance()->SendEvent(EV_RTK_BASE_STATE_SWITCH);
    }
    return nret;
}

int ParamHandle::exec_handle(LDCtrlCmd::ReqRtkBaseInfo& data) {
    if (!model_info::HasModule(model_info::ModuleType::kRtk) || !model_info::HasModule(model_info::ModuleType::kLora)) {
        return -1;
    }
    LOGD("SendEvent EV_APP_REQ_RTK_BASE_INFO");
    EventBusService::Instance()->SendEvent(EV_APP_REQ_RTK_BASE_INFO);
    return 1;
}

int ParamHandle::exec_handle(LDCtrlCmd::SetOpenLightInfo& data) {
    int value = data.light_switch;
    EventBusService::Instance()->SendEvent(EV_APP_SET_OPENLIGHT,&value,sizeof(value));
    DevParamInfo::light_switch = value;
    return 1;
}

int ParamHandle::exec_handle(LDCtrlCmd::SyncPosition& data) {
    int nret = -1;
    LOGD("ParamHandle::exec_handle SyncPosition");
    if (data.lat != "" && data.lon != "" && data.time > 0) {
        nret = 1;
        LOGD("lat:%s, lon:%s, time:%d", data.lat.c_str(), data.lon.c_str(), data.time);
        DevShmObj::dev_cfg_shm.SetString("sync_position_lat", data.lat.c_str());
        DevShmObj::dev_cfg_shm.SetString("sync_position_lon", data.lon.c_str());
        DevShmObj::dev_cfg_shm.SetInt("sync_position_time", data.time);
        EventBusService::Instance()->SendEvent(EV_APP_SYNC_POSITION);
    }
    return nret;
}
