#pragma once

/**
 * @file gatt_abstract.h
 * @author Young.Yang (yangxiaotao@ldrobot.com)
 * @brief 蓝牙服务抽象类
 * @version 1.0
 * @date 2026-01-29
 * @copyright Copyright (c) 2026
 * 
 */
#include <functional>
#include <memory>
#include "ble_service.h"

#define LD_BLE_LOG              "/mnt/UDISK/mp_data/ble_logs/btmg.log"
#define BLE_START_CMD           "/etc/bluetooth/bt_init.sh ble_start"
#define BLE_STOP_CMD            "/etc/bluetooth/bt_init.sh stop"
#define MACHINE_INFO_PATH       "/oem/bin/sys_data/factory/machine_info.json"
typedef std::function<void(char *addr, gatts_connection_event_t event, int err)>    BTConnectionCallBack;
typedef std::function<void(gatts_char_write_req_t *char_write)>                     BTWriteMsgCallback;
class GattAbstract {
public:
    // 纯虚函数 => 抽象类，禁止实例化
    /**
     * @brief 底层蓝牙模块初始化
     * @param ble_name_chr 蓝牙名字
     * @param ble_broadcast 蓝牙广播内容
     */
    virtual void Init(char *ble_name_chr = nullptr , char *ble_broadcast = nullptr) = 0;

    /**
     * @brief 注册GATT蓝牙连接事件相关回调函数
     * @param callback 
     */
    virtual void RegisterBtConnectionCallback(BTConnectionCallBack callback) = 0;

    /**
     * @brief 注册远程设备写入特征数据回调函数
     * @param callback 
     */
    virtual void RegisterBTWriteMsgCallback(BTWriteMsgCallback callback) = 0;

    /**
     * @brief 关闭蓝牙服务
     */
    virtual void Stop() = 0;

    /**
     * @brief 打开蓝牙广播
     * @return true 成功
     * @return false 失败
     */
    virtual bool BroadCast() = 0;

    /**
     * @brief 通知 无需回复
     * @param attr_handle 
     * @param data 
     * @param len 
     * @return int 
     */
    virtual int BtSendNotify(int attr_handle, char *data, int len) = 0;

    /**
     * @brief 蓝牙断连
     * @param attr_handle 
     * @param data 
     * @param len 
     * @return int 
     */
    virtual int BtDisconnect(void) = 0;

    // 虚析构：保证 delete 基类指针时能正确释放派生对象
    virtual ~GattAbstract() = default;

protected:
    GattAbstract() = default; // 只允许派生类构造
}; 