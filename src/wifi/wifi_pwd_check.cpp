#include "wifi_pwd_check.h"
#include "system_utils.h"
#include <event_bus.h>
#include <file_utils.h>
#include <ld_log.h>
#include <thread>
#include <unistd.h>
#include "default_config.h"
#include "string.h"
static EventBus Evb;
WifiPwdCheck::WifiPwdCheck() {
}

WifiPwdCheck::~WifiPwdCheck() {
    StopCheck();
}

void WifiPwdCheck::StartCheck() {
    mWifiPwdCheckThreadRunning = true;
    mWifiPwdCheckThread = std::thread(WifiPwdCheck::process, this);
}

void WifiPwdCheck::StopCheck() {
    mWifiPwdCheckThreadRunning = false;
    if (mWifiPwdCheckThread.joinable())
        mWifiPwdCheckThread.join();
    mWifiConnectStatus = WCS_IDLE;
}

void WifiPwdCheck::process(void *param) {
    // pthread_setname_np(pthread_self(), "wifi_pwd_check");
    WifiPwdCheck *pThis = (WifiPwdCheck *)param;
    int check_times = 0;
    static char IpAddress[16] = "";
    LOGD("wifi pwd check start..");
    while (pThis->mWifiPwdCheckThreadRunning) {
        bool ret = SystemUtils::GetIp(IpAddress, WIFI_NETWORK_INTERFACE, sizeof(IpAddress));
        if(ret==0){
            Evb.SendEvent(EV_WIFI_STA_CONNECTING);
            // todo
            // 重连机制，并且拿到是什么错误，并反馈
            LOGI("this is %d reconnect", check_times);
            check_times++;
            if (check_times > 10) {
                Evb.SendEvent(EV_WIFI_STA_CONNECTED_FAIL);
                Evb.SendEvent(EV_WIFI_CONFIG_ERROR);

                pThis->mWifiPwdCheckThreadRunning = false;
                
            }
        } else {
            LOGI("ip:%s\nget wifi connect event\n", IpAddress);
            if (IpAddress[0] != 0) {
                pThis->mWifiPwdCheckThreadRunning = false;
                if (strcmp(IpAddress, "192.168.78.1") == 0){
                    LOGI("now is ap\n");
                    Evb.SendEvent(EV_WIFI_AP_CREATE_SUCCESS);
                } else{
                    LOGI("now is sta\n");
                    Evb.SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                }
            } else {
               

                
            }
        }

        sleep(3);
    }
}