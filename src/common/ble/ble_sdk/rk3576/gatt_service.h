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
#include <functional>
#include <mutex>
#include "gatt_abstract.h"

/* AD SERVICE_UUID */
#define AD_SERVICE_UUID16	"1111"
#define AD_SERVICE_UUID32	"00002222"
#define AD_SERVICE_UUID128	"00002222-0000-1000-8000-00805f9b34fb"

#define DEFAULT_SERVICE_UUID    ((char *)"FFF0")
#define DEFAULT_CHAR_UUID1      ((char *)"FFF2")
#define DEFAULT_CHAR_UUID2      ((char *)"FFF1")
#define CCCD_UUID               ((char *)"2902")

typedef std::function<void(char *addr, gatts_connection_event_t event, int err)>    BTConnectionCallBack;
typedef std::function<void(gatts_add_svc_msg_t *p_data)>                            BTAddSvcMsgCallback;
typedef std::function<void(gatts_add_char_msg_t *p_data)>                           BTAddCharMsgCallback;
typedef std::function<void(gatts_add_desc_msg_t *p_data)>                           BTAddDescMsgCallback;
typedef std::function<void(gatts_char_read_req_t *char_read)>                       BTReadMsgCallback;
typedef std::function<void(gatts_char_write_req_t *char_write)>                     BTWriteMsgCallback;
typedef std::function<void(gatts_desc_read_req_t *desc_read)>                       BTDescReadReqCallback;
typedef std::function<void(gatts_desc_write_req_t *desc_write)>                     BTDescWriteReqCallback;
typedef std::function<void(gatts_send_indication_t *send_ind)>                      BTSendIndicationCallback;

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
     * @brief 构造一个新的 bt gatt 服务器注册
     */
    void RegisterBtServer();

    /**
     * @brief 设置广播参数
     */
    void SetAdvParam(void);

    /**
     * @brief 设置广播携带的数据内容 蓝牙名称 + UUID
     * @param ble_name_ 
     * @param uuid 
     */
    int SetAdvData(const char *ble_name_, uint16_t uuid);

    /**
     * @brief 设置扫描期间响应数据
     * @param rspdata 
     * @param type 
     */
    int SetScanRsp(const char *rspdata, const uint8_t type);

    /**
     * @brief 通知 需要回复
     * @param attr_handle 
     * @param data 
     * @param len 
     * @return int 
     */
    int BtSendIndication(int attr_handle, char *data, int len);

    /**
     * @brief 通知 无需回复
     * @param attr_handle 
     * @param data 
     * @param len 
     * @return int 
     */
    int BtSendNotify(int attr_handle, char *data, int len) override;

    /**
     * @brief Server回复Client写请求
     * @param char_write 
     */
    void SendWriteResponse(gatts_char_write_req_t *char_write);

    /**
     * @brief 注册GATT蓝牙连接事件相关回调函数
     * @param callback 
     */
    void RegisterBtConnectionCallback(BTConnectionCallBack callback) override;

    /**
     * @brief 注册添加GATT服务回调函数
     * @param callback 
     */
    void RegisterBTAddSvcMsgCallback(BTAddSvcMsgCallback callback);

    /**
     * @brief 注册添加GATT特征回调函数
     * @param callback 
     */
    void RegisterBTAddCharMsgCallback(BTAddCharMsgCallback callback);

    /**
     * @brief 注册添加GATT描述符回调函数
     * @param callback 
     */
    void RegisterBTAddDescMsgCallback(BTAddDescMsgCallback callback);

    /**
     * @brief 注册远程设备读取特征数据回调函数
     * @param callback 
     */
    void RegisterBTReadMsgCallback(BTReadMsgCallback callback);

    /**
     * @brief 注册远程设备写入特征数据回调函数
     * @param callback 
     */
    void RegisterBTWriteMsgCallback(BTWriteMsgCallback callback) override;

    /**
     * @brief 注册远程设备读取描述符数据回调函数
     * @param callback 
     */
    void RegisterBTDescReadReqCallback(BTDescReadReqCallback callback);

    /**
     * @brief 注册远程设备写入描述符数据回调函数
     * @param callback 
     */
    void RegisterBTDescWriteReqCallback(BTDescWriteReqCallback callback);

    /**
     * @brief 注册发送GATT通知回调函数
     * @param callback 
     */
    void RegisterBTSendIndicationCallback(BTSendIndicationCallback callback);

    /**
     * @brief 蓝牙连接事件相关回调函数
     * @param addr 
     * @param event 
     * @param err 
     */
    static void BtConnectionCb(char *addr, gatts_connection_event_t event, int err);

    /**
     * @brief GATT服务回调函数
     */
    static void BtAddSvcMsgCb(gatts_add_svc_msg_t *p_data);

    /**
     * @brief 添加GATT特征回调函数
     */
    static void BtAddCharMsgCb(gatts_add_char_msg_t *p_data);

    /**
     * @brief 添加GATT描述符回调函数
     */
    static void BtAddDescMsgCb(gatts_add_desc_msg_t *p_data);

    /**
     * @brief 远程设备读取特征数据回调函数
     */
    static void BtReadMsgCb(gatts_char_read_req_t *char_read);

    /**
     * @brief 远程设备写入特征数据回调函数
     * @param char_write 
     */
    static void BtWriteRequestCb(gatts_char_write_req_t *char_write);

    /**
     * @brief 远程设备读取描述符数据回调函数
     */
    static void BtDescReadReqCb(gatts_desc_read_req_t *desc_read);

    /**
     * @brief 远程设备写入描述符数据回调函数
     */
    static void BtDescWriteReqCb(gatts_desc_write_req_t *desc_write);

    /**
     * @brief 发送GATT通知回调函数
     */
    static void BtSendIndicationCb(gatts_send_indication_t *send_ind);

private:
    GattServer();

    static void DefaultBtConnectionCb(char *addr, gatts_connection_event_t event, int err);

    static void DefaultBtAddSvcMsgCb(gatts_add_svc_msg_t *p_data);

    static void DefaultBtAddCharMsgCb(gatts_add_char_msg_t *p_data);

    static void DefaultBtAddDescMsgCb(gatts_add_desc_msg_t *p_data);

    static void DefaultBtReadMsgCb(gatts_char_read_req_t *char_read);

    static void DefaultBtWriteRequestCb(gatts_char_write_req_t *char_write);

    static void DefaultBtDescReadReqCb(gatts_desc_read_req_t *desc_read);

    static void DefaultBtDescWriteReqCb(gatts_desc_write_req_t *desc_write);

    static void DefaultBtSendIndicationCb(gatts_send_indication_t *send_ind);

private:
    static GattServer   *instance_;
    static std::mutex instance_mutex_;
    static uint16_t service_handle;
    btmg_callback_t *bt_callback = nullptr;
    BTConnectionCallBack    bt_connection_callback_;
    BTAddSvcMsgCallback     bt_gatts_add_service_callback_;
    BTAddCharMsgCallback    bt_gatts_add_char_callback_;
    BTAddDescMsgCallback    bt_gatts_add_desc_callback_;
    BTReadMsgCallback       bt_gatts_char_read_req_callback_;
    BTWriteMsgCallback      bt_gatts_char_write_req_callback_;
    BTDescReadReqCallback   bt_gatts_desc_read_req_callback_;
    BTDescWriteReqCallback  bt_gatts_desc_write_req_callback_;
    BTSendIndicationCallback   bt_gatts_send_indication_callback_;

    char ble_name_[32]           = {0};
    char broadcast_info_[64]     = {0};

    RkBtContent bt_content_;
    static void BtTestBleRecvDataCallback(const char *uuid, char *data, int *len, RK_BLE_GATT_STATE state);
    static void BtTestStateCb(RkBtRemoteDev *rdev, RK_BT_STATE state);
    static void AuthFunc(uint8_t *confirm, uint32_t *code);
    #define BT_CONF_DIR "/data/main.conf"
    int CreateBtConf(struct bt_conf *conf);
};
