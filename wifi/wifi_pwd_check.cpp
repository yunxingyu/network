#include "events.h"
#include "wifi_pwd_check.h"
#include "zmq_manager.h"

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
    SetThreadName("wifi_pwd");
    WifiPwdCheck *pThis = (WifiPwdCheck *)param;
    WifiPwdCheckStage stage = WPC_STAGE_CHECK;
    int check_times = 0;
    int waiting_times = 0;
    pThis->SetWifiConnectStatus(WCS_CONNECTING);
    LOGD("wifi pwd check start..");
    while (pThis->mWifiPwdCheckThreadRunning) {
        switch (stage) {
        case WPC_STAGE_CHECK: {
            int status = system("/data/bin/check_wifi_connect"); // 读取并解析log
            if (status == -1) {
                LOGE("WIFI Check system exec error");
                pThis->SetWifiConnectStatus(WCS_UNKNOW_ERR);
                stage = WPC_STAGE_WAITESEND;
                break;
            } else {
                FLOGD("WIFI Check return value : %d", status);
                if (WIFEXITED(status)) {
                    int ret = WEXITSTATUS(status);
                    if (ret == 0) {
                        LOGD("WIFI Connected Success");
                        pThis->SetWifiConnectStatus(WCS_SUCCESS);
                        stage = WPC_STAGE_WAITESEND;
                        break;
                    } else if (ret == 1) {
                        LOGE("WIFI Connected passwd incorrect");
                        ZmqMgr->PostEvent(EID_E_INCORRECT_WIFI_PASSWD, "INCORRECT PASSWD");
                        pThis->SetWifiConnectStatus(WCS_PWD_ERR);
                        stage = WPC_STAGE_WAITESEND;
                        break;
                    } else if (ret == 2) {
                        FLOGD("WIFI Connected passwd waiting...");
                    }
                }
            }
            if (check_times++ > MAX_CHECK_TIME) {
                LOGW("WIFI Connected passwd out of time");
                pThis->SetWifiConnectStatus(WCS_OUTTIME);
                stage = WPC_STAGE_WAITESEND;
                break;
            }
        } break;
        case WPC_STAGE_WAITESEND: {
            if (waiting_times++ > MAX_WAIT_TIME) {
                if (pThis->GetWifiConnectStatus() == WCS_PWD_ERR) {
                    LOGD("WCS PWD ERR, killall wpa_supplicant");
                    system("killall wpa_supplicant");
                }
                pThis->mWifiPwdCheckThreadRunning = false;
                LOGD("stop wifi check  !!!");
            }
        } break;
        default:
            break;
        }
        Sleep(100);
    }
}