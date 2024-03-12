#include "wifi_config.h"
#include "ld_log.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#define EXEC_WIFICONFIG "/data/bin/wifi_config"
WifiConfig *WifiConfig::mInstance = nullptr;

WifiConfig *WifiConfig::Instance() {
    if (mInstance == nullptr) {
        mInstance = new WifiConfig();
    }
    return mInstance;
}

WifiConfig::WifiConfig() {
}

WifiConfig::~WifiConfig() {
}
std::string extractValue(const std::string &line, const std::string &key) {
    std::size_t pos = line.find(key + "=\"");
    if (pos != std::string::npos) {
        pos += key.length() + 2; // Skip key and "=" and the following quote
        std::size_t endPos = line.find("\"", pos);
        if (endPos != std::string::npos) {
            return line.substr(pos, endPos - pos);
        }
    }
    return "";
}

// 这个函数看情况，应该脚本自己存好就拉起来了，不需要每次都要iot来拉。
void WifiConfig::Init() {
    std::string ssid, psk;
    std::ifstream file("/data/cfg/wifi/wpa_supplicant.conf");
    std::string line;
    printf("wifi_config start!\n");
    if (file.is_open()) {
        while (std::getline(file, line)) {
            if (line.find("ssid=\"") != std::string::npos) {
                ssid = extractValue(line, "ssid");
            } else if (line.find("psk=\"") != std::string::npos) {
                psk = extractValue(line, "psk");
            }
            // If both ssid and psk are found, you can break the loop
            if (!ssid.empty() && !psk.empty()) {
                break;
            }
        }
        file.close();
    } else {
        std::cerr << "Unable to open file" << std::endl;
        return;
    }

    std::cout << "SSID: " << ssid << std::endl;
    std::cout << "PSK: " << psk << std::endl;
    memset(mSsid, 0, sizeof(mSsid));
    memset(mPwd, 0, sizeof(mPwd));
    system("killall -9 wpa_supplicant");
    this->Connect2Ap(ssid.c_str(), psk.c_str());
    // if (ssid[0] != 0) {
    //     strncpy(WIFICONFIG->mSsid, ssid.c_str(), sizeof(WIFICONFIG->mSsid));
    // }

    // if (psk[0] != 0) {
    //     strncpy(WIFICONFIG->mPwd, psk.c_str(), sizeof(WIFICONFIG->mPwd));
    // }
}

void WifiConfig::Connect2Ap() {
    char cmd[256] = {0};
    char ssid_enc[256] = {0};
    char pwd_enc[256] = {0};
    if (mSsid[0] != 0) {
        if (mPwd[0] != 0) {
            snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid_enc, pwd_enc);
        } else {
            snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" ", ssid_enc);
        }
        system(cmd);
    }
    // remove("/tmp/wpa.log");
}
void WifiConfig::Connect2Ap(const char *ssid, const char *psw) {
    mwifi_pwd_check.StopCheck();
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid, psw);
    system(cmd);
    mwifi_pwd_check.StartCheck();
    // remove("/tmp/wpa.log");}
}

void WifiConfig::StartApMode(char *ssid) {
    // if (ssid == nullptr) {
    //     return;
    // }

    // char cmd[128] = {0};
    // sprintf(cmd, "cleanpack_mode -m ap -s \"%s\"", ssid);
    // system(cmd);
    // LOGD("StartApMode");
}

void WifiConfig::ResetWifi() {
}

// void WifiConfig::AWSCloudOffline() {
//     LOGD("AWSCloudOffline");
//     mHasConnectedToCloud = false;
// }

// void WifiConfig::AWSCloudOnline() {
//     LOGD("AWSCloudOnline");
//     mHasConnectedToCloud = true;
// }

void WifiConfig::ConfigWifiSuccess() {
    // ZmqMgr->PostEvent(EID_I_CONFIG_WIFI_SUCCESS, "bind success");
    // FLOGD("ConfigWifiBegin");
}