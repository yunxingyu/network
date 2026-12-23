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
#include "localtime_zone.h"
#include "network_config.h"
#include "remote_map_manager.h"
#include "remote_stream_service.h"
#include "status_manager_service.h"
#include <nlohmann/json.hpp>
#include <set>
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "shm_mod.h"
#include "config_manager.hpp"

#include <filesystem>
#include <cctype>
#include <atomic>
#include <fstream>

// #define OTA_FILE_DEST_PATH "/tmp/mowpack_tmp/mowpack_all.bin"
// #define OTA_DIR_PATH "/tmp/mowpack_tmp"
// #define SILENT_OTA_VERSION_PATH "/tmp/mowpack_silent_tmp/silent_version.json"
// #define SILENT_OTA_FILE_DEST_PATH "/tmp/mowpack_silent_tmp/mowpack_all.bin"
// #define SILENT_OTA_DIR_PATH "/tmp/mowpack_silent_tmp"

#define MOWPACK_ALL_BIN "mowpack_all.bin"
#define SILENT_VERSION_JSON "silent_version.json"

#define OTA_DOWNLOAD_TIME_OUT 30 * 60   // OTA超时时间 单位[s]

namespace fs = std::filesystem;

CtrlHandle::CtrlHandle() : ota_upgrade_type_(0), factory_test_flag_(false) {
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

/**
 * @brief 检查字符串是否只包含数字
 * @param str 待检查的字符串
 * @return true 如果只包含数字，false 否则
 */
static bool IsNumeric(const std::string &str) {
    if (str.empty()) {
        return false;
    }
    for (char c : str) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

/**
 * @brief 从字符串中提取开头的数字部分
 * @param str 待处理的字符串（如 "156_1196_20251208-121223"）
 * @return 提取的数字部分（如 "156"），如果开头不是数字则返回空字符串
 */
static std::string ExtractLeadingDigits(const std::string &str) {
    if (str.empty()) {
        return "";
    }
    std::string result;
    for (char c : str) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            result += c;
        } else {
            // 遇到第一个非数字字符就停止
            break;
        }
    }
    return result;
}

/**
 * @brief 安全地将字符串转换为整数
 * @param str 待转换的字符串
 * @param default_value 转换失败时的默认值
 * @return 转换后的整数值
 */
static int SafeStoi(const std::string &str, int default_value = 0) {
    if (str.empty()) {
        return default_value;
    }
    // 如果字符串是纯数字，直接转换
    if (IsNumeric(str)) {
        try {
            return std::stoi(str);
        } catch (const std::exception &e) {
            LOGE("SafeStoi failed: %s, str:%s", e.what(), str.c_str());
            return default_value;
        }
    }
    // 如果包含非数字字符，提取开头的数字部分
    std::string digits = ExtractLeadingDigits(str);
    if (digits.empty()) {
        return default_value;
    }
    try {
        return std::stoi(digits);
    } catch (const std::exception &e) {
        LOGE("SafeStoi failed: %s, str:%s, digits:%s", e.what(), str.c_str(), digits.c_str());
        return default_value;
    }
}

static bool CompareVersion(const std::string &ver, const std::string &ver2) {
    LOGI("ver:%s, ver2:%s", ver.c_str(), ver2.c_str());
    auto arr1 = Split(ver, '.');
    auto arr2 = Split(ver2, '.');
    
    // 检查每个分段是否至少包含一个数字（允许包含构建信息）
    for (const auto &seg : arr1) {
        std::string digits = ExtractLeadingDigits(seg);
        if (digits.empty()) {
            LOGW("ver segment has no leading digits: %s, return true", seg.c_str());
            return true;
        }
        LOGW("seg:%s, digits:%s", seg.c_str(), digits.c_str());
    }
    for (const auto &seg : arr2) {
        std::string digits = ExtractLeadingDigits(seg);
        if (digits.empty()) {
            LOGW("ver2 segment has no leading digits: %s, return true", seg.c_str());
            return true;
        }
        LOGW("seg2:%s, digits:%s", seg.c_str(), digits.c_str());
    }
    
    int len1 = arr1.size();
    int len2 = arr2.size();
    int len = std::max(len1, len2);
    for (int i = 0; i < len; i++) {
        int num1 = i < len1 ? SafeStoi(arr1[i], 0) : 0;
        int num2 = i < len2 ? SafeStoi(arr2[i], 0) : 0;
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
    // TODO:已在OTA过程中，不进行重复升级
    if (DevModelStatus::dev_model() == DevModelStatus::EU_DevModel::OTA) {
        LOGE("already in ota process, operation not allow");
        return -1;
    }

    LOGD("recv otastart. category:[%s] version:[%s] md5:[%s] silent_upgrade:[%d]",
         data.category.c_str(), data.version.c_str(), data.md5.c_str(), data.silent_upgrade);

    std::string ota_version = data.version;
    int ota_upgrade_type = data.silent_upgrade;

    // TODO:已在静默升级过程中，不重复下载固件
    if (ota_upgrade_type == 1 && IsDownloadingSilentOta() == true) {
        LOGD("already in silent ota process, operation not allow");
        return -1;
    }

    std::unique_lock<std::mutex> lock(ota_mutex_, std::defer_lock);
    if (!lock.try_lock()) {
        LOGE("ota is busy, operation not allow");
        return -1;
    }

    ota_upgrade_type_ = ota_upgrade_type;
    if (ota_upgrade_type_ == 1) {
        // 静默升级
        // 1. 目标版本号比当前版本号小，则不进行升级
        if (CompareVersion(ota_version, DevParamInfo::fw_version.system_version) == true) {
            LOGD("version[%s], don`t need upgrade", ota_version.c_str());
            return -1;
        }
        // 2. 目标版本小于等于已经下载过的版本，则不进行重复下载
        if (FileUtils::FileExist(std::string(SILENT_UPDATE_PACKAGE_DIR) + std::string(SILENT_VERSION_JSON))) {
            Json::Value ver;
            if (JsoncppParseRead().ReadFileToJson(std::string(SILENT_UPDATE_PACKAGE_DIR) + std::string(SILENT_VERSION_JSON), ver)) {
                if (ver.isMember("version") && ver["version"].isString()) {
                    std::string download_version = ver["version"].asString().c_str();
                    if (CompareVersion(ota_version, download_version) == true) {
                        LOGD("has download bin[%s], don`t double download", download_version.c_str());
                        return -1;
                    }
                }
            }
        }
    } else {
        // 非静默升级的OTA任务，需要停止静默升级下载
        if (IsDownloadingSilentOta()) {
            LOGW("OTA task started, stopping silent OTA download");
            StopSilentOtaDownload();
        }
        
        if(DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::IDLE &&
            DevModelStatus::dev_model() != DevModelStatus::EU_DevModel::CHARGE){
            LOGE("not allow to ota when device is busy");
            return -1;
        }

        nlohmann::json json_data;
        json_data["update_mode"] = "wait_download";
        EventBusService::Instance()->SendEvent(EV_OTA_FIRMWARE_START, json_data.dump().c_str(), json_data.dump().size());
    }

    // 下载固件包之前先删除之前的，由升级失败推送新升级，出现多个mcu固件产生
    if (FileUtils::FileDirExists(UPDATE_PACKAGE_DIR) == true) {
        FileUtils::RemoveDir(UPDATE_PACKAGE_DIR);
    }
    FileUtils::CreateDir(UPDATE_PACKAGE_DIR);

    if (FileUtils::FileDirExists(SILENT_UPDATE_PACKAGE_DIR) == true) {
        FileUtils::RemoveDir(SILENT_UPDATE_PACKAGE_DIR);
    }
    FileUtils::CreateDir(SILENT_UPDATE_PACKAGE_DIR);
    
    std::thread download_thread(std::bind(&CtrlHandle::aws_s3_download_ota, this, data));
    download_thread.detach();

    return 1;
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
    LOGD("LDCtrlCmd::LocalTime");
    try {
        // 将下发的 LocalTime 转为毫秒时间戳，与当前系统时间比较，如果app下发时间大于本地时间或误差超过一秒则设置
        // time_zone 下行为秒(如 28800=UTC+8)，mktime 需要小时+分钟；year 可能为两位(26=2026)
        uint64_t current_ms = GetSystemTickMs();
        int base_year = (data.year < 100) ? (data.year + 2000) : data.year;
        int8_t tz_hour = static_cast<int8_t>(data.time_zone / 3600);
        int8_t tz_min  = static_cast<int8_t>((data.time_zone % 3600) / 60);
        struct tm t = {};
        t.tm_year = base_year - 1900;
        t.tm_mon = data.month - 1;
        t.tm_mday = data.day;
        t.tm_hour = data.hour;
        t.tm_min = data.minute;
        t.tm_sec = data.second;
        t.tm_isdst = -1;
        time_t recv_sec = LocalTimeZone::mktime(t, tz_hour, tz_min);
        uint64_t recv_ms = static_cast<uint64_t>(recv_sec) * 1000;
        uint64_t diff = (recv_ms >= current_ms) ? (recv_ms - current_ms) : (current_ms - recv_ms);
        LOGI("current_ms: %" PRIu64 ", recv_ms: %" PRIu64 ", diff: %" PRIu64, current_ms, recv_ms, diff);
        if ((recv_ms > current_ms) || diff >= 1000) {
            nlohmann::json json_data = data;
            std::string time_str = json_data.dump();
            EventBusService::Instance()->SendEvent(EV_APP_SET_SYSTEM_TIME, time_str.c_str(), time_str.size());
        }
    } catch (nlohmann::json::exception &e) {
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
    if (ConnectedStatus::wifi_state() == 1 || ConnectedStatus::net4g_state() == 1) {
        std::string cert_file = MachineInfo::aws_cert_path();
        HttpUtil::SendClearServer(cert_file);
    }
    
    DevModelStatus::need_send_cur_path = false;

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

    EventBusService::Instance()->SendEvent(EV_FACTORY_RESET_SHUTDOWN_CMD);
    return;
}

int CtrlHandle::aws_s3_download_ota(LDCtrlCmd::OtaStart &data) {
    std::string url = data.url;
    std::string ota_md5 = data.md5;
    std::string category = data.category;
    int ota_upgrade_type = ota_upgrade_type_; // 避免多线程情况下全局变量变化出现异常；

    std::string str_root_dir = UPDATE_PACKAGE_DIR;
    std::string str_dest_file = std::string(UPDATE_PACKAGE_DIR) + std::string(MOWPACK_ALL_BIN);
    if (data.silent_upgrade == 1) { // 静默升级与正常OTA升级的固件文件路径分开
        str_root_dir = SILENT_UPDATE_PACKAGE_DIR;
        str_dest_file = std::string(SILENT_UPDATE_PACKAGE_DIR) + std::string(MOWPACK_ALL_BIN);
    }

    std::string str_dest_temp_file = str_dest_file + "_tmp";
    if (!fs::exists(str_root_dir)) {
        fs::create_directories(str_root_dir);
    }

    std::shared_ptr<CloudDownloadInf> download_inf = std::make_shared<CloudDownloadInf>();
    std::string download_param;

    S3Protocol::DownLoadFileRequest s3_download_file_request;
    s3_download_file_request.url = url;
    s3_download_file_request.file_path = str_dest_temp_file;
    s3_download_file_request.is_silent = data.silent_upgrade;
    s3_download_file_request.category = category; // 无论是否静默升级都设置，避免 DownloadFileBySts 走默认 device 前缀
    // 静默升级， 获取欲连接
    if (data.silent_upgrade == 1) {
        LOGW("silent_upgrade");
        s3_download_file_request.sub_category = category;
        s3_download_file_request.file_name = url;
        
        // 保存静默升级下载对象，以便外部可以停止
        std::lock_guard<std::mutex> lock(silent_ota_download_mutex_);
        silent_ota_download_inf_ = download_inf;
        is_downloading_silent_ota_ = true;
    }

    download_param = nlohmann::json(s3_download_file_request).dump();
    LOGD("start download. download_param:%s", download_param.c_str());

    int download_time_out = OTA_DOWNLOAD_TIME_OUT;
    download_inf->StopDownload();
    download_inf->ResetDownload();
    
    int download_times = 0;
    int total_times = 3;
    int is_download_success = -1;
    uint64_t start_t = GetSystemTickSec();

    while (is_download_success != 0 && download_times++ < total_times) {
        // 静默升级时，检查是否被外部停止
        if (data.silent_upgrade == 1) {
            std::lock_guard<std::mutex> lock(silent_ota_download_mutex_);
            if (!is_downloading_silent_ota_ || !silent_ota_download_inf_) {
                LOGW("silent upgrade download stopped by external request");
                if (download_inf) {
                    download_inf->StopDownload();
                }
                is_download_success = -1;
                return -1;
            }
        }

        int32_t consuming_t = GetSystemTickSec() - start_t;
        if (download_time_out < consuming_t) {
            LOGD("download timeout");
            break;
        }
        is_download_success = download_inf->StartDownLoad(download_param, [this](int progress) { ota_download_progress(progress); }, download_time_out - consuming_t);

        LOGW("download_times:%d, is_download_success[%d]",download_times, is_download_success);

        SleepMs(2000);
    }
    
    // 清理静默升级下载对象
    if (data.silent_upgrade == 1) {
        std::lock_guard<std::mutex> lock(silent_ota_download_mutex_);
        is_downloading_silent_ota_ = false;
        silent_ota_download_inf_.reset();
    }
    LOGD("ota download package end. spend:%lld(s)", GetSystemTickSec() - start_t);

    // 下载失败，删除临时文件
    // fs::path dest_temp_path = str_dest_temp_file;
    if (is_download_success != 0) {
        LOGE("download failed");
        if (ota_upgrade_type == 0) {
            DevModelStatus::update_ota_state(DevModelStatus::EU_OtaState::DOWNLOAD_FAILED);
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
        }
        return -1;
    }

    // MD5校验
    MD5 md5_t;
    char *md5out = md5_t.digestFile(str_dest_temp_file.c_str());

    if (strcmp(md5out, ota_md5.c_str()) != 0) {
        LOGE("ota download md5 check failed, md5out:%s, ota_md5:%s", md5out, ota_md5.c_str());
        if (ota_upgrade_type == 0) {
            DevModelStatus::update_ota_state(DevModelStatus::EU_OtaState::MD5_ERROR); // MD5校验失败
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
        }
        return -2;
    }

    LOGD("download success. str_dest_file:%s", str_dest_file.c_str());

    // 下载成功，重命名文件
    // fs::path dest_path = str_dest_file;
    try {
        fs::copy(str_dest_temp_file, str_dest_file, fs::copy_options::update_existing);
    } catch (const fs::filesystem_error &e) {
        std::cerr << e.what() << std::endl;
        LOGE("ota download copy file failed: %s", e.what());
        if (ota_upgrade_type == 0) {
            DevModelStatus::update_ota_state(DevModelStatus::EU_OtaState::DOWNLOAD_FAILED);
            EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_FAIL);
        }
        return -1;
    }

    // 删除临时文件
    try {
        if (fs::exists(str_dest_temp_file)) {
            fs::remove(str_dest_temp_file);
        }
    } catch (const fs::filesystem_error &e) {
        std::cerr << e.what() << std::endl;
    }

    if (ota_upgrade_type == 0) {
        EventBusService::Instance()->SendEvent(EV_FIRMWARE_UPGRADE_DOWNLOAD_SUCCESS);
    } else {
        // 静默升级下载成功，记录版本号
        if (SaveSilentOtaVersion(data.version)) {
            LOGD("silent OTA version saved: %s", data.version.c_str());
        } else {
            LOGW("failed to save silent OTA version: %s", data.version.c_str());
        }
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
        }
    }
}

void CtrlHandle::StopSilentOtaDownload() {
    std::lock_guard<std::mutex> lock(silent_ota_download_mutex_);
    if (is_downloading_silent_ota_ && silent_ota_download_inf_) {
        LOGW("StopSilentOtaDownload: stopping silent OTA download");
        silent_ota_download_inf_->StopDownload();
        is_downloading_silent_ota_ = false;
        silent_ota_download_inf_.reset();
    }
}

bool CtrlHandle::IsDownloadingSilentOta() const {
    return is_downloading_silent_ota_;
}

bool CtrlHandle::SaveSilentOtaVersion(const std::string& version) {
    try {
        Json::Value root;
        root["version"] = version;
        
        Json::StreamWriterBuilder builder;
        builder["indentation"] = "";
        std::string json_str = Json::writeString(builder, root);
        
        std::ofstream file(std::string(SILENT_UPDATE_PACKAGE_DIR) + std::string(SILENT_VERSION_JSON), std::ios::out | std::ios::trunc);
        if (!file.is_open()) {
            LOGE("failed to open file: %s", std::string(SILENT_UPDATE_PACKAGE_DIR) + std::string(SILENT_VERSION_JSON));
            return false;
        }
        file << json_str;
        file.close();
        return true;
    } catch (const std::exception& e) {
        LOGE("failed to save silent OTA version: %s", e.what());
        return false;
    }
}

int CtrlHandle::exec_handle(LDCtrlCmd::UserUnbind data) {
    // TODO. 
    LOGD("CtrlHandle UserUnbind ...");
    return 1;
}

// 清除基站被移动过的状态
int CtrlHandle::exec_handle(LDCtrlCmd::ClearRTKMove data) {
    LOGD("CtrlHandle ClearRTKMove ... is_move[%d]",data.is_move);
    if (data.is_move) {
        LOGD("SendEvent EV_RTK_MODULE_FRAME_CLEAR");
        EventBusService::Instance()->SendEvent(EV_RTK_MODULE_FRAME_CLEAR);
    }
    
    ConnectedStatus::set_rtk_move_sta(0);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::ClearErrCode data) {
    LOGD("CtrlHandle ClearErrCode ...");
    DevModelStatus::err_code = 0;
    DevModelStatus::err_code_change = true;
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::ClearEveCode data) {
    LOGD("CtrlHandle ClearEveCode ...");
    DevModelStatus::event_code = 0;
    DevModelStatus::event_code_change = true;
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
    DevParamInfo::anti_loss_radius = data.radius;
    EventBusService::Instance()->SendEvent(EV_APP_SAFETY_FENCE_SET);   
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::ExitRemote data)
{
    LOGD("CtrlHandle ExitRemote ...");
    EventBusService::Instance()->SendEvent(EV_STOP_REMOTE_CTRL_CMD);   
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::NestMowStart data) {
    LOGD("CtrlHandle NestMowStart ...");
    EventBusService::Instance()->SendEvent(EV_START_MOW_CHARGER_REGION_CMD);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::NestMowStop data) {
    LOGD("CtrlHandle NestMowStop ...");
    EventBusService::Instance()->SendEvent(EV_STOP_MOW_CHARGER_REGION_CMD);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::MaintenanceSwitchData data) {
    LOGD("CtrlHandle MaintenanceSwitchData ...");
    maintenance_switch_ = data.status;
    if (maintenance_switch_ == 1) {
        LOGI("recv app enter maintenance mode");
        EventBusService::Instance()->SendEvent(EV_MAINTENANCE_ENTER);
    } else {
        LOGI("recv app exit maintenance mode");
        EventBusService::Instance()->SendEvent(EV_MAINTENANCE_EXIT);
    }    
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::MaintenanceCheckData data) {
    LOGD("CtrlHandle MaintenanceCheckData ...");
    if(data.data.size() > 0) {
        LOGI("recv app maintenance check[%lu]:%s", data.data.size(), data.data.c_str());
        maintenance_switch_ = 1;
        EventBusService::Instance()->SendEvent(EV_MAINTENANCE_CHECK, data.data.c_str(), data.data.size());        
    }
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::MaintenanceCtrlData data) {
    LOGD("CtrlHandle MaintenanceCtrlData ...");
    if(data.sub.size() > 0) {
        LOGI("recv app maintenance ctrl[%lu]:%s", data.sub.size(), data.sub.c_str());
        ShmMod shm_mod;
        std::string sub = data.sub;
        if (sub == "motor_ctrl_open") {
            // 刀盘开
            ModMotorCtl motor_ctrl;
            motor_ctrl.work_mode = 2;
            motor_ctrl.speed = 2500;
            shm_mod.SetModByID(MOD_ID_MOTOR_CUTTER_CTL, &motor_ctrl);
            uint8_t mod_data[sizeof(uint8_t) + sizeof(ModMotorCtl)];
            mod_data[0] = MOD_ID_MOTOR_CUTTER_CTL;
            memcpy(mod_data + sizeof(uint8_t), &motor_ctrl, sizeof(ModMotorCtl));
            EventBusService::Instance()->SendEvent(EV_CARRIER_CTRL_MOD, mod_data, sizeof(uint8_t) + sizeof(ModMotorCtl));
        } else if (sub == "motor_ctrl_close") {
            // 刀盘关
            ModMotorCtl motor_ctrl;
            motor_ctrl.work_mode = 2;
            motor_ctrl.speed = 0;
            shm_mod.SetModByID(MOD_ID_MOTOR_CUTTER_CTL, &motor_ctrl);
            uint8_t mod_data[sizeof(uint8_t) + sizeof(ModMotorCtl)];
            mod_data[0] = MOD_ID_MOTOR_CUTTER_CTL;
            memcpy(mod_data + sizeof(uint8_t), &motor_ctrl, sizeof(ModMotorCtl));
            EventBusService::Instance()->SendEvent(EV_CARRIER_CTRL_MOD, mod_data, sizeof(uint8_t) + sizeof(ModMotorCtl));
        } else if (sub == "cutter_lift_high") {
            // 刀盘升降到最高
            ModCutterLiftCtl cutter_lift_ctrl;
            cutter_lift_ctrl.pwm = 0;
            cutter_lift_ctrl.height = 70;
            shm_mod.SetModByID(MOD_ID_CUTTER_LIFT_CTL, &cutter_lift_ctrl);
            uint8_t mod_data[sizeof(uint8_t) + sizeof(ModCutterLiftCtl)];
            mod_data[0] = MOD_ID_CUTTER_LIFT_CTL;
            memcpy(mod_data + sizeof(uint8_t), &cutter_lift_ctrl, sizeof(ModCutterLiftCtl));
            EventBusService::Instance()->SendEvent(EV_CARRIER_CTRL_MOD, mod_data, sizeof(uint8_t) + sizeof(ModCutterLiftCtl));
        } else if (sub == "cutter_lift_low") {
            // 刀盘升级到最低
            ModCutterLiftCtl cutter_lift_ctrl;
            cutter_lift_ctrl.pwm = 0;
            cutter_lift_ctrl.height = 30;
            shm_mod.SetModByID(MOD_ID_CUTTER_LIFT_CTL, &cutter_lift_ctrl);
            uint8_t mod_data[sizeof(uint8_t) + sizeof(ModCutterLiftCtl)];
            mod_data[0] = MOD_ID_CUTTER_LIFT_CTL;
            memcpy(mod_data + sizeof(uint8_t), &cutter_lift_ctrl, sizeof(ModCutterLiftCtl));
            EventBusService::Instance()->SendEvent(EV_CARRIER_CTRL_MOD, mod_data, sizeof(uint8_t) + sizeof(ModCutterLiftCtl));
        } else if (sub == "chassis_ctrl_forward") {
            // 前进
            ModChassisCtl chassis_ctrl;
            chassis_ctrl.mode = 2;
            chassis_ctrl.line_velocity = 350;
            chassis_ctrl.angular_velocity = 0;
            chassis_ctrl.Vacc = 0;
            chassis_ctrl.Wacc = 0;
            chassis_ctrl.work_or_not = 0;
            shm_mod.SetModByID(MOD_ID_CHASSIS_CTL, &chassis_ctrl);
            uint8_t mod_data[sizeof(uint8_t) + sizeof(ModChassisCtl)];
            mod_data[0] = MOD_ID_CHASSIS_CTL;
            memcpy(mod_data + sizeof(uint8_t), &chassis_ctrl, sizeof(ModChassisCtl));
            EventBusService::Instance()->SendEvent(EV_CARRIER_CTRL_MOD, mod_data, sizeof(uint8_t) + sizeof(ModChassisCtl));
        } else if (sub == "chassis_ctrl_backward") {
            // 后退
            ModChassisCtl chassis_ctrl;
            chassis_ctrl.mode = 2;
            chassis_ctrl.line_velocity = -350;
            chassis_ctrl.angular_velocity = 0;
            chassis_ctrl.Vacc = 0;
            chassis_ctrl.Wacc = 0;
            chassis_ctrl.work_or_not = 0;
            shm_mod.SetModByID(MOD_ID_CHASSIS_CTL, &chassis_ctrl);
            uint8_t mod_data[sizeof(uint8_t) + sizeof(ModChassisCtl)];
            mod_data[0] = MOD_ID_CHASSIS_CTL;
            memcpy(mod_data + sizeof(uint8_t), &chassis_ctrl, sizeof(ModChassisCtl));
            EventBusService::Instance()->SendEvent(EV_CARRIER_CTRL_MOD, mod_data, sizeof(uint8_t) + sizeof(ModChassisCtl));
        }
    }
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
        // 保存APP设置的遥控割草高度到配置文件，开始遥控割草时由 RemoteCtrlTask 加载
        GLOBAL_CFG.Set("remote_ctrl_cutter_height", height);
        EventBusService::Instance()->SendEvent(EV_CHANGE_REMOTE_CTL_CUTTER_HEIGHT_CMD, &height, sizeof(height));
        LOGD("------------CtrlHandle MowRemote SendEvent EV_CHANGE_REMOTE_CTL_CUTTER_HEIGHT_CMD---------------");
    }
    if (-1 != data.cutter_ctl) { // -1表示无效
        bret = true;
        DevModelStatus::mow_remote_cutter_ctl = data.cutter_ctl;
        DevModelStatus::mow_remote_state      = data.cutter_ctl; // APP表示这两个值一一对应；
        if (0 == data.cutter_ctl)
        {
            EventBusService::Instance()->SendEvent(EV_TURN_OFF_CUTTER_CMD);
            LOGD("------------CtrlHandle MowRemote SendEvent EV_TURN_OFF_CUTTER_CMD---------------");
        }
        else
        {
            EventBusService::Instance()->SendEvent(EV_TURN_ON_CUTTER_CMD);
            LOGD("------------CtrlHandle MowRemote SendEvent EV_TURN_ON_CUTTER_CMD---------------");
        }      
    }
    if (bret) {
        LOGD("------------CtrlHandle MowRemote SendEvent EV_REMOTE_CTRL_CMD---------------");
        EventBusService::Instance()->SendEvent(EV_REMOTE_CTRL_CMD);//发送事件让机器进入遥控状态；
        DevModelStatus::mow_remote_flag = true;
    }
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::EdgeCutCtrl data) {
    LOGD("CtrlHandle EdgeCutCtrl ... edge_switch:%d", data.edge_switch);
    if (data.edge_switch != 1 && data.edge_switch != 2) {
        LOGE("invalid edge_switch:%d", data.edge_switch);
        return -1;

    }
    CarrierIo::SetEdgeCutterArm(data.edge_switch);
    return 1;
}

int CtrlHandle::exec_handle(LDCtrlCmd::RemoteStream data) {
    LOGD("CtrlHandle RemoteStream ... action:%s", data.action.c_str());
    static const std::set<std::string> kValidActions = {"switch", "start", "stop", "query"};
    if (!kValidActions.count(data.action)) {
        LOGE("RemoteStream illegal action: %s", data.action.c_str());
        return -1;
    }

    // switch 时校验 transport 合法性
    static const std::set<std::string> kValidTransports = {"p2p", "kvs", "self_webrtc", "agora", "zego"};
    if (data.action == "switch" && !kValidTransports.count(data.transport)) {
        LOGE("RemoteStream illegal transport: %s", data.transport.c_str());
        return -1;
    }

    // 同进程直调 remote_stream 业务（替代原经 zhub 回环的 EV_REMOTE_STREAM_CTL 事件）
    nlohmann::json j;
    j["action"]    = data.action;
    j["transport"] = data.transport;
    j["req_id"]    = data.req_id;
    RemoteStreamService *svc = RemoteStreamService::Instance();
    if (svc == nullptr) {
        LOGE("RemoteStreamService instance is null");
        return -1;
    }
    svc->HandleCtl(j);
    return 1; // 成功=1：ret 原样作 state 上报云端（见 task_execute.cpp ParseReplyStateMessage）
}