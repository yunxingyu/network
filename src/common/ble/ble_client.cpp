#include "ble_client.h"
#include "aes128.h"
#include "connect_status.h"
#include "date_time.h"
#include "event_service.h"
#include "file_utils.h"
#include "ble_service.h"
#include "ld_log.h"
#include <chrono>
#include <cstdio>
#include "ble_file_transfer.h"
#include "dev_shm.h"

BleClient::BleClient() : ModelBle() {
}

BleClient::~BleClient() {
    // 在析构函数中直接调用非虚函数，避免虚函数调用问题
    BleClient::Stop();
}

void BleClient::OnInit() {
    BleLogInit();

#if defined(BLE_DISABLE_APP_ENCRYPT)
    LOGI("BLE app-layer AES-128: DISABLED (rely on link-layer AES-CCM). Dual-stack default send = secure-link(plaintext)");
#else
    LOGI("BLE app-layer AES-128: ENABLED (AES-128 ECB). Dual-stack default send = legacy-aes");
#endif

    // TODO:蓝牙广播名字 产品型号_SN后4位
    Json::Value machine_info;
    if (JsoncppParseRead().ReadFileToJson(MACHINE_INFO_PATH, machine_info)) {
        std::string sn;
        if (machine_info.isMember("sn") && machine_info["sn"].isString()) {
            sn = machine_info["sn"].asString();
            LOGI("Serial Number [sn]: %s\n", sn.c_str());
        }
        std::string model = "";
        if (machine_info.isMember("category") && machine_info["category"].isString()) {
            model = machine_info["category"].asString();
            LOGI("Model: %s\n", model.c_str());
        }
        ModProductInfoFb product_info;
        DevShmObj::dev_mod_shm.GetModByID(MOD_ID_PRODUCT_INFO_FB, &product_info);
        if (model.empty()) {
            model = product_info.model;
        }
        if (model.empty()) {
            model = "MOWER";
        }
        if (sn.empty()) {
            sn = "noSN";
        }
        char ble_name[16] = {0};
        snprintf(ble_name, sizeof(ble_name), "%s_%s", model.c_str(), sn.substr(sn.length() - 4).c_str());
        BLE_SERVICE->Init(ble_name, nullptr);
    } else {
        LOGE("Read json from file %s failed", MACHINE_INFO_PATH);
        BLE_SERVICE->Init();
    }
    
    BLE_SERVICE->RegisterBtConnectionCallback([this](char *addr, gatts_connection_event_t event, int err) {
        GatConnectCb(addr, event, err);
    });
    BLE_SERVICE->RegisterBTWriteMsgCallback([this](gatts_char_write_req_t *char_write) {
        GatMessageCb(char_write);
    });

    ble_task_ptr_ = std::make_shared<BleTask>();
    ble_task_ptr_->RegisterSendDataCallback([this](uint8_t package_type, uint8_t package_cmd, char *p_data, int p_data_len) {
        return SendData(package_type, package_cmd, p_data, p_data_len);
    });
    ble_task_ptr_->RegisterUpdateHeartTimeCallback([this](uint64_t heartbeat_time_ms) {
        UpdateHeartTimems(heartbeat_time_ms);
    });
    ble_task_ptr_->RegisterCtrlResultCallback([this](uint8_t pack_cmd, int code) {
        LOGD("BleClient::RegisterCtrlResultCallback pack_cmd:%02x, code:%d", pack_cmd, code);
        if (pack_cmd == LD_BLE_CMD_PIN_VERIFICATION) {
            if (code == 1) {
                pin_check_flag_ = true;
                ConnectedStatus::bt_state = 1;
                bt_connecting_displayed_ = false; // 连接中灯显结束（常亮由 ctrl_handle 的 CONNECTED 事件驱动）
            } else {
                pin_check_flag_ = false;
            }
        }
    });
}

void BleClient::Start() {
    if (thread_flag_ == false) {
        thread_flag_ = true;
        ble_thread_ = std::thread(std::bind(&BleClient::WorkThread, this)); 
    }

    if (!send_thread_running_) {
        send_thread_running_ = true;
        send_thread_ = std::thread(&BleClient::SendThreadFunc, this);
    }

    if (!recv_thread_running_) {
        recv_thread_running_ = true;
        recv_thread_ = std::thread(&BleClient::RecvThreadFunc, this);
    }
}

void BleClient::Stop() {
    // 停止发送线程
    if (send_thread_running_) {
        send_thread_running_ = false;
        send_queue_cv_.notify_all();
        if (send_thread_.joinable()) {
            send_thread_.join();
        }
    }

    // 停止接收处理线程
    if (recv_thread_running_) {
        recv_thread_running_ = false;
        recv_queue_cv_.notify_all();
        if (recv_thread_.joinable()) {
            recv_thread_.join();
        }
    }

    if (thread_flag_ == true) {
        thread_flag_ = false;
        if (ble_thread_.joinable()) {
            ble_thread_.join();
        }
    }

    BLE_SERVICE->Stop();
}

void BleClient::PubData(uint8_t cmd, const char *data, uint32_t len) {
    SendData(PACKAGE_TYPE_CMD_CTL, cmd, data, len);
}

void BleClient::UpdateConnected(bool connect_flag) {
    connect_flag_ = connect_flag;
    if (connect_flag == false) {
        broadcast_success_ = false;
        pin_check_flag_ = false;
        last_heart_ms_ = 0;
        connected_time_ms = 0;
        // 断开报 EV_BT_DISCONNECTED（灯灭 + 云端 1002）的两种上下文：
        // 1) PIN 通过过的会话断开（bt_state=1）；
        // 2) "连接中"（已报 CONNECTING、灯在闪）的断开——配对失败/超时同样要熄灭闪烁灯。
        // 广播期无 GATT 连接的断开两个条件都不满足，不发，保持原防误报设计
        if (ConnectedStatus::bt_state() == 1 || bt_connecting_displayed_) {
            EventBusService::Instance()->SendEvent(EV_BT_DISCONNECTED);
        }
        bt_connecting_displayed_ = false;
        ConnectedStatus::bt_state = 0;
        ble_processor_.ResetMode();   // 断连：清锁定的数据模式，下次连接重新探测
        recv_pack_map_.clear();       // 清跨连接残留的组包缓冲

        {
            std::lock_guard<std::mutex> lock(recv_pack_map_mutex_);
            if (!recv_pack_map_.empty()) {
                LOGD("bt disconnected, clear %zu pending recv packs", recv_pack_map_.size());
                recv_pack_map_.clear();
            }
        }

        // 清空接收处理队列：断连后未处理的包已无意义，避免恢复连接后处理过期数据
        {
            std::lock_guard<std::mutex> lock(recv_queue_mutex_);
            if (!recv_queue_.empty()) {
                LOGD("bt disconnected, clear %zu pending recv tasks", recv_queue_.size());
                while (!recv_queue_.empty()) {
                    recv_queue_.pop();
                }
            }
        }
    }

    if (connect_flag == true) {
        connected_time_ms = NowMs();
        // 连接建立、PIN 未过：报"连接中"（面板蓝牙灯闪烁 + 云端 1001 + 语音 P002）；
        // PIN 通过后由 ctrl_handle 的 EV_BT_CONNECTED 覆盖为常亮
        if (ConnectedStatus::bt_state() == 0) {
            EventBusService::Instance()->SendEvent(EV_BT_CONNECTING);
            bt_connecting_displayed_ = true;
        }
    }
}

void BleClient::WorkThread() {

    while (thread_flag_) {
        if (!connect_flag_ && !broadcast_success_) {
            if (BLE_SERVICE->BroadCast()) {
                LOGD("Broadcast btmg success");
                broadcast_success_ = true; // 广播成功，等待连接
            } else {
                LOGD("Broadcast btmg failed");
            }
        }

        static auto prevT0 = GetCurrentTickMs();
        if (GetCurrentTickMs() - prevT0 > 30 * 1000) {
            prevT0 = GetCurrentTickMs();
            LOGD("BT WorkThread running. connect_flag_:%d  broadcast_success_:%d pinCheck:%d is_distribute_net_:%d",
                 connect_flag_, broadcast_success_, pin_check_flag_, is_distribute_net_);
        }

        // 连接成功，等待pin码验证
        if (connect_flag_ == true && broadcast_success_ == true && pin_check_flag_ == false && (connected_time_ms > 0 && GetCurrentTickMs() - connected_time_ms >= 30000)) {
            LOGW("app ble pin timeout");
            int ble_close = BLE_SERVICE->BtDisconnect();
            LOGW("ble_close:%d", ble_close);
            UpdateConnected(false);
        }

        CheckFileSize();

        SleepMs(200);
    }
}

bool BleClient::IsConnected(void) {
    return connect_flag_;
}

void BleClient::GatConnectCb(char *addr, gatts_connection_event_t event, int err) {
    LOGW("addr[%s], event[%d], err[%d]", addr, (int)event, err);
    if (event == BT_GAP_CONNECTION) {
        LOGD("gap server Connected: %s", addr);

    } else if (event == BT_GAP_DISCONNECT) {
        SleepMs(100);
        UpdateConnected(false);
        LOGD("gap server Disconnected: %s", addr);

    } else if (event == BT_GATT_CONNECTION) {
        UpdateConnected(true);
        LOGD("gatt server Connected: %s", addr);

    } else if (event == BT_GATT_DISCONNECT) {
        UpdateConnected(false);   // GATT 断开同样复位（与 GATT_CONNECTION→UpdateConnected(true) 对称）
        LOGD("gatt server Disconnected: %s", addr);

    } else {
        LOGD("btmg event unkown.");
    }
}

void BleClient::GatMessageCb(gatts_char_write_req_t *char_write) {
    if (char_write != nullptr && char_write->value_len > 0) {
        RecvData(char_write->value, char_write->value_len);
    }
}

void BleClient::UpdateHeartTimems(uint64_t heartbeat_time_ms) {
    static uint64_t prev = 0;
    if(NowMs() - prev > 5000)
    {
        prev = NowMs();
        LOGD("bt recv heart beat ...... ");
    }
    
    last_heart_ms_ = heartbeat_time_ms;
}

int32_t BleClient::SendData(uint8_t package_type, uint8_t package_cmd, const char *p_data, uint32_t p_data_len) {
    using namespace std::chrono;

    if (!connect_flag_) {
        // LOGE("BleClient::SendData error. connect_flag:%d", connect_flag_);
        return -1; // 未连接，返回错误
    }

    if (p_data == nullptr) {
        // LOGE("Error. BleClient::SendData. p_data_len:%d max_len:%d", p_data_len, MAX_PACK_DATA_LEN);
        // printf("ble_limit cmd[0x%x],[%d]:%s", package_cmd, p_data_len, p_data);
        return -2; // 数据为空，返回错误
    }
    if (package_cmd != 0xFF) {
        LOGD("SendData:cmd[0x%x], len:[%d]:%s", package_cmd, p_data_len, p_data);
    }

    std::vector<LDBleSendPackage> data_vec;
    if (ble_processor_.BuildAllPacket(p_data, p_data_len, package_type, package_cmd, data_vec) == false) {
        LOGE("pack total data failed");
        return -3; // 打包失败，返回错误
    }

    // 异步发送：入队后立即返回，由 SendThreadFunc 在独立线程中调用 BtSendNotify
    // 背压策略：队列满时阻塞等待（最长 5s），保证大数据（地图等）完整性，防止 OOM
    {
        std::unique_lock<std::mutex> lock(send_queue_mutex_);
        for (auto& itor : data_vec) {
            if (send_queue_.size() >= MAX_SEND_QUEUE_SIZE) {
                bool has_space = send_queue_cv_.wait_for(lock, std::chrono::seconds(5), [this]() {
                    return send_queue_.size() < MAX_SEND_QUEUE_SIZE || !send_thread_running_;
                });
                if (!has_space || send_queue_.size() >= MAX_SEND_QUEUE_SIZE) {
                    LOGE("send queue backpressure timeout (size=%zu), drop remaining %zu packets",
                         send_queue_.size(), data_vec.size() - (&itor - data_vec.data()));
                    return -4; // 队列阻塞超时，发送失败
                }
            }
            send_queue_.emplace(itor.data, itor.data + itor.data_len);
        }
    }
    send_queue_cv_.notify_one();

    return 0;
}

void BleClient::SendAckData(uint8_t package_type, uint8_t package_cmd, uint8_t package_index, uint8_t package_total) {
    LDBleHeader pack_header;
    pack_header.pack_type   = package_type;
    pack_header.pack_cmd    = package_cmd;
    pack_header.pack_id     = package_index;
    pack_header.pack_total  = package_total;

    LDBleSendPackage pack_data;
    ble_processor_.BuildPacket(pack_header, nullptr, 0, 0, pack_data);

    // 异步发送：入队后立即返回，由 SendThreadFunc 在独立线程中调用 BtSendNotify
    // ACK 包为小包（仅 header），阻塞等待最长 2s，避免丢 ACK 导致对端重传
    {
        std::unique_lock<std::mutex> lock(send_queue_mutex_);
        if (send_queue_.size() >= MAX_SEND_QUEUE_SIZE) {
            bool has_space = send_queue_cv_.wait_for(lock, std::chrono::seconds(2), [this]() {
                return send_queue_.size() < MAX_SEND_QUEUE_SIZE || !send_thread_running_;
            });
            if (!has_space || send_queue_.size() >= MAX_SEND_QUEUE_SIZE) {
                LOGE("send queue backpressure timeout on ACK (size=%zu), dropping ACK", send_queue_.size());
                return;
            }
        }
        send_queue_.emplace(pack_data.data, pack_data.data + pack_data.data_len);
    }
    send_queue_cv_.notify_one();
}

void BleClient::SendThreadFunc() {
    LOGI("BLE send thread started");
    while (send_thread_running_) {
        std::vector<char> task;
        {
            std::unique_lock<std::mutex> lock(send_queue_mutex_);
            send_queue_cv_.wait_for(lock, std::chrono::milliseconds(100), [this]() {
                return !send_queue_.empty() || !send_thread_running_;
            });
            if (!send_thread_running_ && send_queue_.empty()) {
                break;
            }
            if (send_queue_.empty()) {
                continue;
            }
            task = std::move(send_queue_.front());
            send_queue_.pop();
            // 通知阻塞在背压等待的发送者：队列有空位了
            send_queue_cv_.notify_all();
        }
        BLE_SERVICE->BtSendNotify(0x0010, task.data(), task.size());
    }
    // 退出前清空残留队列
    while (true) {
        std::vector<char> task;
        {
            std::lock_guard<std::mutex> lock(send_queue_mutex_);
            if (send_queue_.empty()) break;
            task = std::move(send_queue_.front());
            send_queue_.pop();
        }
        if (!task.empty()) {
            BLE_SERVICE->BtSendNotify(0x0010, task.data(), task.size());
        }
    }
    LOGI("BLE send thread stopped");
}

void BleClient::RecvThreadFunc() {
    LOGI("BLE recv thread started");
    while (recv_thread_running_) {
        RecvTask task;
        {
            std::unique_lock<std::mutex> lock(recv_queue_mutex_);
            recv_queue_cv_.wait_for(lock, std::chrono::milliseconds(100), [this]() {
                return !recv_queue_.empty() || !recv_thread_running_;
            });
            if (!recv_thread_running_ && recv_queue_.empty()) {
                break;
            }
            if (recv_queue_.empty()) {
                continue;
            }
            task = std::move(recv_queue_.front());
            recv_queue_.pop();
        }

        if (ble_task_ptr_ && !task.data.empty()) {
            ble_task_ptr_->RecvMessageProcessor(task.package_type, task.package_cmd,
                                                task.data.data(), task.data.size());
        }
    }
    // 退出前清空残留接收队列（尽力处理，避免丢失已确认的数据）
    while (true) {
        RecvTask task;
        {
            std::lock_guard<std::mutex> lock(recv_queue_mutex_);
            if (recv_queue_.empty()) break;
            task = std::move(recv_queue_.front());
            recv_queue_.pop();
        }
        if (ble_task_ptr_ && !task.data.empty()) {
            ble_task_ptr_->RecvMessageProcessor(task.package_type, task.package_cmd,
                                                task.data.data(), task.data.size());
        }
    }
    LOGI("BLE recv thread stopped");
}

void BleClient::RecvData(char *p_data, int p_data_len) {
    using namespace std::chrono;
    // auto t_entry = steady_clock::now();  // T1: BLE SDK回调入口

    // return;
    LDBleSubPackage sub_package;
    std::string err_msg;
    if (ble_processor_.ParseData((uint8_t *)p_data, p_data_len, sub_package, err_msg) == false) {
        LOGE("ParseData err:%s", err_msg.c_str());
        return;
    }

    // auto t_parse_done = steady_clock::now();  // T2: 解密+CRC校验完成

    if (sub_package.pack_header.pack_type == PACKAGE_TYPE_ACK_CTL) {
        return;
    }

    // 标记是否为遥控指令（用于RTT测量，遥控指令不发送ACK——BLE链路层已保证可靠传输）
    bool is_remote_ctrl = (sub_package.pack_header.pack_cmd == LdBleByteCmd::LD_BLE_CMD_CTL_REMOTE);

    // 发送ACK包（遥控指令跳过：实时控制不需要应用层ACK，节省1个BLE连接间隔=100ms）
    if (!is_remote_ctrl) {
        SendAckData(PACKAGE_TYPE_ACK_CTL, sub_package.pack_header.pack_cmd, sub_package.pack_header.pack_id, sub_package.pack_header.pack_total);
    }

    // auto t_ack_done = steady_clock::now();  // T3: ACK发送完成

    LDBleTotalPackage recv_total_package;
    {
        std::lock_guard<std::mutex> lock(recv_pack_map_mutex_);
        auto itor = recv_pack_map_.find(sub_package.pack_header.pack_cmd);
        if (itor != recv_pack_map_.end()) {
            recv_total_package = itor->second;
        }

        if (ble_processor_.AllPacketsReceived(recv_total_package, sub_package) == false) {
            recv_pack_map_[sub_package.pack_header.pack_cmd] = recv_total_package;
            LOGD("not finish recv all data, pack_cmd:%02x", sub_package.pack_header.pack_cmd);
            return;
        }

        recv_pack_map_.erase(sub_package.pack_header.pack_cmd);
    }

    // 提取数据
    int max_len = recv_total_package.pack_total * MAX_PACK_DATA_LEN;
    std::vector<char> recv_data;
    recv_data.resize(max_len + 1);

    int buff_len = 0;
    for (auto pack_itor : recv_total_package.data_map) {
        int cur_len = pack_itor.second.data_len;
        memcpy((void *)(recv_data.data() + buff_len), pack_itor.second.data, cur_len);
        buff_len += cur_len;
    }

    // 心跳包处理
    if (recv_total_package.pack_cmd == LdBleByteCmd::LD_BLE_CMD_CHECK_ONLINE_HEARTBEAT) {
        // UpdateHeartTimems(NowMs());
        return;
    }

    if (recv_total_package.pack_cmd == LdBleByteCmd::LD_BLE_CMD_DISTRIBUTION_NETWORK) {
        LOGD("start distribute_net");
        is_distribute_net_ = true;
    }

    std::string str = std::string(recv_data.data(), buff_len);
    LOGD("recv_data:cmd[0x%x],len[%d],data:%s", recv_total_package.pack_cmd, buff_len, str.c_str());

    // 异步分发：将完整包入队，由 RecvThreadFunc 在独立线程中调用 RecvMessageProcessor，
    // 避免业务处理（exec_handle / JSON 解析 / 文件 I/O 等）阻塞 BLE SDK 回调线程
    {
        std::lock_guard<std::mutex> lock(recv_queue_mutex_);
        if (recv_queue_.size() >= MAX_RECV_QUEUE_SIZE) {
            LOGW("recv queue full (%zu/%zu), dropping oldest task", recv_queue_.size(), MAX_RECV_QUEUE_SIZE);
            recv_queue_.pop();
        }
        RecvTask task;
        task.package_type = recv_total_package.pack_type;
        task.package_cmd  = recv_total_package.pack_cmd;
        task.data.assign((uint8_t *)recv_data.data(), (uint8_t *)recv_data.data() + buff_len);
        recv_queue_.emplace(std::move(task));
    }
    recv_queue_cv_.notify_one();

    // auto t_dispatch_done = steady_clock::now();  // T4: 入队完成（业务处理已异步化）

    if (is_distribute_net_ == true) {
        LOGD("distribute_net done");
        is_distribute_net_ = false;
    }

    // 蓝牙遥控RTT测量日志（需要时取消注释即可启用）
    // 注意：dispatch_us 现为入队耗时（业务处理已移至 RecvThreadFunc 异步执行）
    // if (is_remote_ctrl) {
    //     auto parse_us    = (uint64_t)duration_cast<microseconds>(t_parse_done  - t_entry).count();
    //     auto ack_us      = (uint64_t)duration_cast<microseconds>(t_ack_done    - t_parse_done).count();
    //     auto dispatch_us = (uint64_t)duration_cast<microseconds>(t_dispatch_done - t_ack_done).count();
    //     auto total_us    = (uint64_t)duration_cast<microseconds>(t_dispatch_done - t_entry).count();
    //     LOGD("[BLE-RTT] remote_ctrl parse=%lluus ack=%lluus enqueue=%lluus total=%lluus",
    //          (unsigned long long)parse_us, (unsigned long long)ack_us,
    //          (unsigned long long)dispatch_us, (unsigned long long)total_us);
    // }

    return;
}

void BleClient::CreatNewFile() {
    std::vector<std::string> file;
    FileUtils::GetRegFileListWaitoutDots(DEVICE_BLE_LOG_FILE_PATH, file);
    int ble_log_nums = file.size();
    while (ble_log_nums >= MAX_BLE_LOG_NUM) {
        char oldest_file_name[128] = {0};
        FileUtils::GetOldestFile(DEVICE_BLE_LOG_FILE_PATH, oldest_file_name, sizeof(oldest_file_name));
        FileUtils::RemoveFile(oldest_file_name);
        ble_log_nums -= 1;
        LOGD("remove oldest log file %s", oldest_file_name);
    }

    char buffer[64] = {0};
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(buffer, sizeof(buffer), "%04d%02d%02d%02d%02d%02d.cfa",
            t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    log_name_ = buffer;
    log_path_ = std::string(DEVICE_BLE_LOG_FILE_PATH) + buffer;
    
    std::string cmd = "hcidump -w " + log_path_ + " &";
    int ret = system(cmd.c_str());
    LOGI("CreatNewFile: cmd:%s, system() ret:%d", cmd.c_str(), ret);
    
    ble_log_nums += 1;

    LOGD("ble_log_nums:%d, log_name_:%s, log_path_:%s, cmd:%s", ble_log_nums, log_name_.c_str(), log_path_.c_str(), cmd.c_str());

    // hcidump独立进程执行，需要等一会，避免hcidump还没执行完成，system("hciconfig hci0 reset");就执行完了
    SleepMs(200);
    
    // 验证文件是否创建成功
    if (FileUtils::FileExist(log_path_) == false) {
        LOGW("CreatNewFile: file not created after 1s, log_path_:%s", log_path_.c_str());
        // 再等待一段时间，因为hcidump可能需要更多时间
        SleepMs(400);
        if (FileUtils::FileExist(log_path_) == false) {
            LOGE("CreatNewFile: file still not created after 3s, log_path_:%s", log_path_.c_str());
        }
    } else {
        LOGD("CreatNewFile: file created successfully, log_path_:%s", log_path_.c_str());
    }
}

void BleClient::BleLogInit() {
    system("killall hcidump");
    SleepMs(200);

    if (FileUtils::FileDirExists(DEVICE_BLE_LOG_FILE_PATH) == false) {
        if (FileUtils::CreateDir(DEVICE_BLE_LOG_FILE_PATH) == false) {
            LOGE("%s mkdir fail, don`t allow write ble_log", DEVICE_BLE_LOG_FILE_PATH);
            return;
        }
    }
    
    system(BLE_START_CMD);
    SleepMs(200);

    CreatNewFile();
}

void BleClient::CheckFileSize() {
    int size = FileUtils::GetFileSize(log_path_);
    if (size <= MAX_BLE_LOG_SIZE) {
        return;
    }

    system("killall hcidump");
    std::string cmd = "cd " + std::string(DEVICE_BLE_LOG_FILE_PATH) + " && tar -zcvf " + log_name_ + ".zip " + log_name_;
    LOGD("cmd:%s", cmd.c_str());
    system(cmd.c_str());
    cmd.clear();
    cmd = "cd " + std::string(DEVICE_BLE_LOG_FILE_PATH) + " && rm " + log_name_;
    system(cmd.c_str());
    
    CreatNewFile();
}
