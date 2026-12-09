#include "model_manager.h"
#include "ble_file_transfer.h"
#include "default_config.h"
#include "file_utils.h"
#include "date_time.h"
#include "ld_log.h"
#include <fstream>
#include <cstdint>
#include <functional>
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "map_status.h"
#include "rtk_manager.h"
#include "plan_manager.h"

BleFileTransfer *BleFileTransfer::instance_ = nullptr;
std::mutex BleFileTransfer::instance_mutex_;
BleFileTransfer::BleFileTransfer() {}

BleFileTransfer::~BleFileTransfer() {}

// 单例模式
BleFileTransfer *BleFileTransfer::GetInstance() {
    if (instance_ == nullptr) {
        instance_mutex_.lock();
        if (instance_ == nullptr) {
            instance_ = new BleFileTransfer();
        }
        instance_mutex_.unlock();
    }
    return instance_;
}

void BleFileTransfer::StartSendMapFile() {
    if (map_thread_flag_ == false) {        
        map_thread_flag_ = true;
        send_map_thread_ = std::thread(std::bind(&BleFileTransfer::SendMapFileThread, this));
    }
}

void BleFileTransfer::StopSendMapFile() {
    if (map_thread_flag_ == true) {
        map_thread_flag_ = false;
        if (send_map_thread_.joinable()) {
            send_map_thread_.join();
        }
    }
}

void BleFileTransfer::StartSendBridgeFile() {
    if (bridge_thread_flag_ == false) {
        bridge_thread_flag_ = true;
        send_bridge_thread_ = std::thread(std::bind(&BleFileTransfer::SendBridgeFileThread, this));
    }
}

void BleFileTransfer::StopSendBridgeFile() {
    if (bridge_thread_flag_ == true) {
        bridge_thread_flag_ = false;
        if (send_bridge_thread_.joinable()) {
            send_bridge_thread_.join();
        }
    }
}

void BleFileTransfer::StartSendAreaFile() {
    if (area_thread_flag_ == false) {
        area_thread_flag_ = true;
        send_area_thread_ = std::thread(std::bind(&BleFileTransfer::SendAreaFileThread, this));
    }
}

void BleFileTransfer::StopSendAreaFile() {
    if (area_thread_flag_ == true) {
        area_thread_flag_ = false;
        if (send_area_thread_.joinable()) {
            send_area_thread_.join();
        }
    }
}

void BleFileTransfer::StartSendPlanFile() {
    if (plan_thread_flag_ == false) {
        plan_thread_flag_ = true;
        send_plan_thread_ = std::thread(std::bind(&BleFileTransfer::SendPlanFileThread, this));
    }
}

void BleFileTransfer::StopSendPlanFile() {
    if (plan_thread_flag_ == true) {
        plan_thread_flag_ = false;
        if (send_plan_thread_.joinable()) {
            send_plan_thread_.join();
        }
    }
}

void BleFileTransfer::StartSendBackupFile() {
    if (backup_thread_flag_ == false) {
        backup_thread_flag_ = true;
        send_backup_thread_ = std::thread(std::bind(&BleFileTransfer::SendBackupFileThread, this));
    }
}

void BleFileTransfer::StopSendBackupFile() {
    if (backup_thread_flag_ == true) {
        backup_thread_flag_ = false;
        if (send_backup_thread_.joinable()) {
            send_backup_thread_.join();
        }
    }
}

void BleFileTransfer::StartSendRtkFile() {
    if (FileUtils::FileExist(RTK_TAR_FILE_PATH) == false) {
        LOGE("rtk tar file %s not exist", RTK_TAR_FILE_PATH);
        return;
    }

    if (rtk_thread_flag_ == false) {
        rtk_thread_flag_ = true;
        send_rtk_thread_ = std::thread(std::bind(&BleFileTransfer::SendRtkFileThread, this));
    }
}

void BleFileTransfer::StopSendRtkFile() {
    if (rtk_thread_flag_ == true) {
        rtk_thread_flag_ = false;
        if (send_rtk_thread_.joinable()) {
            send_rtk_thread_.join();
        }
    }
}

void BleFileTransfer::SendMapFileThread() {
    LOGD("BleFileTransfer::SendMapFileThread");

    std::ifstream ifs;
    uint8_t send_buf[256];
    uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
    uint16_t fw_txlen   = 0;
    uint16_t pack_index = 1;
    uint16_t total_pack = 0;
    int32_t rlen        = 0;
    bool read_flag      = true;
    uint64_t start_time = GetCurrentTickMs();
    uint16_t file_id    = static_cast<uint16_t>(std::hash<uint64_t>()(start_time));
    std::string file_path = EXTENSION_BLUETOOTH_MAP_DIR;

    if (ifs.is_open() == true) {
        ifs.seekg(0);
    } else {
        ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
        if (ifs.is_open() == false) {
            LOGE("file_path:%s not exist", file_path.c_str());
            return;
        }
    }
    int size = FileUtils::GetFileSize(file_path);
    if (size < 0) {
        return;
    }
    total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
    LOGI("start send map file:size[%d],fw_pagesize[%d],total_pack[%d],file_id[%d],path[%s]", size, fw_pagesize, total_pack, file_id, file_path.c_str());

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj == nullptr) {
        LOGE("ble_obj is nullptr");
        return;
    }

    while (map_thread_flag_) {
        if (read_flag) {
            ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
            rlen = ifs.gcount();
            if (rlen <= 0) {
                continue;
            }
            LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
            head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
            head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
            head_ptr->type          = FILE_TYPE_MAP;
            head_ptr->pack_index    = pack_index;
            head_ptr->total_pack    = total_pack;
            head_ptr->file_id       = file_id;
            read_flag               = false;
        }
        
        ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);

        fw_txlen += rlen;
        LOGD("fw_txlen:%d,pack_index:%d send ok", fw_txlen, pack_index);

        if (fw_txlen == size) {
            LOGD("%d send done, time:%llu, start_time:%llu, consume time:%llu", FILE_TYPE_MAP, GetCurrentTickMs(), start_time, GetCurrentTickMs() - start_time);
            return;
        }
        read_flag = true;
        pack_index++;

        SleepMs(100);
    }
}

void BleFileTransfer::SendBridgeFileThread() {
    LOGD("BleFileTransfer::SendBridgeFileThread");

    std::ifstream ifs;
    uint8_t send_buf[256];
    uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
    uint16_t fw_txlen   = 0;
    uint16_t pack_index = 1;
    uint16_t total_pack = 0;
    int32_t rlen        = 0;
    uint64_t start_time = GetCurrentTickMs();
    bool read_flag      = true;
    uint16_t file_id    = static_cast<uint16_t>(std::hash<uint64_t>()(start_time));
    std::string file_path = EXTENSION_BLUETOOTH_BRIDGE_DIR;

    if (ifs.is_open() == true) {
        ifs.seekg(0);
    } else {
        ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
        if (ifs.is_open() == false) {
            LOGE("file_path:%s not exist", file_path.c_str());
            return;
        }
    }
    int size = FileUtils::GetFileSize(file_path);
    if (size < 0) {
        return;
    }
    total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
    LOGI("start send bridge file:size[%d],fw_pagesize[%d],total_pack[%d],file_id[%d],path[%s]", size, fw_pagesize, total_pack, file_id, file_path.c_str());

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj == nullptr) {
        LOGE("ble_obj is nullptr");
        return;
    }

    while (bridge_thread_flag_) {
        if (read_flag) {
            ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
            rlen = ifs.gcount();
            if (rlen <= 0) {
                continue;
            }
            LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
            head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
            head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
            head_ptr->type          = FILE_TYPE_ECEL_BRIDGE;
            head_ptr->pack_index    = pack_index;
            head_ptr->total_pack    = total_pack;
            head_ptr->file_id       = file_id;
            read_flag               = false;
        }
        
        ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);

        fw_txlen += rlen;
        LOGD("fw_txlen:%d,pack_index:%d send ok", fw_txlen, pack_index);

        if (fw_txlen == size) {
            LOGD("%d send done, time:%llu, start_time:%llu, consume time:%llu", FILE_TYPE_ECEL_BRIDGE, GetCurrentTickMs(), start_time, GetCurrentTickMs() - start_time);
            return;
        }
        read_flag = true;
        pack_index++;

        SleepMs(100);
    }
}

void BleFileTransfer::SendAreaFileThread() {
    LOGD("BleFileTransfer::SendAreaFileThread");

    std::ifstream ifs;
    uint8_t send_buf[256];
    uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
    uint16_t fw_txlen   = 0;
    uint16_t pack_index = 1;
    uint16_t total_pack = 0;
    int32_t rlen        = 0;
    bool read_flag      = true;
    uint64_t start_time = GetCurrentTickMs();
    uint16_t file_id    = static_cast<uint16_t>(std::hash<uint64_t>()(start_time));
    std::string file_path = AREA_SETTING;

    if (ifs.is_open() == true) {
        ifs.seekg(0);
    } else {
        ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
        if (ifs.is_open() == false) {
            LOGE("file_path:%s not exist", file_path.c_str());
            return;
        }
    }
    int size = FileUtils::GetFileSize(file_path);
    if (size < 0) {
        return;
    }
    total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
    LOGI("start send area file:size[%d],fw_pagesize[%d],total_pack[%d],file_id[%d],path[%s]", size, fw_pagesize, total_pack, file_id, file_path.c_str());

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj == nullptr) {
        LOGE("ble_obj is nullptr");
        return;
    }

    while (area_thread_flag_) {
        if (read_flag) {
            ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
            rlen = ifs.gcount();
            if (rlen <= 0) {
                continue;
            }
            LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
            head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
            head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
            head_ptr->type          = FILE_TYPE_AREA;
            head_ptr->pack_index    = pack_index;
            head_ptr->total_pack    = total_pack;
            head_ptr->file_id       = file_id;
            read_flag               = false;
        }
        
        ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);

        fw_txlen += rlen;
        LOGD("fw_txlen:%d,pack_index:%d send ok", fw_txlen, pack_index);

        if (fw_txlen == size) {
            LOGD("%d send done, time:%llu, start_time:%llu, consume time:%llu", FILE_TYPE_AREA, GetCurrentTickMs(), start_time, GetCurrentTickMs() - start_time);
            return;
        }
        read_flag = true;
        pack_index++;

        SleepMs(100);
    }
}

void BleFileTransfer::SendPlanFileThread() {
    LOGD("BleFileTransfer::SendPlanFileThread");

    std::ifstream ifs;
    uint8_t send_buf[256];
    uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
    uint16_t fw_txlen   = 0;
    uint16_t pack_index = 1;
    uint16_t total_pack = 0;
    int32_t rlen        = 0;
    bool read_flag      = true;
    uint64_t start_time = GetCurrentTickMs();
    uint16_t file_id    = static_cast<uint16_t>(std::hash<uint64_t>()(start_time));
    std::string file_path = TIMING_CONFIG;

    if (ifs.is_open() == true) {
        ifs.seekg(0);
    } else {
        ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
        if (ifs.is_open() == false) {
            LOGE("file_path:%s not exist", file_path.c_str());
            return;
        }
    }
    int size = FileUtils::GetFileSize(file_path);
    if (size < 0) {
        return;
    }
    total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
    LOGI("start send plan file:size[%d],fw_pagesize[%d],total_pack[%d],file_id[%d],path[%s]", size, fw_pagesize, total_pack, file_id, file_path.c_str());

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj == nullptr) {
        LOGE("ble_obj is nullptr");
        return;
    }

    while (plan_thread_flag_) {
        if (read_flag) {
            ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
            rlen = ifs.gcount();
            if (rlen <= 0) {
                continue;
            }
            LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
            head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
            head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
            head_ptr->type          = FILE_TYPE_PLAN;
            head_ptr->pack_index    = pack_index;
            head_ptr->total_pack    = total_pack;
            head_ptr->file_id       = file_id;
            read_flag               = false;
        }
        
        ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);

        fw_txlen += rlen;
        LOGD("fw_txlen:%d,pack_index:%d send ok", fw_txlen, pack_index);

        if (fw_txlen == size) {
            LOGD("%d send done, time:%llu, start_time:%llu, consume time:%llu", FILE_TYPE_PLAN, GetCurrentTickMs(), start_time, GetCurrentTickMs() - start_time);
            return;
        }
        read_flag = true;
        pack_index++;

        SleepMs(100);
    }
}

void BleFileTransfer::SendBackupFileThread() {
    LOGD("BleFileTransfer::SendBackupFileThread");

    std::ifstream ifs;
    uint8_t send_buf[256];
    uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
    uint16_t fw_txlen   = 0;
    uint16_t pack_index = 1;
    uint16_t total_pack = 0;
    int32_t rlen        = 0;
    bool read_flag      = true;
    uint64_t start_time = GetCurrentTickMs();
    uint16_t file_id    = static_cast<uint16_t>(std::hash<uint64_t>()(start_time));
    std::string file_path = MapStatus::multi_maps_info_file_path;

    if (ifs.is_open() == true) {
        ifs.seekg(0);
    } else {
        ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
        if (ifs.is_open() == false) {
            LOGE("file_path:%s not exist", file_path.c_str());
            return;
        }
    }
    int size = FileUtils::GetFileSize(file_path);
    if (size < 0) {
        return;
    }
    total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
    LOGI("start send plan file:size[%d],fw_pagesize[%d],total_pack[%d],file_id[%d],path[%s]", size, fw_pagesize, total_pack, file_id, file_path.c_str());

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj == nullptr) {
        LOGE("ble_obj is nullptr");
        return;
    }

    while (backup_thread_flag_) {
        if (read_flag) {
            ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
            rlen = ifs.gcount();
            if (rlen <= 0) {
                continue;
            }
            LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
            head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
            head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
            head_ptr->type          = FILE_TYPE_BACKUP;
            head_ptr->pack_index    = pack_index;
            head_ptr->total_pack    = total_pack;
            head_ptr->file_id       = file_id;
            read_flag               = false;
        }
        
        ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);

        fw_txlen += rlen;
        LOGD("fw_txlen:%d,pack_index:%d send ok", fw_txlen, pack_index);

        if (fw_txlen == size) {
            LOGD("%d send done, time:%llu, start_time:%llu, consume time:%llu", FILE_TYPE_BACKUP, GetCurrentTickMs(), start_time, GetCurrentTickMs() - start_time);
            return;
        }
        read_flag = true;
        pack_index++;

        SleepMs(100);
    }
}

void BleFileTransfer::SendRtkFileThread() {
    LOGD("BleFileTransfer::SendRtkFileThread");
    
    std::ifstream ifs;
    uint8_t send_buf[256];
    uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
    uint16_t fw_txlen   = 0;
    uint16_t pack_index = 1;
    uint16_t total_pack = 0;
    int32_t rlen        = 0;
    bool read_flag      = true;
    uint64_t start_time = GetCurrentTickMs();
    uint16_t file_id    = static_cast<uint16_t>(std::hash<uint64_t>()(start_time));
    std::string file_path = RTK_BASE_INFO_FILE_PATH;

    if (ifs.is_open() == true) {
        ifs.seekg(0);
    } else {
        ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
        if (ifs.is_open() == false) {
            LOGE("file_path:%s not exist", file_path.c_str());
            return;
        }
    }
    int size = FileUtils::GetFileSize(file_path);
    if (size < 0) {
        return;
    }
    total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
    LOGI("start send rtk file:size[%d],fw_pagesize[%d],total_pack[%d],file_id[%d],path[%s]", size, fw_pagesize, total_pack, file_id, file_path.c_str());

    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj == nullptr) {
        LOGE("ble_obj is nullptr");
        return;
    }

    while (rtk_thread_flag_) {
        if (read_flag) {
            ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
            rlen = ifs.gcount();
            if (rlen <= 0) {
                continue;
            }
            LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
            head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
            head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
            head_ptr->type          = FILE_TYPE_RTK;
            head_ptr->pack_index    = pack_index;
            head_ptr->total_pack    = total_pack;
            head_ptr->file_id       = file_id;
            read_flag               = false;
        }
        
        ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);

        fw_txlen += rlen;
        LOGD("fw_txlen:%d,pack_index:%d send ok", fw_txlen, pack_index);

        if (fw_txlen == size) {
            LOGD("%d send done, time:%llu, start_time:%llu, consume time:%llu", FILE_TYPE_MAP, GetCurrentTickMs(), start_time, GetCurrentTickMs() - start_time);
            return;
        }
        read_flag = true;
        pack_index++;

        SleepMs(100);
    }

}

void BleFileTransfer::ReqSendFileHandle(const std::string &cmd_data, int cmd_len) {
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);
    
    if (data.isMember("type") && data["type"].isInt() &&
        data.isMember("sub_file") && data["sub_file"].isArray() && data["sub_file"].size() > 0) {
        int type = data["type"].asInt();
        if (type == FILE_TYPE_MAP) {
            SendMapSubFile(cmd_data, cmd_len);
        } else if (type == FILE_TYPE_ECEL_BRIDGE) {
            SendBridgeSubFile(cmd_data, cmd_len);
        } else if (type == FILE_TYPE_AREA) {
            SendAreaSubFile(cmd_data, cmd_len);
        } else if (type == FILE_TYPE_PLAN) {
            SendPlanSubFile(cmd_data, cmd_len);
        } else if (type == FILE_TYPE_BACKUP) {
            SendBackupSubFile(cmd_data, cmd_len);
        } else if (type == FILE_TYPE_RTK) {
            SendRtkSubFile(cmd_data, cmd_len);
        }
    }
}

void BleFileTransfer::SendMapSubFile(const std::string &cmd_data, int cmd_len) {
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);

    if (data.isMember("sub_file") && data["sub_file"].isArray() && data["sub_file"].size() > 0 &&
        data.isMember("file_id") && data["file_id"].isInt()) {
        std::string file_path = EXTENSION_BLUETOOTH_MAP_DIR;
        std::ifstream ifs;
        if (ifs.is_open() == true) {
            ifs.seekg(0);
        } else {
            ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
            if (ifs.is_open() == false) {
                LOGE("file_path:%s not exist", file_path.c_str());
                return;
            }
        }
        int size = FileUtils::GetFileSize(file_path);
        if (size < 0) {
            return;
        }
        uint8_t send_buf[256];
        uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
        uint16_t total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
        uint16_t file_id = data["file_id"].asInt();

        auto ble_obj = ModelManager::Instance()->BleModel();
        if (ble_obj == nullptr) {
            LOGE("ble_obj is nullptr");
            return;
        }

        const Json::Value &source_array = data["sub_file"];
        for (const auto &item : source_array) {
            int index = item.asInt();
            if (index == 0) {
                BLE_FILE_TRANSFER->StopSendMapFile();
                BLE_FILE_TRANSFER->StartSendMapFile();
                return;
            } else {
                ifs.seekg(index * fw_pagesize);
                ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
                int32_t rlen = ifs.gcount();
                if (rlen <= 0) {
                    return;
                }
                LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
                head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
                head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
                head_ptr->type          = FILE_TYPE_MAP;
                head_ptr->pack_index    = index;
                head_ptr->total_pack    = total_pack;
                head_ptr->file_id       = file_id;

                ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);
            }
        }
    }
}

void BleFileTransfer::SendBridgeSubFile(const std::string &cmd_data, int cmd_len) {
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);

    if (data.isMember("sub_file") && data["sub_file"].isArray() && data["sub_file"].size() > 0 &&
        data.isMember("file_id") && data["file_id"].isInt()) {
        std::string file_path = EXTENSION_BLUETOOTH_BRIDGE_DIR;
        std::ifstream ifs;
        if (ifs.is_open() == true) {
            ifs.seekg(0);
        } else {
            ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
            if (ifs.is_open() == false) {
                LOGE("file_path:%s not exist", file_path.c_str());
                return;
            }
        }
        int size = FileUtils::GetFileSize(file_path);
        if (size < 0) {
            return;
        }
        uint8_t send_buf[256];
        uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
        uint16_t total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
        uint16_t file_id = data["file_id"].asInt();

        auto ble_obj = ModelManager::Instance()->BleModel();
        if (ble_obj == nullptr) {
            LOGE("ble_obj is nullptr");
            return;
        }

        const Json::Value &source_array = data["sub_file"];
        for (const auto &item : source_array) {
            int index = item.asInt();
            if (index == 0) {
                BLE_FILE_TRANSFER->StopSendBridgeFile();
                BLE_FILE_TRANSFER->StartSendBridgeFile();
                return;
            } else {
                ifs.seekg(index * fw_pagesize);
                ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
                int32_t rlen = ifs.gcount();
                if (rlen <= 0) {
                    return;
                }
                LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
                head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
                head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
                head_ptr->type          = FILE_TYPE_ECEL_BRIDGE;
                head_ptr->pack_index    = index;
                head_ptr->total_pack    = total_pack;
                head_ptr->file_id       = file_id;

                ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);
            }
        }
    }
}

void BleFileTransfer::SendAreaSubFile(const std::string &cmd_data, int cmd_len) {
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);

    if (data.isMember("sub_file") && data["sub_file"].isArray() && data["sub_file"].size() > 0 &&
        data.isMember("file_id") && data["file_id"].isInt()) {
        std::string file_path = AREA_SETTING;
        std::ifstream ifs;
        if (ifs.is_open() == true) {
            ifs.seekg(0);
        } else {
            ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
            if (ifs.is_open() == false) {
                LOGE("file_path:%s not exist", file_path.c_str());
                return;
            }
        }
        int size = FileUtils::GetFileSize(file_path);
        if (size < 0) {
            return;
        }
        uint8_t send_buf[256];
        uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
        uint16_t total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
        uint16_t file_id = data["file_id"].asInt();

        auto ble_obj = ModelManager::Instance()->BleModel();
        if (ble_obj == nullptr) {
            LOGE("ble_obj is nullptr");
            return;
        }

        const Json::Value &source_array = data["sub_file"];
        for (const auto &item : source_array) {
            int index = item.asInt();
            if (index == 0) {
                BLE_FILE_TRANSFER->StopSendAreaFile();
                BLE_FILE_TRANSFER->StartSendAreaFile();
                return;
            } else {
                ifs.seekg(index * fw_pagesize);
                ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
                int32_t rlen = ifs.gcount();
                if (rlen <= 0) {
                    return;
                }
                LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
                head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
                head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
                head_ptr->type          = FILE_TYPE_AREA;
                head_ptr->pack_index    = index;
                head_ptr->total_pack    = total_pack;
                head_ptr->file_id       = file_id;

                ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);
            }
        }
    }
}

void BleFileTransfer::SendPlanSubFile(const std::string &cmd_data, int cmd_len) {
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);

    if (data.isMember("sub_file") && data["sub_file"].isArray() && data["sub_file"].size() > 0 &&
        data.isMember("file_id") && data["file_id"].isInt()) {
        PLAN_MANAGER_OBJ->EnsurePlanFile();
        std::string file_path = TIMING_CONFIG;
        std::ifstream ifs;
        if (ifs.is_open() == true) {
            ifs.seekg(0);
        } else {
            ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
            if (ifs.is_open() == false) {
                LOGE("file_path:%s not exist", file_path.c_str());
                return;
            }
        }
        int size = FileUtils::GetFileSize(file_path);
        if (size < 0) {
            return;
        }
        uint8_t send_buf[256];
        uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
        uint16_t total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
        uint16_t file_id = data["file_id"].asInt();

        auto ble_obj = ModelManager::Instance()->BleModel();
        if (ble_obj == nullptr) {
            LOGE("ble_obj is nullptr");
            return;
        }

        const Json::Value &source_array = data["sub_file"];
        for (const auto &item : source_array) {
            int index = item.asInt();
            if (index == 0) {
                BLE_FILE_TRANSFER->StopSendPlanFile();
                BLE_FILE_TRANSFER->StartSendPlanFile();
                return;
            } else {
                ifs.seekg(index * fw_pagesize);
                ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
                int32_t rlen = ifs.gcount();
                if (rlen <= 0) {
                    return;
                }
                LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
                head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
                head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
                head_ptr->type          = FILE_TYPE_PLAN;
                head_ptr->pack_index    = index;
                head_ptr->total_pack    = total_pack;
                head_ptr->file_id       = file_id;

                ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);
            }
        }
    }
}

void BleFileTransfer::SendBackupSubFile(const std::string &cmd_data, int cmd_len) {
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);

    if (data.isMember("sub_file") && data["sub_file"].isArray() && data["sub_file"].size() > 0 &&
        data.isMember("file_id") && data["file_id"].isInt()) {
        std::string file_path = MapStatus::multi_maps_info_file_path;
        std::ifstream ifs;
        if (ifs.is_open() == true) {
            ifs.seekg(0);
        } else {
            ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
            if (ifs.is_open() == false) {
                LOGE("file_path:%s not exist", file_path.c_str());
                return;
            }
        }
        int size = FileUtils::GetFileSize(file_path);
        if (size < 0) {
            return;
        }
        uint8_t send_buf[256];
        uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
        uint16_t total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
        uint16_t file_id = data["file_id"].asInt();

        auto ble_obj = ModelManager::Instance()->BleModel();
        if (ble_obj == nullptr) {
            LOGE("ble_obj is nullptr");
            return;
        }

        const Json::Value &source_array = data["sub_file"];
        for (const auto &item : source_array) {
            int index = item.asInt();
            if (index == 0) {
                BLE_FILE_TRANSFER->StopSendBackupFile();
                BLE_FILE_TRANSFER->StartSendBackupFile();
                return;
            } else {
                ifs.seekg(index * fw_pagesize);
                ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
                int32_t rlen = ifs.gcount();
                if (rlen <= 0) {
                    return;
                }
                LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
                head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
                head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
                head_ptr->type          = FILE_TYPE_BACKUP;
                head_ptr->pack_index    = index;
                head_ptr->total_pack    = total_pack;
                head_ptr->file_id       = file_id;

                ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);
            }
        }
    }
}

void BleFileTransfer::SendRtkSubFile(const std::string &cmd_data, int cmd_len) {
    Json::Value data;
    JsoncppParseRead::ReadStringToJson(cmd_data, data);

    if (data.isMember("sub_file") && data["sub_file"].isArray() && data["sub_file"].size() > 0 &&
        data.isMember("file_id") && data["file_id"].isInt()) {
        std::string file_path = RTK_BASE_INFO_FILE_PATH;
        std::ifstream ifs;
        if (ifs.is_open() == true) {
            ifs.seekg(0);
        } else {
            ifs.open(file_path, std::ios_base::in | std::ios_base::binary);
            if (ifs.is_open() == false) {
                LOGE("file_path:%s not exist", file_path.c_str());
                return;
            }
        }
        int size = FileUtils::GetFileSize(file_path);
        if (size < 0) {
            return;
        }
        uint8_t send_buf[256];
        uint8_t fw_pagesize = MAX_PACK_DATA_LEN - sizeof(LdBleFileProtocolHead);
        uint16_t total_pack = (size / fw_pagesize) + ((size % fw_pagesize) == 0 ? 0 : 1);
        uint16_t file_id = data["file_id"].asInt();

        auto ble_obj = ModelManager::Instance()->BleModel();
        if (ble_obj == nullptr) {
            LOGE("ble_obj is nullptr");
            return;
        }

        const Json::Value &source_array = data["sub_file"];
        for (const auto &item : source_array) {
            int index = item.asInt();
            if (index == 0) {
                BLE_FILE_TRANSFER->StopSendRtkFile();
                BLE_FILE_TRANSFER->StartSendRtkFile();
                return;
            } else {
                ifs.seekg(index * fw_pagesize);
                ifs.read((char *)(send_buf + sizeof(LdBleFileProtocolHead)), fw_pagesize);
                int32_t rlen = ifs.gcount();
                if (rlen <= 0) {
                    return;
                }
                LdBleFileProtocolHead *head_ptr = (LdBleFileProtocolHead *)send_buf;
                head_ptr->header_len    = sizeof(LdBleFileProtocolHead);
                head_ptr->version       = BLE_FILE_PROTOCOL_VERSION;
                head_ptr->type          = FILE_TYPE_RTK;
                head_ptr->pack_index    = index;
                head_ptr->total_pack    = total_pack;
                head_ptr->file_id       = file_id;

                ble_obj->PubData(LD_BLE_CMD_SEND_FILE, (char *)send_buf, sizeof(LdBleFileProtocolHead) + rlen);
            }
        }
    }
}