#include "network_config.h"
#include <fstream>
#include <future>
#include <iostream>

extern "C" {
#include "stdio.h"
#include "stdlib.h"
}
#include "connect_status.h"
#include "dev_param_info.h"
#include "event_service.h"
#include "http_util.h"
#include "ld_log.h"
#include "machine_info.h"
#include "model_manager.h"
#include "system_utils.h"

#define WIFI_NETWORK_INTERFACE "wlan0"
#define NET4G_NETWORK_INTERFACE "usb0"
#define NET_CONFIG_TIMEOUT      60

NetworkConfig::NetworkConfig() {
}

NetworkConfig::~NetworkConfig() {
    is_stop_monitor_ = true;
}

void NetworkConfig::OnInit() {
    ReadStaConfigInfo(net_sta_ssid_, net_sta_pwd_);
    ReadNetStatus();

    // 设备未配网，禁止连接切换网络
    if (net_sta_ssid_.empty()) {
        LOGI("dev is init factory model, no sta ssid info");
    }

    if (netWlan0_model_ == 1) {
        std::string net_4g_name = NET4G_NETWORK_INTERFACE;
        std::string net_4g_close_cmd = "ifconfig " + net_4g_name + " down";

        // 卸载4G模块
        LOGD("dev is sta model, close 4g net");
        system(net_4g_close_cmd.c_str());
    }
}

void NetworkConfig::StartMonitor() {
    ReadStaConfigInfo(net_sta_ssid_, net_sta_pwd_);
    ConnectedStatus::wifi_sta_ssid = net_sta_ssid_;
    ReadNetStatus();
    std::thread(&NetworkConfig::NetStatusMonitorThread, this).detach();
}

int NetworkConfig::DistributionNet(const std::string &ssid, const std::string &pwd) {
    is_distributing_net_ = true;
    int ret = 0;

    bool wait_interrupt = false;

    // 正在切换网络中，中断其他操作
    if (is_switching_net_) {
        is_interrupt_switch_net_ = true;
        wait_interrupt = true;
    }

    ret = SwitchNetModel(1, ssid, pwd);

    if (ret == 1001) {
        is_interrupt_switch_net_ = true;
        wait_interrupt = true;
    }

    if (wait_interrupt) {
        int cnt = 0;
        while (true) {
            cnt++;
            if (cnt > 7) {
                LOGE("interrupt switch net timeout");
                is_distributing_net_ = false;
                is_interrupt_switch_net_ = false;
                return -1;
            }
            if (cnt > 2 && !is_switching_net_) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        is_interrupt_switch_net_ = false;
        ret = SwitchNetModel(1, ssid, pwd);
    }

    LOGD("DevParamInfo::factory_reset() %d", DevParamInfo::factory_reset());

    DevParamInfo::factory_reset = 1;

    is_distributing_net_ = false;
    // 读取当前STA 网络配置
    ReadStaConfigInfo(net_sta_ssid_, net_sta_pwd_);
    if (ret == 0) {
        ConnectedStatus::wifi_sta_ssid = ssid;
    }
    return ret;
}

int NetworkConfig::ResetNetConfig() {
    is_distributing_net_ = true;
    int ret = -1;

    bool wait_interrupt = false;

    // 正在切换网络中，中断其他操作
    if (is_switching_net_) {
        is_interrupt_switch_net_ = true;
        wait_interrupt = true;
    }

    ret = SwitchNetModel(0, "", "", true);

    if (ret == 1001) {
        is_interrupt_switch_net_ = true;
        wait_interrupt = true;
    }

    if (wait_interrupt) {
        int cnt = 0;
        while (true) {
            cnt++;
            if (cnt > 7) {
                LOGE("interrupt switch net timeout");
                is_distributing_net_ = false;
                is_interrupt_switch_net_ = false;
                return -1;
            }
            if (cnt > 2 && !is_switching_net_) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        is_interrupt_switch_net_ = false;
        ret = SwitchNetModel(1, "", "", true);
    }

    is_distributing_net_ = false;
    // 读取当前STA 网络配置
    ReadStaConfigInfo(net_sta_ssid_, net_sta_pwd_);
    return ret;
}

void NetworkConfig::NetStatusMonitorThread() {
    // 发送“连接wifi中”屏显
    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTING);
    while (!is_stop_monitor_) {

        ReadNetStatus();

        // 屏显
        SendUIEvent();

        // 设备被重置，禁止监听用户网络状态，禁止连接切换网络
        if (is_distributing_net_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }

        // 第一次使用未配网，禁止切换网络
        // if(DevParamInfo::factory_reset() == 0 || net_sta_ssid_.empty()){
        //     std::this_thread::sleep_for(std::chrono::milliseconds(500));
        //     continue;
        // }

        // 切换网络中
        if (is_switching_net_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }

        if (cur_used_net_model_ == 0) {
            if (netWlan0_model_ == 1 && !is_switching_net_) {
                auto iot_model_obj = ModelManager::Instance()->IotNetWorkModel();
                if (iot_model_obj) {
                    iot_model_obj->Start();
                }
                cur_used_net_model_ = 1;
                LOGD("cur net model has changed: net_model %d", cur_used_net_model_.load());
            } else if (net4g_model_ == 1 && !is_switching_net_) {
                auto iot_model_obj = ModelManager::Instance()->IotNetWorkModel();
                if (iot_model_obj) {
                    iot_model_obj->Start();
                }
                cur_used_net_model_ = 2;
                LOGD("cur net model has changed: net_model %d", cur_used_net_model_.load());
            } else {
                // 无任何网络，且已配网，尝试切4G
                std::future switch_net_fu = std::async(std::launch::async, [this]() {
                    SwitchNetModel(2);
                });
            }
        }

        // WIFI网络断开切换为4G
        if (cur_used_net_model_ == 1 && netWlan0_model_ != 1) {

            std::thread([this]() {
                SwitchNetModel(2);
            }).detach();
        }
        // WIFI网络状态良好，切换为WIFI状态
        else if (cur_used_net_model_ == 2 && netWlan0_model_ == 1) {
            std::thread([this]() {
                SwitchNetModel(1, net_sta_ssid_, net_sta_pwd_);
            }).detach();
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

int NetworkConfig::SwitchNetModel(int net_model, const std::string &ssid, const std::string &pwd, bool is_rest_net) {
    LOGD("Start SwitchNetModel net_model %d", net_model);
    std::unique_lock<std::mutex> lock(net_config_mutex_, std::defer_lock);
    if (!lock.try_lock()) {
        LOGE("not get net config lock, other thread is config net");
        return 1001;
    }
    is_switching_net_ = true;
    int ret = -1;

    // 关闭mqtt
    auto iot_model_obj = ModelManager::Instance()->IotNetWorkModel();
    if (iot_model_obj) {
        iot_model_obj->Stop();
    }

    if (net_model == 0) {
        ret = ConnectApNet(is_rest_net);
        if (ret == 0) {
            cur_used_net_model_ = 3;
        } else {
            cur_used_net_model_ = 0;
        }
    } else if (net_model == 1) {
        ret = ConnectStaNet(ssid, pwd);
        if (ret == 0) {
            cur_used_net_model_ = 1;
        } else {
            cur_used_net_model_ = 0;
        }
    } else if (net_model == 2) {
        ret = Connect4GNet();
        if (ret == 0) {
            cur_used_net_model_ = 2;
        } else {
            cur_used_net_model_ = 0;
        }
    } else {
        cur_used_net_model_ = 0;
    }

    // 打开mqtt
    if (ret == 0 && cur_used_net_model_ != 3) {
        if (iot_model_obj) {
            iot_model_obj->Start();
        }
        LOGI("SwitchNetModel success cur_used_net_model_ %d", cur_used_net_model_.load());
    } else {
        LOGE("SwitchNetModel fail cur_used_net_model_ %d", cur_used_net_model_.load());
    }

    is_switching_net_ = false;
    return ret;
}

int NetworkConfig::ConnectStaNet(const std::string &ssid, const std::string &pwd) {
    LOGD("*********************switch to sta model**************************");
    std::string net_4g_name = NET4G_NETWORK_INTERFACE;
    std::string net_4g_close_cmd = "ifconfig " + net_4g_name + " down";

    // 卸载4G模块
    LOGD("*****************close 4g net**********");
    system(net_4g_close_cmd.c_str());

    // 配网参数相同，且为STA模式，不再重复配网
    LOGW("net_sta_ssid_:%s,net_sta_pwd_:%s,ssid:%s,pwd:%s", net_sta_ssid_.c_str(), net_sta_pwd_.c_str(), ssid.c_str(), pwd.c_str());
    ReadStaConfigInfo(net_sta_ssid_, net_sta_pwd_);
    LOGW("net_sta_ssid_:%s,net_sta_pwd_:%s,ssid:%s,pwd:%s", net_sta_ssid_.c_str(), net_sta_pwd_.c_str(), ssid.c_str(), pwd.c_str());
    if (netWlan0_model_ == 1 && net_sta_ssid_ == ssid && net_sta_pwd_ == pwd) {
        LOGD("cur model is sta, and ssid and pwd is same, no need to switch");

        // 挂载4G
        system(net_4g_close_cmd.c_str());
        int cnt = 0;

        while (true) {
            cnt++;

            if (is_interrupt_switch_net_) {
                LOGE("interrupt switch sta net");
                return -1;
            }

            if (IsExist4GNet(net_4g_name)) {
                system(net_4g_close_cmd.c_str());
                if (cnt > 5) {
                    LOGE("switch sta model mount 4g fail");
                    return -1;
                } else {
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    continue;
                }
            }

            // 延时，等待IOT关闭
            if (cnt > 5 && netWlan0_model_ == 1) {
                return 0;
            }

            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }

    // 关闭相关进程
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("killall -9 wpa_supplicant");

    system(net_4g_close_cmd.c_str());

    // 脚本切换STA模式
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid.c_str(), pwd.c_str());
    LOGD("%s", cmd);
    system(cmd);

    int cnt = 0;
    while (true) {
        cnt++;
        if (cnt > NET_CONFIG_TIMEOUT) {
            LOGE("switch to sta model timeout 60s");
            return DISTRIBUT_NET_RESULT::DISTRIBUT_NET_CONFIG_TIMEOT;
        }

        system(net_4g_close_cmd.c_str());

        // 延时，等待IOT关闭
        if (cnt > 5 && netWlan0_model_ == 1) {
            LOGD("connect to sta success");
            return 0;
        }

        if (is_interrupt_switch_net_) {
            LOGE("interrupt switch sta net");
            return -1;
        }

        int status = system("/data/bin/check_wifi_connect"); // 读取并解析log
        if (status != -1) {
            if (WIFEXITED(status)) {
                int ret = WEXITSTATUS(status);
                LOGD("status[%d], wifi_status[%d]", status, ret);
                if (ret == 0) {
                    LOGD("WIFI Connected Success, waiting for IP allocation");
                } else if (ret == 1) {
                    LOGE("WIFI Connected passwd incorrect");
                    return DISTRIBUT_NET_RESULT::DISTRIBUT_NET_ROUTE_ERROR;
                } else if (ret == 2) {
                    LOGD("WIFI Connected passwd waiting...");
                }
            }
        }

        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    LOGW("ConnectStaNet end");
    net_sta_ssid_ = ssid;
    ConnectedStatus::wifi_sta_ssid = ssid;
    net_sta_pwd_ = pwd;
    return 0;
}

int NetworkConfig::ConnectApNet(bool is_rest_net) {
    LOGD("**********************switch to ap model*************************");
    std::string net_4g_name = NET4G_NETWORK_INTERFACE;
    std::string net_4g_close_cmd = "ifconfig " + net_4g_name + " down";

    // 卸载4G模块
    LOGD("**************close 4g net*************");
    system(net_4g_close_cmd.c_str());

    // 删除STA模式网络配置 文件
    if (is_rest_net) {
        system("rm -f /data/cfg/wifi/wpa_supplicant.conf");
        net_sta_ssid_ = "";
        ConnectedStatus::wifi_sta_ssid = "";
        net_sta_pwd_ = "";
    }

    if (netWlan0_model_ == 0) {
        return 0; // 已经是ap模式
    }

    // 关闭相关进程
    system("killall -9 hostapd");
    system("killall -9 dnsmasq");
    system("killall -9 wpa_supplicant");

    system(net_4g_close_cmd.c_str());

    // 脚本切换AP模式
    std::string ap_ssid = MachineInfo::dev_sn;
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m ap -s \"%s\" -p \"ldrobot168\" --segment=78", ap_ssid.c_str());
    system(cmd);

    int cnt = 0;
    while (true) {
        cnt++;
        if (cnt > NET_CONFIG_TIMEOUT) {
            LOGE("switch to ap model timeout 30s");
            return -1;
        }
        system(net_4g_close_cmd.c_str());
        if (cnt > 5) {
            if (netWlan0_model_ == 0) {
                return 0;
            }
        }

        if (is_interrupt_switch_net_) {
            LOGE("interrupt switch ap net");
            return -1;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return 0;
}

int NetworkConfig::Connect4GNet() {
    LOGD("*******************switch to 4g model*****************");
    std::string net_4g_name = NET4G_NETWORK_INTERFACE;
    std::string net_4g_close_cmd = "ifconfig " + net_4g_name + " up";

    system(net_4g_close_cmd.c_str());

    if (IsExist4GNet(net_4g_name) != 0) {
        // 挂载4G
        system(net_4g_close_cmd.c_str());
        // 判断4G是否挂载成功
        int cnt = 0;
        while (!IsExist4GNet(net_4g_name)) {
            cnt++;
            system(net_4g_close_cmd.c_str());
            if (cnt > 10) {
                LOGE("mount 4g fail");
                return -1;
            }
            std::this_thread::sleep_for(std::chrono::seconds(1));
            break;
        }
    }

    // 启用4G模块
    system("/oem/bin/4g_setup.sh &");

    int cnt = 0;
    while (true) {
        cnt++;
        if (cnt > NET_CONFIG_TIMEOUT) {
            LOGE("switch to 4g model timeout 30s");
            return -1;
        }

        // 延时，等待IOT关闭
        if (cnt > 3 && net4g_model_ == 1) {
            return 0;
        }
        if (is_interrupt_switch_net_) {
            LOGE("interrupt switch 4g net by other");
            return -1;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return 0;
}

void NetworkConfig::ReadNetStatus() {
    // 过滤STA临时IP 监测 sta_ap 状态
    char ip_address[16] = {0};
    if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
        if (ip_address[0] != 0) {
            if (strcmp(ip_address, "192.168.78.1") == 0) {
                netWlan0_model_ = 0; // ap
                sta_ip_addr_ = "";
                ConnectedStatus::wifi_state = 0;
            } else if (strncmp(ip_address, "169.254", 7) == 0) {
                netWlan0_model_ = 2; // 无效IP，访问DHCP失败分配临时IP
                sta_ip_addr_ = ip_address;
                ConnectedStatus::wifi_state = 0;
            }
            // 过滤临时IP
            else {
                sta_ip_addr_ = ip_address;
                netWlan0_model_ = 1; // sta
                ConnectedStatus::wifi_state = 1;
            }
        } else {
            sta_ip_addr_ = "";
            netWlan0_model_ = 2; // sta
            ConnectedStatus::wifi_state = 0;
        }
    } else {
        sta_ip_addr_ = "";
        netWlan0_model_ = 2; // disable
        ConnectedStatus::wifi_state = 0;
    }

    // 监测 4g 状态
    char ip_address1[16] = {0};
    if (SystemUtils::GetIp(ip_address1, "usb0", sizeof(ip_address1)) == true) {
        if (ip_address1[0] != 0) {
            std::string strIp = ip_address1;
            if ((int)strIp.find("192.168.") > 0) // 过滤一些有问题的ip
            {
                net4g_model_ = 1; // 4g
                net4g_ip_addr_ = ip_address1;
                ConnectedStatus::net4g_state = 1;
            }
            else
            {
                net4g_model_ = 0; // disable
                ConnectedStatus::net4g_state = 0;
            }
        } else {
            net4g_model_ = 0; // disable
            net4g_ip_addr_ = "";
            ConnectedStatus::net4g_state = 0;
        }
    } else {
        net4g_model_ = 0; // disable
        ConnectedStatus::net4g_state = 0;
    }
}

void NetworkConfig::ReadStaConfigInfo(std::string &sta_net_ssid, std::string &sta_net_pwd) {
    std::ifstream file("/data/cfg/wifi/wpa_supplicant.conf");
    std::string line;
    std::string ssid;
    std::string pwd;
    if (file.is_open()) {
        while (std::getline(file, line)) {
            LOGD("1  line: %s", line.c_str());
            if (line.find("ssid=\"") != std::string::npos) {
                LOGD("2  line: %s", line.c_str());
                ssid = ParseStrToStaInfo(line, "ssid");
            } else if (line.find("psk=\"") != std::string::npos) {
                LOGD("3  line: %s", line.c_str());
                pwd = ParseStrToStaInfo(line, "psk");
            }
            // If both ssid and psk are found, you can break the loop
            if (ssid.empty() == false && pwd.empty() == false) {
                LOGI("wpa_supplicant.conf find: ssid[%s],pwd[%s]", ssid.c_str(), pwd.c_str());
                sta_net_ssid = ssid.c_str();
                sta_net_pwd = pwd.c_str();
                break;
            }
        }
        file.close();
    } else {
        LOGE("Unable to open file: /data/cfg/wifi/wpa_supplicant.conf");
        sta_net_ssid = "";
        sta_net_pwd = "";
    }
}

bool NetworkConfig::IsExist4GNet(const std::string &net_name) {
    std::string cmd = "route -n | grep '" + net_name + "' | grep 'UG' | awk '{print $5}'";
    FILE *fd = popen(cmd.c_str(), "r");

    if (fd == NULL) {
        LOGE("open cmd null");
        return false;
    }

    char buff[1024] = {0};
    if (fgets(buff, sizeof(buff), fd) != NULL) {
        std::string str_line = buff;
        LOGE("str_line %s:%d", str_line.c_str(), str_line.length());
        if (!str_line.empty()) {
            return true;
        }
    }
    fclose(fd);
    return false;
}

std::string NetworkConfig::ParseStrToStaInfo(const std::string &str_line, const std::string &key) {
    if (str_line.empty()) {
        return "";
    }

    size_t start_pos = str_line.find(key + "=\"");
    if (start_pos == std::string::npos) {
        return "";
    }
    start_pos += key.length() + 2;
    size_t length = str_line.length();

    return str_line.substr(start_pos, length - start_pos - 1);
}

void NetworkConfig::SendUIEvent() {
    // 控制屏显发送次数
    static int old_wlan0_model = -1;
    static int old_4g_model = -1;

    static int send_wlan0_cnt = 0;
    static int send_4g_cnt = 0;

    send_wlan0_cnt++;
    send_4g_cnt++;

    if (old_wlan0_model != netWlan0_model_) {
        send_wlan0_cnt = 0;
        old_wlan0_model = netWlan0_model_;
    }
    if (old_4g_model != net4g_model_) {
        send_4g_cnt = 0;
        old_4g_model = net4g_model_;
    }

    if (send_wlan0_cnt > 600) {
        send_wlan0_cnt = 0;
    }

    if (send_4g_cnt > 600) {
        send_4g_cnt = 0;
    }

    if (send_wlan0_cnt == 0) {
        if (netWlan0_model_ == 0) {
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
            EventBusService::Instance()->SendEvent(EV_WIFI_AP_CREATE_SUCCESS);
        } else if (netWlan0_model_ == 1) {
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
        } else {
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
        }
    }

    if (send_4g_cnt == 0) {
        if (net4g_model_ == 0) {
            EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);
        } else {
            EventBusService::Instance()->SendEvent(EV_4G_CONNECTED);
        }
    }
}