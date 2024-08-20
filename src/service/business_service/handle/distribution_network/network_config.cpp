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
#include "connect_status.h"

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
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("killall -9 wpa_supplicant");

    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid.c_str(), pwd.c_str());
    system(cmd);

    // 判断是否配置成功,延时等待20S
    int cnt = 0;
    while (cnt < 30) {
        cnt ++;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    if(netWlan0_model_ == 0){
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
    while (cnt < 30) {
        cnt ++;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void NetworkConfig::NetStatusMonitorThread()
{
    // 发送“连接wifi中”屏显
    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTING);
    while (!is_stop_monitor_) {

        // 监测 sta_ap 状态
        char ip_address[16] = {0};
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
            if (ip_address[0] != 0) {
                if (strcmp(ip_address, "192.168.78.1") == 0) {
                    netWlan0_model_ = 0; // ap
                    ConnectedStatus::wifi_state = 0;
                    // 发送语音 "WIFI断开"
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
                    // 发送UI“AP模式”屏显
                    EventBusService::Instance()->SendEvent(EV_WIFI_AP_CREATE_SUCCESS);
                } else {
                    netWlan0_model_ = 1; // sta
                    ConnectedStatus::wifi_state = 1;
                    // 发送语音 "WIFI已连接"
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                }
                break;
            }else{
                netWlan0_model_ = 2; // disable
                ConnectedStatus::wifi_state = 0;
                // 发送语音 "WIFI断开"
                EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
            }
        }else{
            netWlan0_model_ = 2; // disable
            ConnectedStatus::wifi_state = 0;
            // 发送语音 "WIFI断开"
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
        }

        // 监测 4g 状态
        if (SystemUtils::GetIp(ip_address, "usb0", sizeof(ip_address)) == true) {
            if (ip_address[0] != 0 && strncmp(ip_address, "192.168", 7) == 0) {
                net4g_model_ = 1; //4g
                ConnectedStatus::net4g_state = 1;
                // 发送UI“4G已连接”屏显
                EventBusService::Instance()->SendEvent(EV_4G_CONNECTED);
            }else{
                net4g_model_ = 0; // disable
                ConnectedStatus::net4g_state = 0;
                // 发送UI“4G断开连接”屏显
                EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);
            }
        }else{
            net4g_model_ = 0; // disable
            ConnectedStatus::net4g_state = 0;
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