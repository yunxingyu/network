#include <iostream>
#include <string>
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>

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

    int ConnectStaNet(const std::string& ssid, const std::string& pwd);

    void ResetNet();

private:
    void NetStatusMonitorThread(); // 网络状态监控线程

    // 读取配置文件
    void ReadStaConfigInfo(); 

    std::string ParseStrToStaInfo(const std::string& str_line, const std::string& key);
private:
    std::string net_sta_ssid_   {""};   // 连接热点名称
    std::string net_sta_pwd_    {""};   // 连接热点密码
    std::atomic<bool> is_stop_monitor_       {false}; // 是否停止监控
    std::mutex net_config_mutex_; // 配置文件锁

    std::atomic<int> netWlan0_model_  {0}; // 网络WLAN0 模式 0: AP 1: STA 2: 无效
    std::atomic<int> net4g_model_   {0}; // 4G 模式 0: 无效 1: 4G
};
