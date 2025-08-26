#include "ctrl_handle.h"
#include "business_service.h"
#include "carrier_io.h"
#include "cloud_download_inf.h"
#include "cloud_file_service.h"
#include "connect_status.h"
#include "dev_model_status.h"
#include "dev_param_info.h"
#include "event_service.h"
#include "file_param_info.h"
#include "http_util.h"
#include "ld_log.h"
#include "md5.h"
#include "date_time.h"
#include "network_config.h"
#include "remote_map_manager.h"
#include "status_manager_service.h"
#include <nlohmann/json.hpp>
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"

#include <filesystem>

#define OTA_FILE_DEST_PATH "/tmp/mowpack_tmp/mowpack_all.bin"
#define OTA_DIR_PATH "/tmp/mowpack_tmp"
#define SILENT_OTA_VERSION_PATH "/tmp/mowpack_tmp/silent_version.json"

#define OTA_DOWNLOAD_TIME_OUT 30 * 60   // OTA超时时间 单位[s]

namespace fs = std::filesystem;

CtrlHandle::CtrlHandle() {
}

CtrlHandle::~CtrlHandle() {
}

void CtrlHandle::OnInit() {
}

static std::vector<std::string> Split(const std::string &str, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(str);

    while (std::getline(tokenStream, token, delimiter)) {
        tokens.push_back(token);
    }

    return tokens;
}

static bool CompareVersion(const std::string &ver, const std::string &ver2) {
    LOGI("ver:%s, ver2:%s", ver.c_str(), ver2.c_str());
    auto arr1 = Split(ver, '.');
    auto arr2 = Split(ver2, '.');
    int len1 = arr1.size();
    int len2 = arr2.size();
    int len = std::max(len1, len2);
    for (int i = 0; i < len; i++) {
        int num1 = i < len1 ? std::stoi(arr1[i]) : 0;
        int num2 = i < len2 ? std::stoi(arr2[i]) : 0;
        if (num1 < num2) {
            LOGI("%s is smaller than %s", ver.c_str(), ver2.c_str());
            return true;
        } else if (num1 > num2) {
            LOGI("%s is greater than %s", ver.c_str(), ver2.c_str());
            return false;
        }
    }
    LOGI("%s is equal to %s", ver.c_str(), ver2.c_str());
    return true;
}

// TaskExecute::ReceiveAwsMessage 会开线程来处理 OtaStart
int CtrlHandle::exec_handle(LDCtrlCmd::OtaStart &data) {
    LOGD("recv otastart. category:[%s] version:[%s] md5:[%s] silent_upgrade:[%d]",
         data.category.c_str(), data.version.c_str(), data.md5.c_str(), data.silent_upgrade);

    std::string ota_version = data.version;
    if (CompareVersion(ota_version, DevParamInfo::fw_version.system_version) == true) {
        LOGD("version[%s], don`t need upgrade", ota_version.c_str());
        return -1;
    }

    std::unique_lock<std::mutex> lock(ota_mutex_, std::defer_lock);
    if (!lock.try_lock()) {
        LOGE("ota is busy, operation not allow");
        return -1;
    }

    ota_upgrade_type_ = data.silent_upgrade;
    DevModelStatus::ota_upgrade_type = ota_upgrade_type_;

    if (ota_upgrade_type_ == 1) {
        // 静默升级
        if (FileUtils::FileExist(SILENT_OTA_VERSION_PATH)) {
            Json::Value ver;
            if (JsoncppParseRead().ReadFileToJson(SILENT_OTA_VERSION_PATH, ver)) {
                if (ver.isMember("version") && ver["version"].isString()) {
                    std::string download_version = ver["version"].asString().c_str();
                    if (CompareVersion(download_version, ota_version) == true) {
                        LOGD("has download bin[%s], don`t double download", download_version.c_str());
                        return -1;
                    }
                }
            }
        }
    } else {
        if(DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::IDLE &&
            DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::CHARGE){
            LOGE("not allow to ota when device is busy");
            return -1;
        }

        DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::WAIT_DOWNLOAD;
        DevModelStatus::change_ota_status();

        nlohmann::json json_data;
        json_data["update_mode"] = "wait_download";
        EventBusService::Instance()->SendEvent(EV_OTA_FIRMWARE_START, json_data.dump().c_str(), json_data.dump().size());
    }

    // 下载固件包之前先删除之前的，由升级失败推送新升级，出现多个mcu固件产生
    if (FileUtils::FileDirExists(UPDATE_PACKAGE_DIR) == true) {
        FileUtils::RemoveDir(UPDATE_PACKAGE_DIR);
    }
    FileUtils::CreateDir(UPDATE_PACKAGE_DIR);

    std::thread download_thread(std::bind(&CtrlHandle::aws_s3_download_ota, this, data));
    download_thread.detach();

    return 0;
}

int CtrlHandle::exec_handle(LDCtrlCmd::PinInput &data) {
    auto diff = GetCurrentTickSec() - DevParamInfo::start_factory_reset_ts_sec();
    if ((GetCurrentTickSec() > 100) && (diff < 45)) { // 恢复出厂设置 45 秒内不校验pin
        LOGE("Just restored to factory Settings. Uncheck pin. Diff:%lld  ", diff);
        //DevParamInfo::start_factory_reset_ts_sec = 0;
        return -1;
    }

    int pin = DevParamInfo::dev_pin();
    LOGW("pin:%d, data.pin_code:%d", pin, data.pin_code);
    if (pin == data.pin_code) {
        ConnectedStatus::bt_login_state = 1;
        EventBusService::Instance()->SendEvent(EV_BT_CONNECTED);
        return 1;
    }
    return -1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::PinCodeReset &data) {
    DevParamInfo::dev_pin = data.pin_code;
    EventBusService::Instance()->SendEvent(EV_SAVE_CONFIG_TO_NVS);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::LocalTime &data) {
    LOGE("LDCtrlCmd::LocalTime");
    try {
        nlohmann::json json_data = data;
        std::string time_str = json_data.dump();
        LOGE("LDCtrlCmd::LocalTime, %s", time_str.c_str());
        // TODO:设置本地时间
        EventBusService::Instance()->SendEvent(EV_APP_SET_SYSTEM_TIME, time_str.c_str(), time_str.size());
    } catch (nlohmann::json::parse_error &e) {
        LOGE("exec_handle LocalTime json parse error:%s", e.what());
        return -1;
    }
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::FactoryReset &data) {
    LOGD("CtrlHandle LDCtrlCmd::FactoryReset");
    EventBusService::Instance()->SendEvent(EV_FACTORY_RESET_CMD);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::FindDev &data) {
    EventBusService::Instance()->SendEvent(EV_FIND_ROBOT);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::RemoteControl &data) {
// LOGD("LDCtrlCmd::RemoteControl, %d,  %d", data.speed_v, data.speed_w);
#if 0
    CarrierIo::SetSpeed(data.speed_v, data.speed_w);
#else
    nlohmann::json data_json;
    data_json["speed_v"] = data.speed_v;
    data_json["speed_w"] = data.speed_w;
    EventBusService::Instance()->SendEvent(EV_REMOTE_CTRL_CMD, (const char *)data_json.dump().c_str(), data_json.dump().size());
#endif
    return 1;
}

void CtrlHandle::factory_reset() {
    // 恢复出厂调整：按键触发无网络就不清除服务器数据
    if (FileUtils::FileExist(CLEAR_SERVER_DATA_FLAG_PATH)) {
        FileUtils::RemoveFile(CLEAR_SERVER_DATA_FLAG_PATH);
    }

    DevModelStatus::need_send_cur_path = false;
    DevParamInfo::factory_reset = 0;

    RemoteMapManager::Instance()->DeleteMap();
    // 删除录制路径信息
    auto record_cloud_obj = CloudFileService::Instance()->GetRecordCloudHandle();
    if (record_cloud_obj) {
        record_cloud_obj->DeleteMowRecord();
    }

    FileParamInfo::cur_used_map_id = "";
    FileParamInfo::has_uploaded_map_id = "";
    FileParamInfo::cur_used_path_id = "";
    FileParamInfo::has_uploaded_path_id = "";
    FileParamInfo::cur_used_area_id = "";
    FileParamInfo::has_uploaded_area_id = "";

    FileParamInfo::map_tar_time = "";
    FileParamInfo::path_time = "";
    FileParamInfo::area_time = "";
    FileParamInfo::ridable_area_time = "";

    nlohmann::json factory_status_json = {{"factory_reset", DevParamInfo::factory_reset()},
                                          {"map_tar_time", ""},
                                          {"path_time", ""},
                                          {"area_time", ""},
                                          {"ridable_area_time", ""},
                                          {"area", "{}"}};

    std::this_thread::sleep_for(std::chrono::seconds(10));
    StatusManagerService::Instance()->ReqUpdateStatus(factory_status_json);

    std::thread([this]() {
        std::this_thread::sleep_for(std::chrono::seconds(30));
        if (ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) {
            std::string cert_file = MachineInfo::aws_cert_path();
            HttpUtil::SendClearServer(cert_file);
        }

        NetworkConfig::Instance()->ResetNetConfig();

        std::string record_dir = "/mnt/UDISK/mow_record";
        if (fs::exists(record_dir)) {
            fs::remove_all(record_dir);
        }

        EventBusService::Instance()->SendEvent(EV_FACTORY_RESET_SHUTDOWN_CMD);
    }).detach();

    return;
}

int CtrlHandle::aws_s3_download_ota(LDCtrlCmd::OtaStart &data) {
    std::string url = data.url;
    std::string ota_md5 = data.md5;
    std::string category = data.category;

    std::string str_root_dir = OTA_DIR_PATH;
    std::string str_dest_file = OTA_FILE_DEST_PATH;
    std::string str_dest_temp_file = str_dest_file + "_tmp";
    if (!fs::exists(str_root_dir)) {
        fs::create_directories(str_root_dir);
    }

    CloudDownloadInf cloud_download_inf;
    std::string download_param;

    S3Protocol::DownLoadFileRequest s3_download_file_request;
    s3_download_file_request.url = url;
    s3_download_file_request.file_path = str_dest_temp_file;
    s3_download_file_request.is_silent = data.silent_upgrade;
    // 静默升级， 获取欲连接
    if (data.silent_upgrade == 1) {
        LOGW("silent_upgrade");
        s3_download_file_request.category = category;
        s3_download_file_request.sub_category = category;
        s3_download_file_request.file_name = url;
    }

    download_param = nlohmann::json(s3_download_file_request).dump();
    LOGD("start download. download_param:%s", download_param.c_str());

    // 开始下载
    DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::DOWNLOADING;
    DevModelStatus::change_ota_status();

    int download_time_out = OTA_DOWNLOAD_TIME_OUT;
    cloud_download_inf.StopDownload();
    cloud_download_inf.ResetDownload();
    
    int download_times = 0;
    int total_times = 3;
    int is_download_success = -1;
    uint64_t start_t = GetSystemTickSec();

    while (is_download_success != 0 && download_times++ < total_times) {
        int32_t consuming_t = GetSystemTickSec() - start_t;
        if (download_time_out < consuming_t) {
            LOGD("download timeout");
            break;
        }
        is_download_success = cloud_download_inf.StartDownLoad(download_param, [this](int progress) { ota_download_progress(progress); }, download_time_out - consuming_t);

        LOGW("download_times:%d, is_download_success[%d]",download_times, is_download_success);

        SleepMs(2000);
    }
    LOGD("aws_s3_download_ota end. spend:%lld(s)", GetSystemTickSec() - start_t);

    DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::DOWNLOAD_SUCCESS;

    // 下载失败，删除临时文件
    fs::path dest_temp_path = str_dest_temp_file;
    if (is_download_success != 0) {
        LOGE("download failed");
        if (ota_upgrade_type_ == 0) {
            DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::DOWNLOAD_FAILED;
            DevModelStatus::change_ota_status();
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
        }
        return -1;
    }

    // MD5校验
    MD5 md5_t;
    char *md5out = md5_t.digestFile(str_dest_temp_file.c_str());

    if (strcmp(md5out, ota_md5.c_str()) != 0) {
        LOGE("ota download md5 check failed, md5out:%s, ota_md5:%s", md5out, ota_md5.c_str());
        if (ota_upgrade_type_ == 0) {
            DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::MD5_ERROR; // MD5校验失败
            DevModelStatus::change_ota_status();
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
        }
        return -2;
    }

    LOGD("download success. str_dest_file:%s", str_dest_file.c_str());

    // 下载成功，重命名文件
    fs::path dest_path = str_dest_file;
    try {
        fs::copy(dest_temp_path, dest_path, fs::copy_options::update_existing);
    } catch (const fs::filesystem_error &e) {
        std::cerr << e.what() << std::endl;
        LOGE("ota download copy file failed: %s", e.what());
        if (ota_upgrade_type_ == 0) {
            DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::DOWNLOAD_FAILED;
            DevModelStatus::change_ota_status();
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
        }
        return -1;
    }

    // 删除临时文件
    try {
        if (fs::exists(dest_temp_path)) {
            fs::remove(dest_temp_path);
        }
    } catch (const fs::filesystem_error &e) {
        std::cerr << e.what() << std::endl;
    }

    if (ota_upgrade_type_ == 0) {
        DevModelStatus::ota_status.ota_state = DevModelStatus::EU_OtaState::UPGRADING;
        DevModelStatus::change_ota_status();
        LOGW("test success");
        EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS);
    } else {
        EventBusService::Instance()->SendEvent(EV_START_SILENT_UPGRADE_CMD);
    }
    return 0;
}

void CtrlHandle::ota_download_progress(int progress) {
    static int prevprogress = 0;
    if (prevprogress != progress /* && progress % 2 == 0 */) {
        LOGD("download package progress: [%d] -> [%d] .... ", prevprogress, progress);
        prevprogress = progress;
        if (0 == ota_upgrade_type_) {
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_PROCESS, &progress, sizeof(progress));
            DevModelStatus::ota_status.ota_progress = progress;
            DevModelStatus::change_ota_status();
        }
    }
}

int CtrlHandle::exec_handle(LDCtrlCmd::UserUnbind data) {
    // TODO. 
    LOGD("CtrlHandle UserUnbind ...");
    return 1;
}

// 清除基站被移动过的状态
int CtrlHandle::exec_handle(LDCtrlCmd::ClearRTKMove data) {
    LOGD("CtrlHandle ClearRTKMove ...");
    DevDataStatus::set_rtk_move_sta(0);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::ClearErrCode data) {
    LOGD("CtrlHandle ClearErrCode ...");
    DevDataStatus::err_code = 0;
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::AlgorithmFactoryTest data) {
    LOGD("CtrlHandle AlgorithmFactoryTest ...");
    // TODO. factory_test_flag  还有些逻辑没有处理
    Set_factory_test_flag(true);
    EventBusService::Instance()->SendEvent(EV_ALGORITHM_FACTORY_START);
    EventBusService::Instance()->SendEvent(EV_APP_START_ACC_MAP);    
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::AntiLossRadius data)
{
    LOGD("CtrlHandle AntiLossRadius ... data:%d", data.radius);
    //DevShmObj::dev_cfg_shm.SetInt("anti_loss_radius", data.radius);
    DevDataStatus::set_anti_loss_radius(data.radius);
    EventBusService::Instance()->SendEvent(EV_APP_SAFETY_FENCE_SET);   
    return 1;

}

int CtrlHandle::exec_handle(LDCtrlCmd::ExitRemote data)
{
    LOGD("CtrlHandle ExitRemote ...");
    EventBusService::Instance()->SendEvent(EV_STOP_REMOTE_CTRL_CMD);   
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::MowRemote data) {
    LOGD("CtrlHandle MowRemote Height:%d ctl:%d ... ", data.cutter_height, data.cutter_ctl);
    bool bret = false;
    int height = data.cutter_height;
    if (-1 != height) {
        // -1 表示不设置高度
        bret = true;
        DevModelStatus::mow_remote_cutter_height = height;
        EventBusService::Instance()->SendEvent(EV_CHANGE_REMOTE_CTL_CUTTER_HEIGHT_CMD, &height, sizeof(height));
    }
    if (-1 != data.cutter_ctl) { // -1表示无效
        bret = true;
        DevModelStatus::mow_remote_cutter_ctl = data.cutter_ctl;
        if (0 == data.cutter_ctl)
            EventBusService::Instance()->SendEvent(EV_TURN_OFF_CUTTER_CMD);
        else
            EventBusService::Instance()->SendEvent(EV_TURN_ON_CUTTER_CMD);
    }
    if (bret) {
        DevModelStatus::mow_remote_flag = true;
    }
    return 1;
}