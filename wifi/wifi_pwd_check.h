#pragma once

#include <thread>

typedef enum {
    WCS_IDLE = 0,
    WCS_CONNECTING = 1,
    WCS_SUCCESS = 2,
    WCS_PWD_ERR = 3,
    WCS_OUTTIME = 4,
    WCS_UNKNOW_ERR = 5
} WifiConnectStatus;

enum WifiPwdCheckStage {
    WPC_STAGE_CHECK = 0,
    WPC_STAGE_WAITESEND
};

#define MAX_CHECK_TIME 300 // wifi pwd check times, per time cost 100ms
#define MAX_WAIT_TIME 100  // wait for app recive wifi pwd check result

class WifiPwdCheck {
public:
    WifiPwdCheck();
    ~WifiPwdCheck();
    void StartCheck();
    void StopCheck();
    inline WifiConnectStatus GetWifiConnectStatus() { return mWifiConnectStatus; }

private:
    inline void SetWifiConnectStatus(WifiConnectStatus status) { mWifiConnectStatus = status; }
    WifiConnectStatus mWifiConnectStatus{WCS_IDLE};
    std::thread mWifiPwdCheckThread;
    bool mWifiPwdCheckThreadRunning{false};
    static void process(void *param);
};