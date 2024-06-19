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
WifiConfig *WifiConfig::Instance() {
    if (mInstance == nullptr) {
        mInstance = new WifiConfig();
    }
    return mInstance;
}

WifiConfig::WifiConfig() {
    std::string ssid, psk;
    std::ifstream file("/data/cfg/wifi/wpa_supplicant.conf");
    std::string line;
    LOGI("wifi_config start!\n");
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
    }

    std::cout << "SSID: " << ssid << std::endl;
    std::cout << "PSK: " << psk << std::endl;
    memset(mSsid, 0, sizeof(mSsid));
    memset(mPwd, 0, sizeof(mPwd));
    memcpy(mSsid, ssid.c_str(), sizeof(mSsid));
    memcpy(mPwd, psk.c_str(), sizeof(mPwd));
    printf("ssid:%s,psw:%s", mSsid, mPwd);
    memset(mApSsid, 0, sizeof(mApSsid));
    memset(mApPwd, 0, sizeof(mApPwd));
    CreateAPWifiName(mApSsid, sizeof(mApSsid));
    GetPswdFromFile(mApPwd, sizeof(mApPwd));
}

WifiConfig::~WifiConfig() {
    if (mInstance) {
        delete mInstance;
        mInstance = nullptr;
    }
}

std::string WifiConfig::GetApSsid(void){
    return mApSsid;
}
std::string WifiConfig::GetApPwd(void){
    return mApPwd;
}


// 这个函数看情况，应该脚本自己存好就拉起来了，不需要每次都要iot来拉。
void WifiConfig::Init() {
    

    // system("killall -9 wpa_supplicant");
    // system("killall -9 hostapd");
    // system("killall -9 dnsmasq");
    // this->Connect2Sta(ssid.c_str(), psk.c_str());
    // if (ssid[0] != 0) {
    //     strncpy(WIFICONFIG->mSsid, ssid.c_str(), sizeof(WIFICONFIG->mSsid));
    // }

    // if (psk[0] != 0) {
    //     strncpy(WIFICONFIG->mPwd, psk.c_str(), sizeof(WIFICONFIG->mPwd));
    // }
}

void WifiConfig::Connect2Sta() {
    // char cmd[256] = {0};
    // char ssid_enc[256] = {0};
    // char pwd_enc[256] = {0};
    // if (mSsid[0] != 0) {
    //     if (mPwd[0] != 0) {
    //         snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid_enc, pwd_enc);
    //     } else {
    //         snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" ", ssid_enc);
    //     }
    //     system(cmd);
    // }
    LOGI("restart sta, ssid:%s, passwd:%s", mSsid, mPwd);
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("killall -9 wpa_supplicant");
    mwifi_pwd_check.StopCheck();
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", mSsid, mPwd);
    LOGD(" ====== generated bash script to reset wifi into STA mode : [%s]", cmd);
    std::this_thread::sleep_for(std::chrono::milliseconds(3000));
    system(cmd);
    mwifi_pwd_check.StartCheck();
    // remove("/tmp/wpa.log");
}
void WifiConfig::Connect2Sta(const char *ssid, const char *psw) {
    mwifi_pwd_check.StopCheck();
    memcpy(mSsid, ssid, sizeof(mSsid));
    memcpy(mPwd, psw, sizeof(mPwd));
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid, psw);
    LOGD(" ====== generated bash script to reset wifi into STA mode : [%s]", cmd);
    std::this_thread::sleep_for(std::chrono::milliseconds(3000));
    system(cmd);
    mwifi_pwd_check.StartCheck();
    // remove("/tmp/wpa.log");}
}

void WifiConfig::StartApMode(void) {
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("killall -9 wpa_supplicant");
    mwifi_pwd_check.StopCheck();
    char cmd[128] = {0};
    sprintf(cmd, "/data/bin/wifi_config -m ap -s \"%s\" -p \"%s\" --segment=78", mApSsid, mApPwd);
    LOGD(" ====== generated bash script to reset wifi into AP mode : [%s]", cmd);
    // 多等待若干秒，等待之前可能开始了的 异步 unbind操作执行
    std::this_thread::sleep_for(std::chrono::milliseconds(3000));
    system(cmd);
}

void WifiConfig::ResetWifi() {
    LOGD("ResetWifi!");
    StartApMode();
    // make sure wifi pwd check thread stoped!
    
}
void WifiConfig::Reset(){
    system("killall -9 wpa_supplicant");
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("rm -f /data/cfg/wifi/wpa_supplicant.conf");
}
void WifiConfig::CreateAPWifiName(char *apName, int len) {
    std::string wifiName = WifiNameFormatParse();
    snprintf(apName, len, "%s", wifiName.c_str());
    LOGD("apName:%s", apName);
}

void WifiConfig::GetPswdFromFile(char *pswd, int len) {
    if (1) {
    } else {
        sprintf(pswd, "%s", "ldrobot168");
    }
}
static void StrRTrim(char *strIn, char *strOut) {
    char *charTmp = strIn;
    // delete all ':' is mac str
    while (*charTmp != 0) {
        if (*charTmp != ':')
            *strOut++ = *charTmp;
        charTmp++;
    }
    // delete all '\ ' & '\n'
    charTmp = strOut;
    charTmp = strOut + strlen(strOut) - 1;
    while (*charTmp == ' ' || *charTmp == '\n') {
        *charTmp = 0;
        charTmp--;
    }
}
std::string WifiConfig::WifiNameFormatParse() {
    std::string ap_name;
    std::ifstream file("/oem/cfg/wifi/ap_name");
    if (!file.is_open()) {
        LOGE("error file");
    }else{
        FILE *fp = popen("ifconfig wlan0 | grep 'HWaddr' | awk '{print $5}'", "r");
        if (fp != NULL) {
            char buf[32];
            if (fgets(buf, sizeof(buf), fp) != NULL) // not using while,because right responce length is smaller than buf size
            {
                StrRTrim(buf, (char*)ap_name.c_str());
            }
            pclose(fp);
            fp = NULL;
        }
    }
    // 假设文件只有一行，我们读取这一行
    if (std::getline(file, ap_name)) {
        LOGI("ap_name:%s", ap_name.c_str());
    }
    else {
        LOGE("data error");
    }

    file.close();
    
    return ap_name;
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
void WifiConfig::CheckNetState(void){
    mwifi_pwd_check.StopCheck();
    mwifi_pwd_check.StartCheck();
}