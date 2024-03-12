/**
 * @file ble_client.h
 * @author gyf (you@domain.com)
 * @brief 
 * @version 0.1
 * @date 2023-04-16
 * @copyright Copyright (c) {2021} 深圳乐动机器人版权所有
 */

#include "data_protocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include "bluetooth/bluetooth.h"
#include "bluetooth/hci.h"
#include "bluetooth/hci_lib.h"
#include <stdint.h>
#include <functional>
#include <string>
#include <thread>
#include <mutex>
using namespace std;
// DECLARE_ENUM(BleServiceEvent, "",
//              ble_service_unknown = 0,
//              ble_service_enable_daemon,
//              ble_service_disable_daemon,
//              ble_service_set_params,
//              ble_service_get_params,
//              ble_service_set_role,
//              ble_service_get_role,
//              ble_service_set_name,
//              ble_service_get_name,
//              ble_service_get_mac,
//              ble_service_set_pswd,
//              ble_service_get_pswd,
//              ble_service_set_cmode,
//              ble_service_get_cmode,
//              ble_service_get_state,
//              ble_service_get_rssi,
//              ble_service_get_addr,
//              ble_service_send_data,
//              ble_service_exit,
// )

#define BLE_CLIENT BleClient::GetInstance()
class BleClient{
public:
    BleClient();
    ~ BleClient();
    static BleClient *GetInstance();

    /**
     * @brief 初始化事件主题和主题处理函数的关联容器
     */
    void InitEventMap();

    /**
     * @brief 事件处理函数
     * @param topic_param 
     * @param event_id 
     * @param params 
     */
    //void EventHandler(const std::string topic_param, const std::string &event_id, const Json::Value &params);

    /**
     * @brief TPC_BLE_SERVICE 主题的处理函数
     * @param topic_param 
     * @param event_id 
     * @param params 
     */
    //void BleServiceTopicHandler(const std::string topic_param, const std::string &event_id, const Json::Value &params);

    /**
     * @brief Get the Mac object
     * @param 获取蓝牙MAC地址 
     * @return true 
     * @return false 
     */
   // bool GetMac(std::string &mac);
 
    /**
     * @brief 打开设备，使能后台驱动：dbus-daemon和bluetoothd，只有使能这两个的情况下，才能开启蓝牙服务
     * @return int32_t 0代表成功，其他都是失败
     */
    int32_t Open();

    /**
     * @brief 关闭后台服务：dbus-daemon和bluetoothd
     * @return int32_t 0代表成功，其他都是失败
     */
    int32_t Close();

    /**
     * @brief 初始化蓝牙参数
     * @return true 
     * @return false 
     */
    bool Init();

    /**
     * @brief 启动蓝牙服务
     * @return true 
     * @return false 
     */
    bool Start();

    /**
     * @brief 停止蓝牙服务
     * @return true 
     * @return false 
     */
    bool Stop();

    /**
     * @brief 接收数据：此处为协议栈回调的接收函数。应用层可以在此处增加逻辑处理
     * @param buf 
     * @param len 
     */
    void RecvData(const uint8_t* buf, int len);

    /**
     * @brief 发送数据
     * @param p_data 
     * @param p_data_len 
     * @return int32_t 
     */
    int32_t SendData(const uint8_t *p_data, uint16_t p_data_len);
    /**
     * @brief 发送绑定成功与否给app
     * @param num 
     * @param sn 
     * @return char* 
     */
    void SendConnectSrting(uint32_t num,const char* sn);
private:
    // 蓝牙后台驱动使能标记
    bool daemon_driver_enable_ = false;
    // 从模式线程启动标记
    bool slave_thread_flag_ = false;
    std::thread gLoopThread_;
    //资源锁，用于保护事件处理线程和Loop线程之间会相互使用的某些资源
    std::mutex loop_mutex_;    
    std::string task_manager_run_mode_;

   // std::unordered_map<std::string, std::function<void(BleClient *, const std::string, const std::string &)>> event_map_;
};