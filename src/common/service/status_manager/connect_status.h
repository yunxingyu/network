#pragma once
#include <nlohmann/json.hpp>
#include "param_monitor.h"
#include "system_utils.h"

namespace ConnectedStatus {

void get_all_status(nlohmann::json& root_json) 
{
    iot_state.reset();
    wifi_state.reset();
    4g_state.reset();
    bt_state.reset();
    rtk_state.reset();

    nlohmann::json root_obj;
    get_ipaddr(root_json);

    root_obj.merge_patch({
        { "iot_state",  iot_state() },
        { "wifi_state", wifi_state() },
        { "4g_state",   4g_state() },
        { "bt_state",   bt_state() },
        { "rtk_state",  rtk_state() },
    });
}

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

    if(4g_state) {
        get_ipaddr(root_json);
        root_json.merge_patch({{"4g_state", 4g_state()}});
        4g_state.reset();
    }

    if(bt_state) {
        root_json.merge_patch({{"bt_state", bt_state()}});
        bt_state.reset();
    }

    if(rtk_state) {
        root_json.merge_patch({{"rtk_state", rtk_state()}});
        rtk_state.reset();
    }
}

void get_ipaddr(nlohmann::json& root_json)
{
    char[16] 4g_ip_addr;
    if(SystemUtils::GetIp(4g_ip_addr, "usb0", sizeof(4g_ip_addr)) )
    {
        root_json.merge_patch({{"4g_ip_addr", 4g_ip_addr}});
    }

    char[16] sta_ip_addr;
    if(SystemUtils::GetIp(sta_ip_addr, "wlan0", sizeof(sta_ip_addr)) )
    {
        root_json.merge_patch({{"sta_ip_addr", sta_ip_addr}});
    }
}

static ParamMonitor<int> iot_state   {0};
static ParamMonitor<int> wifi_state  {0};
static ParamMonitor<int> 4g_state    {0};
static ParamMonitor<int> bt_state    {0};
static ParamMonitor<int> rtk_state   {0};
std::string sta_ip_addr     {""};
std::string 4g_ip_addr      {""};

}