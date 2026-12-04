/**
 * @file ble_client.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 蓝牙通信模块
 * @version 0.1
 * @date 2024-08-08
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */

#pragma once

#include "ld_ble_protocol.h"
#include "event_bus.h"
#include "model_ble.h"
#include "ble_service.h"
#include "ble_task.h"
#include "ble_package_processor.h"
#include "ble_crypto_aes128.h"
#include "ble_crypto_null.h"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <map>
#include <memory>
#include <vector>

#define DEVICE_BLE_LOG_FILE_PATH   "/mnt/UDISK/mp_data/ble_logs/"
#define MAX_BLE_LOG_SIZE            (30 * 1024 * 1024)
#define MAX_BLE_LOG_NUM             (5)

class BleClient : public ModelBle {
public:

    BleClient();
    virtual ~BleClient();

    /**
     * @brief 初始化
     */
    virtual void OnInit() override;

    /**
     * @brief 启动蓝牙服务
     */
    virtual void Start() override;

    /**
     * @brief 停止蓝牙服务
     */
    virtual void Stop() override;

    /**
     * @brief 提供外部接口，发送蓝牙数据
     * @param cmd 
     * @param path 
     * @param len 
     */
    virtual void PubData(uint8_t cmd, const char* data, uint32_t len) override;
    
private:
    /**
     * @brief 更新连接状态
     * 
     * @param connect_flag 
     */
    void UpdateConnected(bool connect_flag);

    /**
     * @brief 发送数据 蓝牙协议封装 数据加密
     * @param p_data 
     * @param p_data_len 
     * @return int32_t 
     */
    int32_t SendData(uint8_t package_type, uint8_t package_cmd, const char *p_data, uint32_t p_data_len);

    /**
     * @brief 接收数据 蓝牙协议解析 数据解密
     * @param buf 
     * @param len 
     */
    void RecvData(char* p_data, int p_data_len);

    /**
     * @brief 发送ACK包
     * @param package_type 
     * @param package_cmd 
     * @param package_index 
     * @param package_total 
     */
    void SendAckData(uint8_t package_type, uint8_t package_cmd, uint8_t package_index, uint8_t package_total);

    bool IsConnected();
    
private:
    void WorkThread(void);

    void GatConnectCb(char *addr, gatts_connection_event_t event, int err);
    void GatMessageCb(gatts_char_write_req_t *char_write);

    /**
     * @brief 更新心跳包时间戳
     * @param heartbeat_time_ms 
     */
    void UpdateHeartTimems(uint64_t heartbeat_time_ms);

    /**
     * @brief 蓝牙日志相关
     * 
     */
    void BleLogInit();
    void CreatNewFile();
    void CheckFileSize();

    /**
     * @brief 异步发送线程：从队列取包，调用 BtSendNotify，避免 rk_ble_send_notify 阻塞 SDK 回调线程
     */
    void SendThreadFunc();

    /**
     * @brief 异步接收处理线程：从接收队列取完整包，调用 RecvMessageProcessor，
     *        避免业务处理（exec_handle）阻塞 BLE SDK 回调线程导致后续数据无法接收
     */
    void RecvThreadFunc();

private:
    // EventBus  evb;
    std::shared_ptr<BleTask> ble_task_ptr_  {nullptr};

    bool broadcast_success_     = false;        // 广播成功标志位
    bool connect_flag_          = false;        // 连接蓝牙标志位
    bool pin_check_flag_        = false;        // pin码校验标志位
    bool bt_connecting_displayed_ = false;      // 已报 EV_BT_CONNECTING（连接中灯显）且尚未消化的标志
    bool is_distribute_net_     = false;        // 配网状态
    uint64_t last_heart_ms_     = 0;            // 蓝牙心跳包时间
    uint64_t connected_time_ms  = 0;            // 蓝牙连接成功时间（未成功解锁pin码）

    bool thread_flag_           = false;
    std::thread ble_thread_;

    // 双栈 processor：同时持有 AES / Null 两个 crypto，运行期按首包探测锁定本连接数据模式；
    // 默认发送模式由 BLE_DISABLE_APP_ENCRYPT 决定（见 BlePackageProcessor::kDefaultMode）。
    BlePackageProcessor ble_processor_;
    std::map<uint8_t,LDBleTotalPackage> recv_pack_map_;     // 蓝牙协议数据包
    std::mutex recv_pack_map_mutex_;                         // 保护 recv_pack_map_ 的互斥锁

    std::string log_name_ = "";             // 蓝牙日志名
    std::string log_path_ = "";             // 蓝牙日志路径

    // 异步发送线程：将 rk_ble_send_notify() 从 SDK 回调线程剥离到独立线程
    // 避免同步阻塞（每次 notify ~100ms）拖慢接收路径
    std::queue<std::vector<char>> send_queue_;
    std::mutex send_queue_mutex_;
    std::condition_variable send_queue_cv_;
    std::thread send_thread_;
    std::atomic<bool> send_thread_running_{false};

    // 异步接收处理线程：将 RecvMessageProcessor() 从 SDK 回调线程剥离到独立线程
    // 避免业务处理（exec_handle / JSON 解析 / 文件 I/O 等）阻塞 BLE 数据接收
    struct RecvTask {
        uint8_t package_type;
        uint8_t package_cmd;
        std::vector<uint8_t> data;
    };
    std::queue<RecvTask> recv_queue_;
    std::mutex recv_queue_mutex_;
    std::condition_variable recv_queue_cv_;
    std::thread recv_thread_;
    std::atomic<bool> recv_thread_running_{false};

    // 发送队列容量上限：防止 rk_ble_send_notify 阻塞时队列无限增长导致 OOM
    // 每个包最大 MAX_PACK_LEN=156 字节，256 个包 ≈ 40KB，可容忍约 25 秒的发送延迟（100ms/包）
    static constexpr size_t MAX_SEND_QUEUE_SIZE = 256;
    static constexpr size_t MAX_RECV_QUEUE_SIZE = 128;  // 接收队列容量上限，防止生产者快于消费者时内存膨胀
};