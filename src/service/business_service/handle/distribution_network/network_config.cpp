#include "network_config.h"
#include <fstream>
#include <iostream>
extern "C" {
    #include "stdio.h"
    #include "stdlib.h"
}
#include "ld_log.h"
#include "system_utils.h"
#include "event_service.h"
#include "dev_param_info.h"

#define WIFI_NETWORK_INTERFACE "wlan0"
#define NET4G_NETWORK_INTERFACE2 "usb0"

NetworkConfig::NetworkConfig()
{  
}

NetworkConfig::~NetworkConfig()
{
    is_stop_monitor_ = true;
}

void NetworkConfig::OnInit()
{
    ReadStaConfigInfo();  
    std::thread(&NetworkConfig::NetStatusMonitorThread, this).detach();
}

int NetworkConfig::ConnectStaNet(const std::string& ssid, const std::string& pwd)
{
    std::lock_guard<std::mutex> lock(net_config_mutex_);
    is_sta_net_connected_ = false;
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("killall -9 wpa_supplicant");

    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid.c_str(), pwd.c_str());
    system(cmd);

    // 判断是否配置成功
    int cnt = 0;
    while (cnt < 6) {
        cnt ++;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    if(is_sta_net_connected_){
        return 0;
    }
    return -1;
}

void NetworkConfig::ResetNet()
{
    std::lock_guard<std::mutex> lock(net_config_mutex_);
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("killall -9 wpa_supplicant");
    system("rm -f /data/cfg/wifi/wpa_supplicant.conf");

    std::string ap_ssid = DevParamInfo::dev_sn;
    std::string ap_pwd =  "ldrobot168";
    char cmd[128] = {0};
    sprintf(cmd, "/data/bin/wifi_config -m ap -s \"%s\" -p \"%s\" --segment=78", ap_ssid.c_str(), ap_pwd.c_str());
    system(cmd);

    // 判断是否配置成功
    int cnt = 0;
    while (cnt < 3) {
        cnt ++;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void NetworkConfig::NetStatusMonitorThread()
{
    int sta_reconnect_cnt = 0;
    while (!is_stop_monitor_) {
        // 监测 sta_ap 状态
        char ip_address[16] = {0};
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
            if (ip_address[0] != 0) {
                if (strcmp(ip_address, "192.168.78.1") == 0) {
                    EventBusService::Instance()->SendEvent(EV_WIFI_AP_CREATE_SUCCESS);
                    sta_reconnect_cnt ++;
                } else {
                    is_sta_net_connected_ = true;
                    sta_reconnect_cnt = 0;
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                }
                break;
            }
        }

        if(sta_reconnect_cnt > 30){
            sta_reconnect_cnt = 0;
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_FAIL);
            EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_ERROR);
        }
        // 监测 4g 状态
        if (SystemUtils::GetIp(ip_address, "usb0", sizeof(ip_address)) == true) {
            if (ip_address[0] != 0 && strncmp(ip_address, "192.168", 7) == 0) {
                EventBusService::Instance()->SendEvent(EV_4G_CONNECTED);
            }
        }

        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void NetworkConfig::ReadStaConfigInfo()
{
    std::ifstream file("/data/cfg/wifi/wpa_supplicant.conf");
    std::string line;
    if (file.is_open()) {
        while (std::getline(file, line)) {
            if (line.find("ssid=\"") != std::string::npos) {
                net_sta_ssid_ = ParseStrToStaInfo(line, "ssid");
            } else if (line.find("psk=\"") != std::string::npos) {
                net_sta_pwd_ = ParseStrToStaInfo(line, "psk");
            }
            // If both ssid and psk are found, you can break the loop
            if (!net_sta_ssid_.empty() && !net_sta_pwd_.empty()) {
                break;
            }
        }
        file.close();
    } else {
        std::cerr << "Unable to open file" << std::endl;
    }
}


std::string NetworkConfig::ParseStrToStaInfo(const std::string& str_line, const std::string& key)
{
    if(str_line.empty()){
        return "";
    }

    size_t start_pos = str_line.find(key + "=\"");
    if(start_pos == std::string::npos){
        return ""; 
    }

    size_t end_pos = str_line.find("\"", start_pos);
    if(end_pos == std::string::npos){
        return "";
    }

    start_pos += key.length() + 2;
    if(end_pos <= start_pos){
        return "";

    }

    return str_line.substr(start_pos, end_pos - start_pos);
}