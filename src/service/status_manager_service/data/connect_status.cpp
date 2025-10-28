#include "connect_status.h"
#include "date_time.h"
#include <regex>
#include <fstream>
#include "dev_shm.h"

namespace ConnectedStatus
{

ParamMonitor<int> app_online = 0;
ParamMonitor<int> iot_state = 0;
ParamMonitor<int> wifi_state = 0;
ParamMonitor<int> net4g_state = 0;
ParamMonitor<int> bt_state = 0;
ParamMonitor<int> rtk_state = 0;
ParamMonitor<int> rtk_move_sta = 0;
ParamMonitor<int> bt_login_state = 0;
ParamMonitor<int> wifi_switch = 0;
ParamMonitor<int> net4g_switch = 0;

ParamMonitor<std::string> wifi_sta_ipaddr {""};
ParamMonitor<std::string> wifi_sta_ssid {""};

std::string net_4g_ccid {""};
std::string net_4g_ipaddr  {""};
ParamMonitor<std::string> system_boot_time {"19700101000000"};

void get_ipaddr(std::string& str_sta_ip_addr);
void set_rtk_move_sta(int value);

std::string get_4g_ccid();
std::string get_system_boot_time();
int GetRtkState();

void on_init()
{
    net_4g_ccid = get_4g_ccid();
    system_boot_time = get_system_boot_time();
    rtk_state = GetRtkState();
}

void get_all_status(nlohmann::json& root_json) {
    {
        nlohmann::json json_temp;
        json_temp["wifi_state"]     = wifi_state();
        json_temp["4g_state"]       = net4g_state();
        json_temp["time"]           = GetSystemTickMs();
        root_json.merge_patch({ {"net_state", json_temp} });
    }

    {
        root_json.merge_patch({{"bt_state", bt_state()}});
        root_json.merge_patch({{"bt_login_state", bt_login_state()}});
        root_json.merge_patch({{"system_boot_time", system_boot_time()}});
    }

    {
        rtk_state = GetRtkState();
        nlohmann::json json_temp;
        json_temp["state"]      = rtk_state();
        json_temp["moved"]      = rtk_move_sta();
        json_temp["time"]       = GetSystemTickMs();
        root_json.merge_patch({ {"rtk", json_temp} });
    }

    std::string str_wifi_sta_ipaddr = "";
    get_ipaddr(str_wifi_sta_ipaddr);
    if (str_wifi_sta_ipaddr != wifi_sta_ipaddr()) {
        wifi_sta_ipaddr = str_wifi_sta_ipaddr;
    }

    {
        nlohmann::json json_temp;
        json_temp["ip"]             = wifi_sta_ipaddr();
        json_temp["ssid"]           = wifi_sta_ssid();
        json_temp["wifi_switch"]    = wifi_switch();
        json_temp["4g_switch"]      = net4g_switch();
        json_temp["4g_ccid"]        = net_4g_ccid;
        json_temp["time"]           = GetSystemTickMs();
        root_json.merge_patch({ {"net_config", json_temp} });
    }
}

/**
 * @brief 获取更改状态
 * @param root_json 
 */
void get_changed_status(nlohmann::json& root_json) {
    if (wifi_state || net4g_state) {
        wifi_state.reset();
        net4g_state.reset();
        nlohmann::json json_temp;
        json_temp["wifi_state"]     = wifi_state();
        json_temp["4g_state"]       = net4g_state();
        json_temp["time"]           = GetSystemTickMs();
        root_json.merge_patch({ {"net_state", json_temp} });
    }

    if (bt_state) {
        root_json.merge_patch({{"bt_state", bt_state()}});
        bt_state.reset();
    }

    if (bt_login_state) {
        root_json.merge_patch({{"bt_login_state", bt_login_state()}});
        bt_login_state.reset();
    }

    rtk_state = GetRtkState();
    if (rtk_state || rtk_move_sta) {
        rtk_state.reset();
        rtk_move_sta.reset();
        nlohmann::json json_temp;
        json_temp["state"]      = rtk_state();
        json_temp["moved"]      = rtk_move_sta();
        json_temp["time"]       = GetSystemTickMs();
        root_json.merge_patch({ {"rtk", json_temp} });
    }

    std::string str_wifi_sta_ipaddr = "";
    get_ipaddr(str_wifi_sta_ipaddr);
    if (str_wifi_sta_ipaddr != wifi_sta_ipaddr()) {
        wifi_sta_ipaddr = str_wifi_sta_ipaddr;
    }

    if (wifi_sta_ssid || wifi_sta_ipaddr || wifi_switch || net4g_switch) {
        wifi_sta_ssid.reset();
        wifi_sta_ipaddr.reset();
        wifi_switch.reset();
        net4g_switch.reset();
        nlohmann::json json_temp;
        json_temp["ip"]             = wifi_sta_ipaddr();
        json_temp["ssid"]           = wifi_sta_ssid();
        json_temp["wifi_switch"]    = wifi_switch();
        json_temp["4g_switch"]      = net4g_switch();
        json_temp["4g_ccid"]        = net_4g_ccid;
        json_temp["time"]           = GetSystemTickMs();
        root_json.merge_patch({ {"net_config", json_temp} });
    }
}

void get_ipaddr(std::string& str_sta_ip_addr)
{
    // char net4g_ip_addr[16] = {0};
    // if(SystemUtils::GetIp(net4g_ip_addr, "usb0", sizeof(net4g_ip_addr)) )
    // {
    //     str_net4g_ip_addr = net4g_ip_addr;
    // }else{
    //     str_net4g_ip_addr = "0.0.0.0";
    // }

    char sta_ip_addr[16] = {0};
    if(SystemUtils::GetIp(sta_ip_addr, "wlan0", sizeof(sta_ip_addr)) )
    {
        str_sta_ip_addr = sta_ip_addr;
    }else{
        str_sta_ip_addr = "0.0.0.0";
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
    return ccid;
}

std::string get_system_boot_time()
{
    char start_time[32] = "19700101000000";
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    snprintf(start_time, sizeof(start_time), "%02d%02d%02d%02d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    return start_time;
}

void set_rtk_move_sta(int value)
{
    rtk_move_sta = value;
}

int GetRtkState() {
    ModRtkErrorStateFb rtk_error;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_RTK_ERROR_STATE_FB, &rtk_error);
    return rtk_error.state.rtk_mobile_pose_qual_week == false ? 1 : 0;
}

}