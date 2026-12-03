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
#include <cstdint>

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


#define POOR_WIFI_RSSI_TIMES    30
#define GOOD_WIFI_RSSI_TIMES    30
#define WIFI_DISCONNECT_TIMES   10          // WiFi读取失败/无IP连续次数阈值，达到后才判定真断开切4G(防瞬断抖动)
#define CONNECT_4G_TIMEOUT_MS   (5 * 1000 * 60)
#define ERROR_4G_TIME   30 * 1000   // WiFi与路由断开连接，4G异常
#define WIFI_NO_NET_TIMES   2           // 检测路由无网络
#define CHECK_WIFI_TIME     30 * 1000   // 检测路由是否有网络间隔时间 单位[ms]
#define STA_CHECK_WIFI_TIME 3 * 60 * 1000   // 网络正常时检测路由是否能上网间隔时间 单位[ms]
#define WIFI_POOR_RSSI_THRESHOLD -69   // WiFi信号强度阈值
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

    /**
     * @brief 维护自检4G检测(内部含阻塞ping，最长约5s，调用方需异步执行)
     * @param result 输出：ping结果/RSSI是否有效/RSSI值[dBm](-2无效，落在自检判定区间外)
     */
    void MaintenanceCheck4G(Check4GResult &result);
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
    std::string GetStaSsid() {
        std::lock_guard<std::mutex> lock(net_sta_mutex_);
        return net_sta_ssid_;
    }

    /**
     * @brief Get the Net Mode object
     * 
     * @return NET_MODE 
     */
    inline NET_MODE GetNetMode() { return static_cast<NET_MODE>(cur_net_model_.load()); }

    // 返回配网标志。主要是为了连上iot后发送配网成功。
    bool GetDistributionFlag(){return is_distributing_Flag_;}
    void CleanDistributionFlag() {is_distributing_Flag_ = false;}

    /**
     * @brief 判断是否存在4G网络(4G网卡上是否有任何default路由)
     * @return true
     * @return false
     */
    bool IsExist4GNet();

private:
    NetworkConfig();

    void NetworkConfigThread(void);

    /**
     * @brief 内部配网接口
     * 
     */
    void DistributionNetCheck();

    /**
     * @brief 取当前配网请求序号与参数快照（线程安全）
     *
     * @return uint32_t 请求序号；新请求到达时序号会变化
     */
    uint32_t SnapshotDistributionRequest(std::string& ssid, std::string& pwd);

    /**
     * @brief 结束配网流程；若期间已有新请求，则不清配网标志，交给线程重新执行
     */
    void FinishDistribution(uint32_t seq);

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
     * @param type wlan0 usb0
     * @param host 域名
     * @param cnt 发包数
     * @param recv 收包数
     * @param loss 丢包率
     * @param time 超时时间
     * @return true 
     * @return false 
     */
    bool PingAwsIotHost(const std::string &type, const std::string &host, uint8_t cnt = 10, uint8_t recv = 6, float loss = 40.00, uint8_t time = 15);

    bool WifiPingAwsIotHost();

    /**
     * @brief 解析ping结果
     * 
     * @param output 
     * @param packets_transmitted 
     * @param packets_received 
     * @param duplicates 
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
    /**
     * @brief 检测本地网络连接和默认网关
     * 在机器开机时检测是否连上本地网络，如果连上本地网络再检测是否有默认网关
     * @return true 本地网络连接正常且有默认网关
     * @return false 本地网络连接异常或无默认网关
     */
    bool CheckLocalNetworkConnection();

    /**
     * @brief 检测是否有默认网关
     * @return true 有默认网关
     * @return false 无默认网关
     */
    bool CheckRoute();

    /**
     * @brief UI屏幕指示灯控制
     * 
     */
    void UiLightCtl();

    bool GetWifiInfo(bool &connected, int &wifi_rssi);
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

    std::mutex net_sta_mutex_;                                  // 保护配网参数与请求序号
    std::atomic<uint32_t> distribution_seq_ {0};                // 配网请求序号：新请求到达即递增，旧流程据此退出
    std::string net_sta_ssid_               {""};               // 连接热点名称
    std::string net_sta_pwd_                {""};               // 连接热点密码
    std::atomic<int> poor_signal_nums_      {0};                // 信号强度WiFi弱网统计
    std::atomic<int> good_signal_nums_      {0};                // 信号强度WiFi恢复统计
    std::atomic<int> wifi_disconnect_nums_  {0};                // WiFi读取失败/无IP防抖统计(单次瞬断不切4G)
    uint64_t last_4g_connect_time_ms_       {0};                // 最近一次切到4G的系统时间戳(4G->WiFi防抖)

    std::atomic<bool> is_distributing_Flag_  {false};   
};

#define NETWORK_CONFIG NetworkConfig::Instance()
