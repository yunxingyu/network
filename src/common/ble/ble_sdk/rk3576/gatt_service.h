#pragma once

/**
 * @file gatt_service.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 蓝牙底层通讯类
 * @version 1.0
 * @date 2024-08-12
 * @copyright Copyright (c) 2024
 * 
 */

#include <RkBtBase.h>
#include <RkBtSink.h>
#include <RkBtSource.h>
#include <RkBle.h>
#include <RkBleClient.h>
#include <cstdint>
#include <functional>
#include <mutex>
#include "gatt_abstract.h"

/* AD SERVICE_UUID */
#define AD_SERVICE_UUID16   "1111"
#define AD_SERVICE_UUID32	"00002222"
#define AD_SERVICE_UUID128	"00002222-0000-1000-8000-00805f9b34fb"

#define DEFAULT_SERVICE_UUID    ((char *)"FFF0")
#define DEFAULT_CHAR_UUID1      ((char *)"FFF2")
#define DEFAULT_CHAR_UUID2      ((char *)"FFF1")
#define CCCD_UUID               ((char *)"2902")

#define LD_NET_CFG_BLUEZ_SERVICE_UUID       ((char *)"0000FFF0-0000-1000-8000-00805f9b34fb")
#define LD_NET_CFG_NOTIFY_CHARACTERISTIC    ((char *)"0000FFF1-0000-1000-8000-00805f9b34fb")
#define LD_NET_CFG_WRITE_UUID               ((char *)"0000FFF2-0000-1000-8000-00805f9b34fb")
#define LD_NET_CFG_N0TIFY_DESCRIPTOR        ((char *)"00002902-0000-1000-8000-00805f9b34fb")

typedef std::function<void(char *addr, gatts_connection_event_t event, int err)>    BTConnectionCallBack;
typedef std::function<void(gatts_char_write_req_t *char_write)>                     BTWriteMsgCallback;

class GattServer : GattAbstract {
public:
    GattServer(const GattServer &GattServer) = delete;
    GattServer &operator=(const GattServer &GattServer) = delete;

    ~GattServer();
    static GattServer *GetInstance();

    /**
     * @brief 底层蓝牙模块初始化
     * @param ble_name_chr 蓝牙名字
     * @param ble_broadcast 蓝牙广播内容
     */
    void Init(char *ble_name_chr = nullptr, char *ble_broadcast = nullptr) override;

    /**
     * @brief 关闭蓝牙服务
     */
    void Stop() override;

    /**
     * @brief 打开蓝牙广播
     * @return true 成功
     * @return false 失败
     */
    bool BroadCast() override;

    /**
     * @brief 通知 无需回复
     * @param attr_handle 
     * @param data 
     * @param len 
     * @return int 
     */
    int BtSendNotify(int attr_handle, char *data, int len) override;

    /**
     * @brief 获取当前协商到的 ATT MTU（实际可用 notify 负载上限）
     * @return uint16_t 0 表示未协商/未上报；>0 为有效值
     */
    static uint16_t GetAttMtu(void);

    /**
     * @brief 注册GATT蓝牙连接事件相关回调函数
     * @param callback 
     */
    void RegisterBtConnectionCallback(BTConnectionCallBack callback) override;

    /**
     * @brief 注册远程设备写入特征数据回调函数
     * @param callback 
     */
    void RegisterBTWriteMsgCallback(BTWriteMsgCallback callback) override;

    /**
     * @brief 蓝牙断连
     * @param attr_handle 
     * @param data 
     * @param len 
     * @return int 
     */
    int BtDisconnect(void) override;

private:
    GattServer();

private:
    static GattServer   *instance_;
    static std::mutex instance_mutex_;

    char ble_name_[32]           = {0};
    char broadcast_info_[64]     = {0};
    static BTConnectionCallBack    bt_connection_callback_;
    static BTWriteMsgCallback      bt_gatts_char_write_req_callback_;

    // 单连接限制：只允许一台手机建立 BLE 连接
    static void HandleBleConnectedEvent(RkBtRemoteDev *rdev);
    static void HandleBleDisconnectedEvent(RkBtRemoteDev *rdev);
    // BLE 控制线程：把 rk 蓝牙 SDK 的阻塞调用（停/开广播、按地址断连）从蓝牙回调线程移出并串行执行，
    // 避免回调线程阻塞以及并发调用 SDK 造成的竞态/卡死
    static void BleCtrlLoop();
    static void BleCtrlPost(std::function<void()> task);
    static int BleCtrlCallSync(std::function<int()> task);

    static RkBtContent bt_content_;
    static void BtTestBleRecvDataCallback(const char *uuid, char *data, int *len, RK_BLE_GATT_STATE state);
    static void BtTestStateCb(RkBtRemoteDev *rdev, RK_BT_STATE state);
    static void AuthFunc(uint8_t *confirm, uint32_t *code);
    static bool BtRegisterVendorCallback(bool);
    static bool BtStartBluetoothd(void);
    static bool BtDeinitVendor(void);
    #define BT_CONF_DIR "/data/main.conf"
    int CreateBtConf(struct bt_conf *conf);
};
