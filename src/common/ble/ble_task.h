#pragma once

/**
 * @file ble_task.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 蓝牙业务处理类
 * @version 0.1
 * @date 2024-08-13
 * @copyright Copyright (c) 2024
 * 
 */

#include "ld_ble_protocol.h"
#include "protocol_covert.h"
#include "event_bus.h"
#include <nlohmann/json.hpp>
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "ld_log.h"
#include <iostream>
#include <functional>
#include <string>
#include <thread>
#include <map>

typedef std::function<int32_t(uint8_t package_type, uint8_t package_cmd, char *p_data, int p_data_len)>    BleSendDataCallBack;
typedef std::function<void(uint64_t heartbeat_time_ms)> BleUpdateHeartTimeCallBack;

class BleTask {

public:
    BleTask();
    ~BleTask();

    /**
     * @brief 注册蓝牙消息发送回调函数
     * @param cb 
     */
    void RegisterSendDataCallback(BleSendDataCallBack cb);

    /**
     * @brief 注册更新心跳包时间回调函数
     * @param cb 
     */
    void RegisterUpdateHeartTimeCallback(BleUpdateHeartTimeCallBack cb);

    void RegisterCtrlResultCallback(std::function<void(uint8_t, int)> cb);
    /**
     * @brief 蓝牙消息处理回调函数
     * @param package_type 
     * @param byte_cmd 
     * @param recv_buf 
     * @param buf_len 
     */
    void RecvMessageProcessor(uint8_t package_type, uint8_t byte_cmd, uint8_t *recv_buf, uint16_t buf_len);

private:
    /**
     * @brief 上报指令处理结果
     * @param package_type 
     * @param package_cmd 
     * @param code 
     */
    void ReportCommandResult(uint8_t package_type, uint8_t package_cmd, int code);

    /**
     * @brief 设备状态更新回调函数
     * @param root_json 
     */
    void UpdateStatus(nlohmann::json& root_json);

    /**
     * @brief 后台要求机器绑定时做证书校验
     */
    void SendCert();
private:

    std::function<void(uint8_t, int)> ble_ctrl_rst_cb_; //结果回调函数
    BleSendDataCallBack send_data_cb_;  // 发送消息回调函数
    BleUpdateHeartTimeCallBack update_heart_time_cb_;   // 更新蓝牙心跳包时间戳回调函数
    std::shared_ptr<Protocol::ProtocolCovert> protocol_covert_ptr_  {nullptr};  // 协议转换
};

#define BLE_TASK BleTask::GetInstance()
