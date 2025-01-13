#include <iostream>
#include <string>
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>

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

class NetworkConfig
{
private:
    NetworkConfig();
public:
    static NetworkConfig* Instance()
    {
        static NetworkConfig instance;
        return &instance;
    }
    
    ~NetworkConfig();

    void OnInit();

    void StartMonitor();

    /**
     * 配置网络
     */
    int DistributionNet(const std::string& ssid, const std::string& pwd);

    /**
     * @brief 重置网络：恢复出厂模式
     */
    int ResetNetConfig();

    
private:

    void NetStatusMonitorThread(); // 网络状态监控线程

    /**
     * @brief 切换网络模式
     * @param net_model 0-AP 1-STA 2-4G
     * @param ssid 热点名称
     * @param pwd 热点密码
     * @param is_rest_net 是否重置网络,恢复出厂模式
     */
    int SwitchNetModel(int net_model, const std::string& ssid = "", const std::string& pwd = "", bool is_rest_net = false); // 切换网络模式

    /**
     * @brief 连接STA热点
     * @param ssid 
     * @param pwd 
     * @return int 
     */
    int ConnectStaNet(const std::string& ssid, const std::string& pwd);

    /**
     * @brief 启用AP热点
     * @param is_rest_net 是否重置网络,恢复出厂模式
     * @return int 
     */
    int ConnectApNet(bool is_rest_net);

    /**
     * @brief 启用4G网络
     * @return int 
     */
    int Connect4GNet();

    /**
     * 获取当前连接STA的ssid配置参数
     */
    void ReadStaConfigInfo(std::string& sta_net_ssid, std::string& sta_net_pwd);  // 读取配置文件

    /**
     * 获取网络状态
     */
    void ReadNetStatus(); // 读取网络状态

    /**
     * 判断是否存在网卡驱动，是否已挂载
     */
    bool IsExist4GNet(const std::string& net_name); // 判断是否存在网络

    std::string ParseStrToStaInfo(const std::string& str_line, const std::string& key);

    void SendUIEvent();

private:
    std::string net_sta_ssid_   {""};   // 连接热点名称
    std::string net_sta_pwd_    {""};   // 连接热点密码

    std::atomic<bool> is_stop_monitor_   {false};     // 是否停止监控线程
    bool is_distributing_net_  {false};  // 配网过程中
    std::atomic<bool> is_switching_net_     {false};  // 切换网络中
    std::atomic<bool> is_interrupt_switch_net_ {false}; // 中断切换网络

    std::mutex net_config_mutex_; // 配置文件锁

    std::atomic<int> netWlan0_model_    {0}; // 网络WLAN0 模式 0: AP 1: STA 2: 无效
    std::string sta_ip_addr_ {""};
    std::string net4g_ip_addr_ {""};
    std::atomic<int> net4g_model_       {0}; // 4G 模式 0: 无效 1: 4G
    std::atomic<int> cur_used_net_model_     {0}; // 当前网络模式 0:无效 1: STA 2: 4G 3:ap
};
