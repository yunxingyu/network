#include "connect_status.h"

namespace ConnectedStatus
{

ParamMonitor<int> app_active = 0;
ParamMonitor<int> iot_state = 0;
ParamMonitor<int> wifi_state = 0;
ParamMonitor<int> net4g_state = 0;
ParamMonitor<int> bt_state = 0;
ParamMonitor<int> rtk_state = 0;
ParamMonitor<int> bt_login_state = 0; //蓝牙登录状态

void get_ipaddr(nlohmann::json& root_json); //获取ip地址

void on_init()
{
    
}

void get_all_status(nlohmann::json& root_json)
{
    get_ipaddr(root_json);

    root_json.merge_patch({
        { "iot_state",  iot_state() },
        { "wifi_state", wifi_state() },
        { "4g_state",   net4g_state() },
        { "bt_state",   bt_state() },
        { "bt_login_state",   bt_login_state() },
        { "rtk_state",  rtk_state() },
    });
}

/**
 * @brief 获取更改状态
 * @param root_json 
 */
void get_changed_status(nlohmann::json& root_json)
{
    if(iot_state) {
        root_json.merge_patch({{"iot_state", iot_state()}});
        iot_state.reset();
    }

    if(wifi_state) {
        get_ipaddr(root_json);
        root_json.merge_patch({{"wifi_state", wifi_state()}});
        wifi_state.reset();
    }

    if(net4g_state) {
        get_ipaddr(root_json);
        root_json.merge_patch({{"4g_state", net4g_state()}});
        net4g_state.reset();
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
}

void get_ipaddr(nlohmann::json& root_json)
{
    // char[16] net4g_ip_addr = {0};
    // if(SystemUtils::GetIp(net4g_ip_addr, "usb0", sizeof(net4g_ip_addr)) )
    // {
    //     root_json.merge_patch({{"4g_ip_addr", net4g_ip_addr}});
    // }

    // char[16] sta_ip_addr = {0};
    // if(SystemUtils::GetIp(sta_ip_addr, "wlan0", sizeof(sta_ip_addr)) )
    // {
    //     root_json.merge_patch({{"sta_ip_addr", sta_ip_addr}});
    // }
}

}