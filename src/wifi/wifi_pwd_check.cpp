#include "wifi_pwd_check.h"
#include "system_utils.h"
#include <event_bus.h>
#include <file_utils.h>
#include <ld_log.h>
#include <thread>
#include <unistd.h>
#include "default_config.h"
#include "string.h"
static EventBus evb_;
WifiPwdCheck::WifiPwdCheck() {
}

WifiPwdCheck::~WifiPwdCheck() {
    StopCheck();
}

void WifiPwdCheck::StartCheck() {
    if (mWifiPwdCheckThreadRunning == false) {
        mWifiPwdCheckThreadRunning = true;
        mWifiPwdCheckThread = std::thread(WifiPwdCheck::process, this);
    }
}

void WifiPwdCheck::StopCheck() {
    if (mWifiPwdCheckThreadRunning == true) {
        mWifiPwdCheckThreadRunning = false;
        if (mWifiPwdCheckThread.joinable()) {
            mWifiPwdCheckThread.join();
        }
        mWifiConnectStatus = WCS_IDLE;
    }
}

void WifiPwdCheck::process(void *param) {
    WifiPwdCheck *pThis = (WifiPwdCheck *)param;
    int check_times = 0;
    char ip_address[16] = "";
    evb_.SendEvent(EV_WIFI_STA_CONNECTING);
    LOGD("wifi pwd check start..");
    while (pThis->mWifiPwdCheckThreadRunning) {
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
            LOGI("ip:%s\nget wifi connect event\n", ip_address);
            if (ip_address[0] != 0) {
                if (strcmp(ip_address, "192.168.78.1") == 0) {
                    LOGI("now is ap");
                    evb_.SendEvent(EV_WIFI_AP_CREATE_SUCCESS);
                } else {
                    LOGI("now is sta");
                    evb_.SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                }
                break;
            }
        }

        LOGI("this is %d reconnect", ++check_times);
        if (check_times > 10) {
            evb_.SendEvent(EV_WIFI_STA_CONNECTED_FAIL);
            evb_.SendEvent(EV_WIFI_CONFIG_ERROR);
            break;
        }

        sleep(3);
    }
}