#include "network_config.h"
#include "event_service.h"
#include "system_utils.h"
#include "date_time.h"

#include "machine_info.h"
#include "connect_status.h"
#include "model_manager.h"
#include "ld_ble_protocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <bits/types.h>
#include <fstream>
#include <regex>

static std::string GetSn() {
    return MachineInfo::dev_sn;
}

static void SendConnectSrting(int result) {
    nlohmann::json root;
    root["state"] = result;
    auto ble_obj = ModelManager::Instance()->BleModel();
    if (ble_obj) {
        std::string json_string = root.dump();
        ble_obj->PubData(LdBleByteCmd::LD_BLE_CMD_DISTRIBUTION_NETWORK, (char *)json_string.c_str(), json_string.size());
    }
}

// 字符转义处理
static std::string EscapeSpecialChars(const std::string& input) {
    std::string result;
    for (char c : input) {
        if (c == '$' || c == '"' || c == '\\' || c == '`') {
            result += '\\';
        }
        result += c;
    }
    return result;
}

NetworkConfig *NetworkConfig::instance_ = nullptr;
std::mutex NetworkConfig::instance_mutex_;
NetworkConfig::NetworkConfig() {
    ld4g_module_manager_.RegisterOpt4GFdCallback([this](bool flag) -> bool {
        LOGD("---------------------ld4g_module_manager_.RegisterOpt4GFdCallback[%d]",flag?1:0);
        return this->OpenOrClose4GFd(flag);
    });
}

NetworkConfig::~NetworkConfig() {
    if (instance_) {
        delete instance_;
        instance_ = nullptr;
    }
}

bool NetworkConfig::OpenOrClose4GFd(bool bOpen)
{
    return sys_res_info_.Open4gFd(bOpen);
}

// 单例模式
NetworkConfig *NetworkConfig::Instance() {
    if (instance_ == nullptr) {
        instance_mutex_.lock();
        if (instance_ == nullptr) {
            instance_ = new NetworkConfig();
        }
        instance_mutex_.unlock();
    }
    return instance_;
}

void NetworkConfig::Init(/*BaseIot *iot*/) {
    //iot_ = iot;
    ld4g_module_manager_.SetIOTURL(MachineInfo::aws_iot_host());
    LOGD("-------------------------ld4g_module_manager_.SetIOTURL[%s]",MachineInfo::aws_iot_host().c_str());
    // 判断是否搭配4G，MGV600无4G
    std::string sn = GetSn();
    if (sn != "") {
        char capacity_cha = sn[7];
        switch(capacity_cha) {
            case 'D':
            case 'E':
            case 'F':
            case 'K':
            case 'L':
            case 'M':
                is_has_4g_ = true;
                break;
            case 'G':
                is_has_4g_ = false;
                break;
            default:
                is_has_4g_ = false;
                break;
        }
    }

    std::ifstream file("/data/cfg/wifi/wpa_supplicant.conf");
    std::string line;
    if (file.is_open()) {
        while (std::getline(file, line)) {
            LOGI("1  line: %s", line.c_str());
            if (line.find("ssid=\"") != std::string::npos) {
                LOGI("2  line: %s", line.c_str());
                net_sta_ssid_ = ParseStrToStaInfo(line, "ssid");
            } else if (line.find("psk=\"") != std::string::npos) {
                LOGI("3  line: %s", line.c_str());
                net_sta_pwd_ = ParseStrToStaInfo(line, "psk");
            }
            // If both ssid and psk are found, you can break the loop
            if (!net_sta_ssid_.empty() && !net_sta_pwd_.empty()) {
                break;
            }
        }
        file.close();
    } 

    if (thread_running_ == false) {
        thread_running_ = true;
        work_thread_ = std::thread(std::bind(&NetworkConfig::NetworkConfigThread, this));
    }
}

std::string NetworkConfig::ParseStrToStaInfo(const std::string &line, const std::string &key) {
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

void NetworkConfig::NetworkConfigThread(void) {
    LOGD("NetworkConfig::NetworkConfigThread");
    while (thread_running_) {
        if (is_distributing_net_) {
            DistributionNetCheck();
        }

        CheckNetworkState();

        SleepMs(200);
    }
}

int NetworkConfig::DistributionNet(const std::string& ssid, const std::string& pwd) {
    net_sta_ssid_ = ssid;
    net_sta_pwd_ = pwd;
    ConnectedStatus::wifi_state = 0;
    is_distributing_net_ = true;
    is_distributing_Flag_ = true;
    return 0;
}

void NetworkConfig::DistributionNetCheck() {
    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTING);

    Connect2StaNet(net_sta_ssid_, net_sta_pwd_);
    char ip_address[16] = "";
    int check_times_ = 0;
    bool is_connect_wifi = false;
    uint64_t distribut_start_time_ms = GetSystemTickMs();

    while (true) {
        LOGI("this is %d reconnect", ++check_times_);

        // 旧版本驱动没有check_wifi_connect 需要兼容旧版本代码
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
            LOGI("ip:%s get wifi connect event\n", ip_address);
            if (ip_address[0] != 0 && strncmp(ip_address, "169.254", 7) != 0) {
                SendConnectSrting(DISTRIBUT_NET_WIFI_CONFIG_OK);
                is_connect_wifi = true;
                break;
            }
        }

        int status = system("/data/bin/check_wifi_connect"); // 读取并解析log
        if (status != -1) {
            if (WIFEXITED(status)) {
                int ret = WEXITSTATUS(status);
                LOGD("wifi status[%d]", ret);
                if (ret == 0) {
                    LOGD("WIFI Connected Success, waiting for IP allocation");
                    if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
                        LOGI("ip:%s get wifi connect event\n", ip_address);
                        if (ip_address[0] != 0 && strncmp(ip_address, "169.254", 7) != 0) {
                            SendConnectSrting(DISTRIBUT_NET_WIFI_CONFIG_OK);
                            is_connect_wifi = true;
                            break;
                        }
                    }
                } else if (ret == 1) {
                    LOGE("WIFI Connected passwd incorrect");
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_FAIL);
                    EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_ERROR);
                    SendConnectSrting(DISTRIBUT_NET_ROUTE_ERROR);
                    break;
                } else if (ret == 2) {
                    LOGD("WIFI Connected passwd waiting...");
                }
            }
        }

        if (is_distributing_net_ && check_times_ >= 20) {
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_FAIL);
            EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_ERROR);
            SendConnectSrting(DISTRIBUT_NET_CONFIG_TIMEOT);
            break;
        }

        SleepMs(3000);
    }

    if (is_connect_wifi) {
        ResetMqtt();
        while (GetSystemTickMs() - distribut_start_time_ms < 3 * 60 * 1000) {
            if (ConnectedStatus::iot_state() == 1) {
                LOGI("loop time[%.2fs], distribut network success", (float) (GetSystemTickMs() - distribut_start_time_ms) / 1000);
                ConnectedStatus::wifi_state = 1;
                ConnectedStatus::wifi_sta_ipaddr = ip_address;
                ConnectedStatus::wifi_sta_ssid = net_sta_ssid_;
                EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_SUCCESS);
                SendConnectSrting(DISTRIBUT_NET_SUCCESS);
                wlan0_model_ = WM_STA;
                break;
            }
        }
    }

    is_distributing_net_ = false;
}

int NetworkConfig::Connect2StaNet(const std::string& ssid, const std::string& pwd) {
    std::string ssid_out = EscapeSpecialChars(ssid);
    std::string pwd_out = EscapeSpecialChars(pwd);
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "/data/bin/wifi_config -m sta -s \"%s\" -p \"%s\"", ssid_out.c_str(), pwd_out.c_str());
    LOGD("====== generated bash script to reset wifi into STA mode:[%s]", cmd);
    system(cmd);

    SleepMs(3000);
    Close4G();

    return 0;
}

int NetworkConfig::Connect2ApNet(bool is_rest_net) {
    return 0;
}

int NetworkConfig::Connect24GNet() {
    // 若4G已经在运行，直接返回，否则拉起4G
    if (is_has_4g_ == false) {
        return -1;
    }

    ld4g_module_manager_.Connect24GNet(); // 更新4G连接时间；

    LOGD("*****************connect to 4G***********");
    if (IsExist4GNet() == true) {
        LOGD("4G has open");
        return 0;
    }

    std::string net_4g_open_cmd = "ifconfig " + std::string(NET4G_NETWORK_INTERFACE) + " up";
    system(net_4g_open_cmd.c_str());
    system(SETUP_4G_CMD);

    int cnt = 0;
    while (1) {
        if (++cnt > 20) {
            LOGE("connect to 4G net timeout");
            return -2;
        }

        if (IsExist4GNet() == true) {
            LOGD("connect to 4G net success");
            return 0;
        }

        //sleep(1);
        SleepMs(1000);
    }

    return 0;
}

void NetworkConfig::CheckNetworkState() {
    if (is_distributing_net_) {
        return;
    }

    if(is_has_4g_)
    {
        LOGD("--------------------ld4g_module_manager_.Run() start------------------");
        ld4g_module_manager_.SetIOTConnect(ModelManager::Instance()->IotNetWorkModel()->IsConnected());
        ld4g_module_manager_.SetCurrNetModel(cur_net_model_);
        ld4g_module_manager_.Run();
        sys_res_info_.Set4GRSSI(ld4g_module_manager_.Get4GRSSI());
        LOGD("--------------------ld4g_module_manager_.Run() end------------------");
    }

    char ip_address[16] = "";
    WLAN0_MODE new_wlan0_mode = WM_NULL;
    USB0_MODE new_usb0_mode = UM_NULL;
    static int poor_signal_nums = 0;
    static int good_signal_nums = 0;
    if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true && ip_address[0] != 0) {
        if (strcmp(ip_address, "192.168.78.1") == 0) {
            new_wlan0_mode = WM_AP;
        } else if (strncmp(ip_address, "169.254", 7) != 0) {
            int wifi_rssi = GetWifiRssi();
            if (wifi_rssi < -58) {
                if (wlan0_model_ == WM_STA) {
                    poor_signal_nums++;
                    if (poor_signal_nums > 60 && PingAwsIotHost(WIFI_NETWORK_INTERFACE) == false) {
                        LOGD("current wifi quality is poor, need switch 4G, poor_signal_nums:%d,good_signal_nums:%d", poor_signal_nums,good_signal_nums);
                        new_wlan0_mode = WM_STA_POOR;
                        poor_signal_nums = 0;
                        good_signal_nums = 0;
                    } else {
                        new_wlan0_mode = WM_STA;
                    }
                    LOGD("wifi_rssi:%d, poor_signal_nums:%d,good_signal_nums:%d", wifi_rssi, poor_signal_nums, good_signal_nums);
                } else {
                    new_wlan0_mode = WM_STA_POOR;
                }
            } else {
                if (wlan0_model_ == WM_STA_POOR) {
                    good_signal_nums++;
                    if (good_signal_nums > 10 && PingAwsIotHost(WIFI_NETWORK_INTERFACE) == true) {
                        LOGD("current wifi quality is good, need switch wifi, poor_signal_nums:%d,good_signal_nums:%d", poor_signal_nums,good_signal_nums);
                        new_wlan0_mode = WM_STA;
                        poor_signal_nums = 0;
                        good_signal_nums = 0;
                    } else {
                        new_wlan0_mode = WM_STA_POOR;
                    }
                    LOGD("wifi_rssi:%d, poor_signal_nums:%d,good_signal_nums:%d", wifi_rssi, poor_signal_nums, good_signal_nums);
                } else {
                    new_wlan0_mode = WM_STA;
                }
            }
            // LOGD("wifi_rssi:%d, poor_signal_nums:%d", wifi_rssi, poor_signal_nums);
        }
    }

    switch (wlan0_model_) {
    case WM_NULL:
    case WM_AP:
    case WM_STA_POOR: {
        if (new_wlan0_mode == WM_STA) {
            // 连接到路由器 或弱网恢复
            LOGD("wlan0_model_ from %d to %d, ip:%s", wlan0_model_.load(), new_wlan0_mode, ip_address);
            Close4G();
            ResetMqtt();
        } else {
            if (usb0_model_ == UM_NULL) {
                LOGD("wlan0_model_:%d need open 4G", wlan0_model_.load());
                // 无网络，拉起4G
                if (Connect24GNet() == 0) {
                    ResetMqtt();
                }
            }
        }
        break;
    }
    case WM_STA: {
        if (new_wlan0_mode == WM_NULL || new_wlan0_mode == WM_AP || new_wlan0_mode == WM_STA_POOR) {
            LOGD("wlan0_model_ from %d to %d, need open 4G", wlan0_model_.load(), new_wlan0_mode);
            if (Connect24GNet() == 0) {
                ResetMqtt();
            }
        }
        break;
    }
    
    default:
        break;
    }

    if (wlan0_model_ != new_wlan0_mode) {
        LOGD("wlan0_model_ from %d to %d, ip:%s", wlan0_model_.load(), new_wlan0_mode, ip_address);
        if (wlan0_model_ == WM_STA) {
            // 1 -> 0/2/3 有网络到无网络或弱网
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
            ConnectedStatus::wifi_state = 0;
        } else if (new_wlan0_mode == WM_STA) {
            // 0or2 -> 1 无网络到有网络
            ConnectedStatus::wifi_state = 1;
            ConnectedStatus::wifi_sta_ipaddr = ip_address;
            ConnectedStatus::wifi_sta_ssid = net_sta_ssid_;
        }
        wlan0_model_ = new_wlan0_mode;
    }

    char ip_4g_address[16] = "";
    if (IsExist4GNet() == true) {
        SystemUtils::GetIp(ip_4g_address, "usb0", sizeof(ip_4g_address));
        new_usb0_mode = UM_4G;
    } else {
        new_usb0_mode = UM_NULL;
    }

    // LOGD("usb0_model_  usb0_model_:%d, new_usb0_mode:%d, ip:%s", usb0_model_.load(), new_usb0_mode, ip_4g_address);

    if (usb0_model_ != new_usb0_mode) {
        LOGD("usb0_model_ from %d to %d, ip:%s", usb0_model_.load(), new_usb0_mode, ip_4g_address);
        if (usb0_model_ == UM_4G) {
            EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);
        }
        ConnectedStatus::net4g_state = new_usb0_mode;
        usb0_model_ = new_usb0_mode;
    }

    NET_MODE new_net_mode = CNM_NULL;
    if (wlan0_model_ == WM_STA) {
        if (usb0_model_ == UM_4G) {
            LOGD("wifi & 4G don`t allow");
            Close4G();
        }
        new_net_mode = CNM_STA;
    } else if (usb0_model_ == UM_4G) {
        new_net_mode = CNM_4G;
    } else {
        new_net_mode = CNM_NULL;
    }
    if (cur_net_model_ != new_net_mode) {
        LOGD("cur_net_model_ from %d to %d", cur_net_model_.load(), new_net_mode);
        cur_net_model_ = new_net_mode;
    }
}

void NetworkConfig::ResetMqtt() {
    auto iot_model_obj = ModelManager::Instance()->IotNetWorkModel();
    if (iot_model_obj) {
        iot_model_obj->Stop();
        SleepMs(500);
        iot_model_obj->Start();
    }
}

void NetworkConfig::Close4G() {
    // TODO:测试存在指令关不掉4G网卡 分析调用wifi_config时会拉起4G
    if (is_has_4g_) {
        // 关闭4G网卡
        std::string net_4g_close_cmd = "ifconfig " + std::string(NET4G_NETWORK_INTERFACE) + " down";
        LOGD("*****************close 4g net**********");
        system(net_4g_close_cmd.c_str());

        int cnt = 0;
        while (IsExist4GNet() == true) {
            if (++cnt > 10) {
                LOGE("close 4G net failed");
                break;
            }

            system(net_4g_close_cmd.c_str());

            //sleep(1);
            SleepMs(2000);
        }
    }
}

bool NetworkConfig::IsExist4GNet() {
    std::string cmd = "route -n | grep '" + std::string(NET4G_NETWORK_INTERFACE) + "' | grep 'UG' | awk '{print $5}'";
    FILE *fd = popen(cmd.c_str(), "r");

    if (fd == NULL) {
        LOGE("open cmd null");
        return false;
    }

    char buff[1024] = {0};
    if (fgets(buff, sizeof(buff), fd) != NULL) {
        std::string str_line = buff;
        // LOGE("str_line[%d]:%s", str_line.size(), str_line.c_str());
        if (str_line.empty() == false) {
            fclose(fd);
            return true;
        }
    }

    fclose(fd);
    return false;
}

int NetworkConfig::GetWifiRssi() {
    std::string cmd = "iw dev wlan0 link";
    std::regex regex("signal: -(\\d+) dBm");
    FILE *fp;
    char buf[128];

    fp = popen(cmd.c_str(), "r");
    if (fp == nullptr) {
        LOGE("wlan0 popen failed");
        return 0;
    }

    while (fgets(buf, sizeof(buf), fp) != nullptr) {
        std::string line(buf);
        std::smatch iw_match;
        if (std::regex_search(line, iw_match, regex) && iw_match.size() > 1) {
            int rssi = -(std::stoi(iw_match[1].str()));
            pclose(fp);
            return rssi;
        }
    }

    pclose(fp);
    return 0;
}

bool NetworkConfig::PingAwsIotHost(const std::string &type) {
    if (MachineInfo::aws_iot_host() == "") {
        return false;
    }

    std::string ping_cmd = "ping -I " + type + " -c 10 -w 20 " + MachineInfo::aws_iot_host() + " &";
    LOGW("ping_cmd:%s", ping_cmd.c_str());

    std::regex error_regex("ping: bad address");
    std::smatch error_match;
    FILE* pipe = popen(ping_cmd.c_str(), "r");
    if (pipe == nullptr) {
        LOGE("ping %s popen failed", type.c_str());
        return false;
    }

    std::string output;
    char buffer[1024];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output += buffer;
        LOGD("buffer:%s", buffer);
    }
    if (output == "") {
        LOGE("ping no output, no result");
        pclose(pipe);
        return false;
    }

    if (std::regex_search(output, error_match, error_regex)) {
        LOGE("Error: %s", error_match[0].str());
        pclose(pipe);
        return false;
    }

    int packets_transmitted = 0, packets_received = 0, duplicates = 0;
    float packet_loss = 0.00, min_time = 0.00, avg_time = 0.00, max_time = 0.00;
    float packet_loss_standard = 30.00;
    if (ParsePingOutput(output, packets_transmitted, packets_received, duplicates, packet_loss, min_time, avg_time, max_time)) {
        LOGI("packets_transmitted:%d, packets_received:%d, duplicates:%d, packet_loss:%.2f", packets_transmitted, packets_received, duplicates, packet_loss);
        LOGI("round-trip times (min/avg/max):%.2fms,%.2fms,%.2fms", min_time, avg_time, max_time);
        if (packets_transmitted == 10 && packets_received >= 7 && packet_loss <= packet_loss_standard) {
            LOGD("network[%s] is ok", type.c_str());
            pclose(pipe);
            return true;
        }
    } else {
        LOGE("Failed to parse ping output.");
        pclose(pipe);
        return false;
    }

    pclose(pipe);
    return false;
}

bool NetworkConfig::ParsePingOutput(const std::string& output, int& packets_transmitted, int& packets_received, int& duplicates, float& packet_loss, float& min_time, float& avg_time, float& max_time) {
    std::smatch packets_match;
    size_t foundPos = output.find("duplicates");
    if (foundPos != std::string::npos) {
        std::regex packets_regex("([0-9]+) packets transmitted, ([0-9]+) packets received, ([0-9]+) duplicates, ([0-9]+)% packet loss");
        if (std::regex_search(output, packets_match, packets_regex)) {
            packets_transmitted = std::stoi(packets_match[1].str());
            packets_received = std::stoi(packets_match[2].str());
            duplicates = std::stof(packets_match[3].str());
            packet_loss = std::stof(packets_match[4].str());
        } else {
            LOGD("packets_regex error");
            return false;
        }
    } else {
        std::regex packets_regex("([0-9]+) packets transmitted, ([0-9]+) packets received, ([0-9]+)% packet loss");
        if (std::regex_search(output, packets_match, packets_regex)) {
            packets_transmitted = std::stoi(packets_match[1].str());
            packets_received = std::stoi(packets_match[2].str());
            packet_loss = std::stof(packets_match[3].str());
        } else {
            LOGD("packets_regex error");
            return false;
        }
    }

    std::regex times_regex("min/avg/max = ([0-9]+(?:\\.[0-9]+)?)/([0-9]+(?:\\.[0-9]+)?)/([0-9]+(?:\\.[0-9]+)?) ms");
    std::smatch times_match;

    if (std::regex_search(output, times_match, times_regex)) {
        min_time = std::stof(times_match[1].str());
        avg_time = std::stof(times_match[2].str());
        max_time = std::stof(times_match[3].str());
    } else {
        LOGD("times_regex error");
        return false;
    }

    return true;
}

int NetworkConfig::Check4GRegisterStatus() {
    SleepMs(1000); // 之前本函数运行大概耗时1秒。先加个延时，避免log过多。
    auto status = ld4g_module_manager_.Check4GRegisterStatus();
    LOGD("++++++++++++++++++++++++ ld4g_module_manager_.Check4GRegisterStatus() [%d]",status);
    // Check4GApnInfo();  // 这里只是输出一些信息，放到 ld4g_module_manager_ 去输出。
    return status;    
}