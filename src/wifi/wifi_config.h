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
    void Reset();
    bool GetHasConnectedToCloud() { return mHasConnectedToCloud; }
    void Connect2Sta(const char *ssid, const char *psw);
    void Connect2Sta();
    std::string GetApSsid(void);
    std::string GetApPwd(void);
    void CheckNetState(void);

private:
    void CreateAPWifiName(char *apName, int len);
    void GetPswdFromFile(char *pswd, int len);
    static WifiConfig *mInstance;
    WifiConfig();
    void StartApMode(void);
    void ConfigWifiSuccess();
    std::string WifiNameFormatParse();
    
    WifiPwdCheck mwifi_pwd_check;

private:
    char mSsid[33] = {0};
    char mPwd[65] = {0};
    bool mHasConnectedToCloud{false};
    char mApSsid[32] = {0};
    char mApPwd[32] = {0};
};