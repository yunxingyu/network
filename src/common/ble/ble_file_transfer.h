/**
 * @file ble_file_transfer.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 蓝牙传文件
 * @version 0.1
 * @date 2025-07-04
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#pragma once

#include "ble_client.h"
#include "ld_ble_protocol.h"
#include <thread>
#include <mutex>
#include "remote_map_manager.h"

#pragma pack(push, 1)

#define BLE_FILE_PROTOCOL_VERSION   1   // 蓝牙传文件协议头

typedef enum {
    FILE_TYPE_MAP = 0,          // 地图
    FILE_TYPE_ECEL_BRIDGE = 1,  // 电子桥
    FILE_TYPE_AREA = 2,         // 区域
    FILE_TYPE_PLAN = 3,         // 预约勿扰计划
    FILE_TYPE_BACKUP = 4,       // 备份地图
    FILE_TYPE_RTK = 5,          // RTK星图数据文件

    FILE_TYPE_NULL = 255,       // 无用
} LdBleFileType;

typedef struct {
    uint8_t header_len;     // 头部长度 sizeof(LdBleFileProtocolHead)
    uint8_t version;        // 协议版本号
    uint8_t type;           // 文件类型
    uint16_t pack_index;    // 包序号
    uint16_t total_pack;    // 总包数
    uint16_t file_id;       // 文件id，每次传输唯一，时间戳生成并通过哈希算法计算
} LdBleFileProtocolHead;

#pragma pack(pop)

#define BLE_FILE_TRANSFER BleFileTransfer::GetInstance()

class BleFileTransfer {
public:
    BleFileTransfer(const BleFileTransfer &p_BleFileTransfer) = delete;
    BleFileTransfer &operator=(const BleFileTransfer &p_BleFileTransfer) = delete;
    ~BleFileTransfer();
    static BleFileTransfer *GetInstance();

    void StartSendMapFile();
    void StopSendMapFile();
    void StartSendBridgeFile();
    void StopSendBridgeFile();
    void StartSendAreaFile();
    void StopSendAreaFile();
    void StartSendPlanFile();
    void StopSendPlanFile();
    void StartSendBackupFile();
    void StopSendBackupFile();
    void StartSendRtkFile();
    void StopSendRtkFile();

    /**
     * @brief 文件子包处理
     * 
     * @param cmd_data 
     * @param cmd_len 
     */
    void ReqSendFileHandle(const std::string &cmd_data, int cmd_len);

private:
    BleFileTransfer(/* args */);

    /**
     * @brief 发送地图文件线程
     * 
     */
    void SendMapFileThread(void);

    /**
     * @brief 发送电子桥文件线程
     * 
     */
    void SendBridgeFileThread(void);

    /**
     * @brief 发送区域文件线程
     * 
     */
    void SendAreaFileThread(void);

    /**
     * @brief 发送预约勿扰计划文件线程
     * 
     */
    void SendPlanFileThread(void);

    /**
     * @brief 发送备份地图文件线程
     * 
     */
    void SendBackupFileThread(void);

    /**
     * @brief 发送RTK星图数据文件线程
     * 
     */
    void SendRtkFileThread(void);

    /**
     * @brief 地图子包处理
     * 
     * @param cmd_data 
     * @param cmd_len 
     */
    void SendMapSubFile(const std::string &cmd_data, int cmd_len);

    /**
     * @brief 电子桥子包处理
     * 
     * @param cmd_data 
     * @param cmd_len 
     */
    void SendBridgeSubFile(const std::string &cmd_data, int cmd_len);

    /**
     * @brief 区域子包处理
     * 
     * @param cmd_data 
     * @param cmd_len 
     */
    void SendAreaSubFile(const std::string &cmd_data, int cmd_len);

    /**
     * @brief 预约勿扰计划子包处理
     * 
     * @param cmd_data 
     * @param cmd_len 
     */
    void SendPlanSubFile(const std::string &cmd_data, int cmd_len);

    /**
     * @brief 备份地图子包处理
     * 
     * @param cmd_data 
     * @param cmd_len 
     */
    void SendBackupSubFile(const std::string &cmd_data, int cmd_len);

    /**
     * @brief RTK星图数据文件子包处理
     * 
     * @param cmd_data 
     * @param cmd_len 
     */
    void SendRtkSubFile(const std::string &cmd_data, int cmd_len);

public:
    static BleFileTransfer *instance_;
    static std::mutex instance_mutex_;
    std::mutex ble_mutex_;

    std::thread send_map_thread_;
    std::thread send_bridge_thread_;
    std::thread send_area_thread_;
    std::thread send_plan_thread_;
    std::thread send_backup_thread_;
    std::thread send_rtk_thread_;
    bool map_thread_flag_                   {false};
    bool bridge_thread_flag_                {false};
    bool area_thread_flag_                  {false};
    bool plan_thread_flag_                  {false};
    bool backup_thread_flag_                {false};
    bool rtk_thread_flag_                   {false};
};
