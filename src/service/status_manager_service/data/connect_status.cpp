#include "connect_status.h"
#include "date_time.h"
#include <regex>
#include <fstream>

#define Test

namespace ConnectedStatus
{

ParamMonitor<int> app_active = 0;
ParamMonitor<int> iot_state = 0;
ParamMonitor<int> wifi_state = 0;
ParamMonitor<int> net4g_state = 0;
ParamMonitor<int> bt_state = 0;
ParamMonitor<int> rtk_state = 0;

// 校验pin之后就是1，否则就是0.
ParamMonitor<int> bt_login_state = 0; //蓝牙登录状态

std::string net_4g_ipaddr  {""};   //获取4g地址
std::string wifi_sta_ipaddr {""}; //获取ip地址
ParamMonitor<std::string> wifi_sta_ssid {""};   //获取wifi名称

std::string net_4g_ccid {""}; //获取 4g_ccid
std::string system_boot_time {"19700101000000"};

void get_ipaddr(std::string& str_net4g_ip_addr, std::string& str_sta_ip_addr); //获取ip地址

void send_4g_heartbeat(nlohmann::json& root_json);

std::string get_4g_ccid();
std::string get_system_boot_time();
void on_init()
{
    net_4g_ccid = get_4g_ccid();
    system_boot_time = get_system_boot_time();
}

void get_all_status(nlohmann::json& root_json)
{
    root_json.merge_patch({
        // { "iot_state",  iot_state() },
        // { "wifi_state", wifi_state() },
        // { "4g_state",   net4g_state() },
        { "bt_state",   bt_state() },
        { "bt_login_state",   bt_login_state() },
        { "rtk_state",  rtk_state() },
    });

    if (iot_state()) {
        root_json.merge_patch({{"wifi_state", wifi_state()}});
        root_json.merge_patch({{"4g_state", net4g_state()}});
    } else {
        // 没连上iot，这两个状态一律为0.
        root_json.merge_patch({{"wifi_state", 0}});
        root_json.merge_patch({{"4g_state", 0}});
    }

#ifdef Test
    get_ipaddr(net_4g_ipaddr, wifi_sta_ipaddr);
    root_json.merge_patch({{"4g_ip_addr", net_4g_ipaddr}});
    root_json.merge_patch({{"sta_ip_addr", wifi_sta_ipaddr}});
    root_json.merge_patch({{"sta_ssid", wifi_sta_ssid()}});
#endif

    if(net_4g_ccid.size() < 1)
    {
        net_4g_ccid = get_4g_ccid();
    }
    root_json.merge_patch({{"4g_ccid", net_4g_ccid}});
    root_json.merge_patch({{"system_boot_time", system_boot_time}});
    send_4g_heartbeat(root_json);
}

/**
 * @brief 获取更改状态
 * @param root_json 
 */
void get_changed_status(nlohmann::json& root_json)
{
    // if(iot_state) {
    //     root_json.merge_patch({{"iot_state", iot_state()}});
    //     iot_state.reset();
    // }

    // if(wifi_state) {
    //     if()
    //     root_json.merge_patch({{"wifi_state", wifi_state()}});
    //     wifi_state.reset();
    // }

    // if(net4g_state) {
    //     root_json.merge_patch({{"4g_state", net4g_state()}});
    //     net4g_state.reset();
    // }

    if (iot_state || wifi_state || net4g_state) {
        iot_state.reset();
        wifi_state.reset();
        net4g_state.reset();
        if (iot_state()) {
            root_json.merge_patch({{"wifi_state", wifi_state()}});
            root_json.merge_patch({{"4g_state", net4g_state()}});
        } else {
            // 没连上iot，这两个状态一律为0.
            root_json.merge_patch({{"wifi_state", 0}});
            root_json.merge_patch({{"4g_state", 0}});
        }
    }

    if(bt_state) {
        root_json.merge_patch({{"bt_state", bt_state()}});
        bt_state.reset();
    }

    if(bt_login_state){
        root_json.merge_patch({{"bt_login_state", bt_login_state()}});
        bt_login_state.reset();
    }

    if(rtk_state) {
        root_json.merge_patch({{"rtk_state", rtk_state()}});
        rtk_state.reset();
    }

#ifdef Test
    std::string str_net_4g_ipaddr = "";
    std::string str_wifi_sta_ipaddr = "";
    get_ipaddr(str_net_4g_ipaddr, str_wifi_sta_ipaddr);
    if(str_net_4g_ipaddr != net_4g_ipaddr){
        root_json.merge_patch({{"4g_ip_addr", str_net_4g_ipaddr}});
        net_4g_ipaddr = str_net_4g_ipaddr; // xcy add.
    }
    if(str_wifi_sta_ipaddr != wifi_sta_ipaddr){
        root_json.merge_patch({{"sta_ip_addr", str_wifi_sta_ipaddr}});
        root_json.merge_patch({{"sta_ssid", wifi_sta_ssid()}});
        wifi_sta_ipaddr = str_wifi_sta_ipaddr; // xcy add.
    }

    if(wifi_sta_ssid){
        root_json.merge_patch({{"sta_ssid", wifi_sta_ssid()}});
        wifi_sta_ssid.reset();
    }
#endif
    // send_4g_heartbeat(root_json); // xcy add。先屏蔽
}

void get_ipaddr(std::string& str_net4g_ip_addr, std::string& str_sta_ip_addr)
{
    char net4g_ip_addr[16] = {0};
    if(SystemUtils::GetIp(net4g_ip_addr, "usb0", sizeof(net4g_ip_addr)) )
    {
        str_net4g_ip_addr = net4g_ip_addr;
    }else{
        str_net4g_ip_addr = "0.0.0.0";
    }

    char sta_ip_addr[16] = {0};
    if(SystemUtils::GetIp(sta_ip_addr, "wlan0", sizeof(sta_ip_addr)) )
    {
        str_sta_ip_addr = sta_ip_addr;
    }else{
        str_sta_ip_addr = "0.0.0.0";
    }
}

void send_4g_heartbeat(nlohmann::json& root_json)
{

    static uint64_t last_time =0;

    uint64_t now_time = GetCurrentTickMs();
    if(now_time - last_time > 5000){
        last_time = now_time;

        if(net4g_state() == 1){
            root_json.merge_patch({{"heart_4g", now_time}});
        }else{
            root_json.merge_patch({{"heart_4g", now_time}});
        }
    }
}

std::string get_4g_ccid()
{
    std::string ccid = "";
    std::string get_cmd = "echo -e \"AT+QCCID\\r\\n\" | microcom /dev/ttyUSB2 > /tmp/ccid 2>&1 &";
    std::string kill_cmd = "killall microcom";
    system(get_cmd.c_str());
    SleepMs(1000);
    system(kill_cmd.c_str());

    std::string file_name = "/tmp/ccid";
    std::ifstream file(file_name);
    if (file.is_open() == true) {
        std::string line;
        std::regex pattern("QCCID: \\s*(\\S+)");    // 正则表达式
        std::smatch match;

        while (std::getline(file, line)) {
            if (std::regex_search(line, match, pattern)) {
                ccid = match[1].str();
            }
        }
    }
    file.close();
    return  ccid;
}

std::string get_system_boot_time()
{
    char start_time[32] = "19700101000000";
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(start_time, sizeof(start_time), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    return start_time;
}

}