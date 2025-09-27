/**
 * @file network_config.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 网络配置
 * @version 0.1
 * @date 2024-12-26
 * 
 * @copyright Copyright (c) 2024
 * 
 */

#pragma once

#include "file_utils.h"
#include "ld_log.h"
//#include "event_bus.h"
//#include "shm_cfg.h"
#include "default_config.h"
//#include "aws_iot.h"
//#include "base_component.h"
//#include "record_handler.h"
#include "LD4GModuleManager.h"
#include "system_resource_info.h"
#include <thread>
#include <mutex>
#include <atomic>

typedef enum {
    DISTRIBUT_NET_IDLE              = 0,    // 空闲
    DISTRIBUT_NET_SUCCESS           = 1,    // 配网成功
    DISTRIBUT_NET_INVALID_FIELD     = 2,    // 无效字段
    DISTRIBUT_NET_CONFIG_TIMEOT     = 3,    // 配网超时失败
    DISTRIBUT_NET_HTTP_FAIL         = 4,    // 后台请求错误
    DISTRIBUT_NET_ROUTE_ERROR       = 5,    // 账户密码错误
    DISTRIBUT_NET_WIFI_CONFIG_OK    = 6,    // 连接路由成功
    DISTRIBUT_NET_CONNECT_IOT_FAIL  = 7,    // 连接iot失败
    DISTRIBUT_NET_NOT_ALLOWED_OTA   = 8,    // ota中途不允许配网
} DISTRIBUT_NET_RESULT;

typedef enum {
    WM_NULL     = 0,    // 无效
    WM_STA      = 1,    // STA
    WM_AP       = 2,    // AP
    WM_STA_POOR = 3,    // 弱网
} WLAN0_MODE;

typedef enum {
    UM_NULL     = 0,    // 无效
    UM_4G       = 1,    // 4G
} USB0_MODE;

typedef enum {
    CNM_NULL    = 0,    // 无效
    CNM_STA     = 1,    // STA
    CNM_4G      = 2,    // 4G
    CNM_AP      = 3,    // AP
} NET_MODE;

#define SETUP_4G_CMD    "/oem/bin/4g_setup.sh &"


class BaseIot
{
    public:
    BaseIot(){}
    std::string GetSn(){return "";}
    void Start(){}
    void Stop(){}
};

class NetworkConfig {
public:
    NetworkConfig(const NetworkConfig &network_config) = delete;
    NetworkConfig &operator=(const NetworkConfig &network_config) = delete;
    ~NetworkConfig();
    static NetworkConfig *Instance();
    void StartMonitor(){Init();} // TODO. ss
    void Init(/*BaseIot *iot = nullptr*/);
    void ResetNetConfig(){} // TODO. 
    void OnInit(){} // TODO. ss
    
    /**
     * @brief 提供给外部的配网接口
     * @param ssid 
     * @param pwd 
     * @return int 
     */
    int DistributionNet(const std::string& ssid, const std::string& pwd);

    /**
     * @brief Get the Sta Ssid object
     * 
     * @return std::string 
     */
    std::string GetStaSsid() { return net_sta_ssid_; }

    /**
     * @brief Get the Net Mode object
     * 
     * @return NET_MODE 
     */
    inline NET_MODE GetNetMode() { return static_cast<NET_MODE>(cur_net_model_.load()); }

    // 返回配网标志。主要是为了连上iot后发送配网成功。
    bool GetDistributionFlag(){return is_distributing_Flag_;}
    void CleanDistributionFlag() {is_distributing_Flag_ = false;}

private:
    NetworkConfig();

    void NetworkConfigThread(void);

    /**
     * @brief 内部配网接口
     * 
     */
    void DistributionNetCheck();

    /**
     * @brief 网络状态检测接口
     * 
     */
    void CheckNetworkState();

    /**
     * @brief 连接STA热点
     * @param ssid 
     * @param pwd 
     * @return int 
     */
    int Connect2StaNet(const std::string& ssid, const std::string& pwd);

    /**
     * @brief 启用AP热点
     * @param is_rest_net 是否重置网络,恢复出厂模式
     * @return int 
     */
    int Connect2ApNet(bool is_rest_net);

    /**
     * @brief 启用4G网络
     * @return int 
     */
    int Connect24GNet();
    
    /**
     * @brief 重连MQTT
     * 
     */
    void ResetMqtt();
    
    /**
     * @brief 关掉4G
     * 
     */
    void Close4G();

    /**
     * @brief 判断是否存在4G网络
     * @return true 
     * @return false 
     */
    bool IsExist4GNet();

    /**
     * @brief 解析字符串
     * 
     * @param str_line 
     * @param key 
     * @return std::string 
     */
    std::string ParseStrToStaInfo(const std::string& str_line, const std::string& key);

    /**
     * @brief WiFi信号强度获取接口
     * 
     * @return int 信号强度 单位[dBm]
     */
    int GetWifiRssi();

    /**
     * @brief Ping iot域名
     * 
     * @param type 
     * @return true 网络较好
     * @return false 网络较弱
     */
    bool PingAwsIotHost(const std::string &type);

    /**
     * @brief 解析ping结果
     * 
     * @param output 
     * @param packets_transmitted 
     * @param packets_received 
     * @param packet_loss 
     * @param min_time 
     * @param avg_time 
     * @param max_time 
     * @return true 
     * @return false 
     */
    bool ParsePingOutput(const std::string& output, int& packets_transmitted, int& packets_received, int& duplicates, float& packet_loss, float& min_time, float& avg_time, float& max_time);
    
    /**
     * @brief 查询4G注网状态 注网成功代表有流量 注网失败不能代表没有流量
     * 
     * @return int 0[未注册], 1[已注册，归属地网络], 2[未注册], 3[注册被拒绝], 4[未知], 5[已注册，漫游状态（国内）], -1[指令执行错误]
     */
    int Check4GRegisterStatus();

    bool OpenOrClose4GFd(bool bOpen);
    LDSpace::LD4GModuleManager ld4g_module_manager_;
    SystemResInfo sys_res_info_;        // 系统资源类
public:
    //EventBus evb_;
    //ShmCfg mp_cfg_;

    static NetworkConfig *instance_;
    static std::mutex instance_mutex_;
    std::thread work_thread_;
    
    bool thread_running_                    {false};
    bool is_has_4g_                         {false};            // 是否有4G
    std::atomic<bool> is_distributing_net_  {false};            // 配网标志位
    BaseIot *iot_                           {nullptr};

    std::atomic<int> wlan0_model_           {WM_NULL};          // 网络WLAN0 模式 
    std::atomic<int> usb0_model_            {UM_NULL};          // 4G 模式 
    std::atomic<int> cur_net_model_         {CNM_NULL};         // 当前网络模式

    std::string net_sta_ssid_               {""};               // 连接热点名称
    std::string net_sta_pwd_                {""};               // 连接热点密码

    std::atomic<bool> is_distributing_Flag_  {false};   
};

#define NETWORK_CONFIG NetworkConfig::Instance()
