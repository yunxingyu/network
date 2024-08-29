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
#include "gatt_service.h"
#include "ble_task.h"
#include <functional>
#include <string>
#include <thread>
#include <map>

enum class BleStatus {
    BS_UNCONNECT,           // 蓝牙未连接
    BS_PIN_CHECKING,        // 蓝牙pin码认证中
    BS_CONNECTED            // 蓝牙已连接
};

typedef std::function<BleStatus()> BleStatusProcssFunction;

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
     * @brief 
     * @param cmd 
     * @param path 
     * @param len 
     */
    virtual void PubData(uint8_t cmd, const char* data, uint32_t len) override;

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

    bool IsConnected();

    void UpdateConnected(bool connect_flag);

private:
    BleStatus BsUnconnect();
    BleStatus BsPinChecking();
    BleStatus BsConnected();
    void WorkThread(void);

    void GatConnectCb(char *addr, gatts_connection_event_t event, int err);
    void GatMessageCb(gatts_char_write_req_t *char_write);

    /**
     * @brief 更新心跳包时间戳
     * @param heartbeat_time_ms 
     */
    void UpdateHeartTimems(uint64_t heartbeat_time_ms);

private:
    // EventBus  evb;
    std::shared_ptr<BleTask> ble_task_ptr_  {nullptr};

    BleStatus ble_status_       = BleStatus::BS_UNCONNECT;
    BleStatus ble_new_status_   = BleStatus::BS_UNCONNECT;
    bool ble_status_changed_    = false;
    uint8_t loop_interval_      = 50;
    std::map<BleStatus, BleStatusProcssFunction> ble_process_map_;

    bool connect_flag_          = false;        // 连接蓝牙标志位
    bool pin_check_flag_        = false;        // pin码校验标志位
    uint64_t last_heart_ms_     = 0;            // 蓝牙心跳包时间
    uint64_t connected_time_ms  = 0;            // 蓝牙连接成功时间（未成功解锁pin码）

    bool thread_flag_           = false;
    std::thread ble_thread_;

    char *send_buf_             = nullptr;      // 发送缓冲区指针
    char *recv_buf_             = nullptr;      // 接收缓冲区指针
    int cur_recv_index_         = 0;            // 接收缓冲区当前位置指针
};