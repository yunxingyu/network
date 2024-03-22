#pragma once


#include <string>
#include <wifi_pwd_check.h>
#define WIFICONFIG WifiConfig::Instance()
class WifiConfig {
public:
    static WifiConfig *Instance();
    ~WifiConfig();
    void Init();
    void ResetWifi();
    bool GetHasConnectedToCloud() { return mHasConnectedToCloud; }
    void Connect2Ap(const char *ssid, const char *psw);
    void Connect2Ap();
private:
    static WifiConfig *mInstance;
    WifiConfig();
    void StartApMode(char *ssid);
    void ConfigWifiSuccess();
    WifiPwdCheck mwifi_pwd_check;

private:
    char mSsid[33];
    char mPwd[65];
    bool mHasConnectedToCloud{false};
    
};