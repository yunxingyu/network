#include "network_config.h"
#include "event_service.h"
#include "system_utils.h"
#include "date_time.h"
#include "dev_shm.h"
#include "4g_setup_controller.h"

#include "machine_info.h"
#include "connect_status.h"
#include "model_manager.h"
#include "ld_ble_protocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <bits/types.h>
#include <fstream>
#include <regex>
#include <sstream>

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
        LOGD("ld4g_module_manager_.RegisterOpt4GFdCallback[%d]",flag?1:0);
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
    ld4g_module_manager_.SetIOTURL(MachineInfo::aws_iot_host());
    LOGD("ld4g_module_manager_.SetIOTURL[%s]",MachineInfo::aws_iot_host().c_str());

    ModProductInfoFb product_info;
    DevShmObj::dev_mod_shm.GetModByID(MOD_ID_PRODUCT_INFO_FB, &product_info);
    is_has_4g_ = product_info.is_support_4g;
    LOGD("is_has_4g_:%d", is_has_4g_);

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
    LDSpace::FourGSetupController::Instance()->Start4G(NET4G_NETWORK_INTERFACE);
    while (thread_running_) {
        if (is_distributing_net_) {
            DistributionNetCheck();
        }

        CheckNetworkState();

        SleepMs(200);
    }
}

int NetworkConfig::DistributionNet(const std::string& ssid, const std::string& pwd) {
    {
        // 先更新参数并递增序号：正在执行的旧流程会在下一次检查时退出，避免新请求被吞掉
        std::lock_guard<std::mutex> lock(net_sta_mutex_);
        net_sta_ssid_ = ssid;
        net_sta_pwd_ = pwd;
        ++distribution_seq_;
        ConnectedStatus::wifi_state = 0;
        is_distributing_net_ = true;
        is_distributing_Flag_ = true;
    }
    LOGI("new distribution request, ssid:[%s], seq:%u", ssid.c_str(), distribution_seq_.load());
    return 0;
}

uint32_t NetworkConfig::SnapshotDistributionRequest(std::string& ssid, std::string& pwd) {
    std::lock_guard<std::mutex> lock(net_sta_mutex_);
    ssid = net_sta_ssid_;
    pwd = net_sta_pwd_;
    return distribution_seq_.load();
}

void NetworkConfig::FinishDistribution(uint32_t seq) {
    std::lock_guard<std::mutex> lock(net_sta_mutex_);
    if (distribution_seq_.load() != seq) {
        LOGI("distribution request[%u] superseded by[%u], keep distributing", seq, distribution_seq_.load());
        return;
    }
    is_distributing_net_ = false;
}

void NetworkConfig::DistributionNetCheck() {
    std::string ssid;
    std::string pwd;
    uint32_t seq = SnapshotDistributionRequest(ssid, pwd);
    if (distribution_seq_.load() != seq) {
        // 快照后、开始执行前又来了新请求，直接让位，避免先连一次旧 SSID
        LOGI("distribution request[%u] superseded by[%u], skip stale request", seq, distribution_seq_.load());
        return;
    }

    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTING);

    Connect2StaNet(ssid, pwd);
    char ip_address[16] = "";
    int check_times_ = 0;
    bool is_connect_wifi = false;
    uint64_t distribut_start_time_ms = GetSystemTickMs();

    while (true) {
        // 配网期间又收到新请求：放弃当前流程，由 NetworkConfigThread 用新参数重新执行
        if (distribution_seq_.load() != seq) {
            LOGI("distribution request[%u] superseded by[%u], abort current flow", seq, distribution_seq_.load());
            return;
        }

        LOGI("this is %d reconnect", ++check_times_);

        // 旧版本驱动没有check_wifi_connect 需要兼容旧版本代码
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
            LOGI("ip:%s get wifi connect event\n", ip_address);
            if (ip_address[0] != 0 && strncmp(ip_address, "169.254", 7) != 0) {
                if (distribution_seq_.load() != seq) {
                    LOGI("distribution request[%u] superseded by[%u], abort before reply", seq, distribution_seq_.load());
                    return;
                }
                SendConnectSrting(DISTRIBUT_NET_WIFI_CONFIG_OK);
                is_connect_wifi = true;
                break;
            }
        }

        int status = system("/data/bin/check_wifi_connect"); // 读取并解析log

        // system() 执行期间可能收到新请求：ret==1/0 分支会直接回包并 break，
        // 必须在分支内任何 SendEvent/SendConnectSrting 之前拦截，否则旧请求的结果会错配给新请求
        if (distribution_seq_.load() != seq) {
            LOGI("distribution request[%u] superseded by[%u], abort before reply", seq, distribution_seq_.load());
            return;
        }

        if (status != -1) {
            if (WIFEXITED(status)) {
                int ret = WEXITSTATUS(status);
                LOGD("wifi status[%d]", ret);
                if (ret == 0) {
                    LOGD("WIFI Connected Success, waiting for IP allocation");
                    if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
                        LOGI("ip:%s get wifi connect event\n", ip_address);
                        if (ip_address[0] != 0 && strncmp(ip_address, "169.254", 7) != 0) {
                            if (distribution_seq_.load() != seq) {
                                LOGI("distribution request[%u] superseded by[%u], abort before reply", seq, distribution_seq_.load());
                                return;
                            }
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

        if (distribution_seq_.load() != seq) {
            LOGI("distribution request[%u] superseded by[%u], abort before reply", seq, distribution_seq_.load());
            return;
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
            if (distribution_seq_.load() != seq) {
                LOGI("distribution request[%u] superseded by[%u], abort waiting iot", seq, distribution_seq_.load());
                return;
            }
            if (ConnectedStatus::iot_state() == 1) {
                LOGI("loop time[%.2fs], distribut network success", (float) (GetSystemTickMs() - distribut_start_time_ms) / 1000);
                ConnectedStatus::wifi_state = 1;
                ConnectedStatus::wifi_sta_ipaddr = ip_address;
                ConnectedStatus::wifi_sta_ssid = ssid;
                EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_SUCCESS);
                SendConnectSrting(DISTRIBUT_NET_SUCCESS);
                wlan0_model_ = WM_STA;
                // 配网成功：复位弱网/瞬断计数与4G防抖时间戳，避免历史脏状态导致刚配网成功又被切回4G
                poor_signal_nums_ = 0;
                good_signal_nums_ = 0;
                wifi_disconnect_nums_ = 0;
                last_4g_connect_time_ms_ = 0;
                break;
            }
            SleepMs(10);
        }
    }

    FinishDistribution(seq);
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
        LOGD("connect to 4G net success");
        return 0;
    }
    
    if (!LDSpace::FourGSetupController::Instance()->BringInterfaceUp(NET4G_NETWORK_INTERFACE)) {
        LOGE("Connect24GNet: bringInterfaceUp(%s) failed", NET4G_NETWORK_INTERFACE);
        return -1;
    }

    if (!LDSpace::FourGSetupController::Instance()->ConfigureApn()) {
        LOGW("Connect24GNet: configureApn() failed, continue without APN config");
    }

    if (!LDSpace::FourGSetupController::Instance()->StartDhcpClient(NET4G_NETWORK_INTERFACE)) {
        LOGE("Connect24GNet: startDhcpClient(%s) failed", NET4G_NETWORK_INTERFACE);
        return -1;
    }

    LOGD("*****************Open 4G device (via API) success ***********");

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

    if (is_has_4g_) {
        ld4g_module_manager_.SetIOTConnect(ModelManager::Instance()->IotNetWorkModel()->IsConnected());
        ld4g_module_manager_.SetCurrNetModel(cur_net_model_);
        ld4g_module_manager_.Run();
        sys_res_info_.Set4GRSSI(ld4g_module_manager_.Get4GRSSI());
    }

    char ip_address[16] = "";
    WLAN0_MODE new_wlan0_mode = WM_NULL;
    USB0_MODE new_usb0_mode = UM_NULL;
    static uint64_t last_connect_time_ms = GetSystemTickMs();
    static uint8_t no_net_times = 0;
    static uint32_t check_time = CHECK_WIFI_TIME;
    static bool connected = false;
    static int wifi_rssi = 0;
    static size_t ping_count = 0;
    // AP 模式下 wlan0 是热点，iw dev wlan0 link 输出 Not connected（connected=false, rssi=0），
    // 原来把 WM_AP 判定放在 connected && rssi!=0 分支里永远进不去；这里先按热点固定地址识别。
    if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true &&
        ip_address[0] != 0 && strcmp(ip_address, "192.168.78.1") == 0) {
        new_wlan0_mode = WM_AP;
    }
    bool get_ret = GetWifiInfo(connected, wifi_rssi);
    if (new_wlan0_mode == WM_NULL && get_ret && connected && wifi_rssi != 0) {
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true && ip_address[0] != 0) {
            if (strcmp(ip_address, "192.168.78.1") == 0) {
                new_wlan0_mode = WM_AP;
            } else if (strncmp(ip_address, "169.254", 7) != 0) {
                // TODO:检测本地网关，驱动实现，iot节点停止检测
                // CheckLocalNetworkConnection();

                static int last_wifi_rssi = -1;
                if (wifi_rssi < WIFI_POOR_RSSI_THRESHOLD) {
                    if (last_wifi_rssi != wifi_rssi) {
                        LOGD("wifi_rssi:%d", wifi_rssi);
                    }
                    if (wlan0_model_ == WM_STA) {
                        poor_signal_nums_++;
                        if (poor_signal_nums_ > POOR_WIFI_RSSI_TIMES) {
                            // WiFi RSSI异常、PING通，再判断MQTT连接是否成功，失败切4G
                            bool is_wifi_ping_aws = WifiPingAwsIotHost();
                            bool is_iot_connected = ModelManager::Instance()->IotNetWorkModel()->IsConnected();
                            LOGD("current wifi quality is poor, need switch 4G, poor_signal_nums_:%d,good_signal_nums_:%d, is_wifi_ping_aws:%d, is_iot_connected:%d", 
                                poor_signal_nums_.load(),good_signal_nums_.load(),is_wifi_ping_aws ? 1 :0,is_iot_connected ? 1 : 0);
                            if (!is_wifi_ping_aws || (is_wifi_ping_aws && !is_iot_connected)) {
                                new_wlan0_mode = WM_STA_POOR;
                                poor_signal_nums_ = 0;
                                good_signal_nums_ = 0;
                                LOGD("new_wlan0_mode = WM_STA_POOR");
                            } else {
                                new_wlan0_mode = WM_STA; 
                                LOGD("new_wlan0_mode = WM_STA");
                            }
                        } else {
                            new_wlan0_mode = WM_STA;
                            LOGD("new_wlan0_mode = WM_STA");
                        }
                        LOGD("wifi_rssi:%d, poor_signal_nums_:%d,good_signal_nums_:%d", wifi_rssi, poor_signal_nums_.load(), good_signal_nums_.load());
                    } else if (wlan0_model_ == WM_NULL || wlan0_model_ == WM_AP) {
                        // TODO:修复开机信号强度就低于-58,但网络状况较好也无法切换到WiFi的场景（rssi<-60,一直为4G）
                        new_wlan0_mode = WM_STA;
                    } else {
                        // TODO:判断为弱网后,rssi小于-60情景,网络也有可能是能用的,rssi仅作为参考，具体以ping结果为准
                        // 防抖机制,五分钟内禁止4g -> wifi切换
                        if (last_4g_connect_time_ms_ == 0 || (last_4g_connect_time_ms_ != 0 && GetSystemTickMs() - last_4g_connect_time_ms_ > CONNECT_4G_TIMEOUT_MS)) {
                            last_4g_connect_time_ms_ = 0;
                            // 4G切WiFi，WiFi RSSI持续稳定、PING连续五次通过丢包率0，切回WiFi
                            if (WifiPingAwsIotHost()) {
                                ping_count ++;
                            } else {
                                ping_count = 0;
                            }
                            const size_t PING_COUNT = 5;
                            if (ping_count == PING_COUNT) {
                                LOGD("wifi_rssi < -69 Wifi ping AwsIotHost success! 4G -> wifi poor_signal_nums_:%d,good_signal_nums_:%d", poor_signal_nums_.load(),good_signal_nums_.load());
                                new_wlan0_mode = WM_STA;
                                poor_signal_nums_ = 0;
                                good_signal_nums_ = 0;
                                no_net_times = 0;
                                ping_count = 0;
                            } else {
                                new_wlan0_mode = WM_STA_POOR;
                                LOGW("wifi_rssi < -69 new_wlan0_mode = WM_STA_POOR ping_count[%lu]",ping_count);
                            }
                        } else {
                            new_wlan0_mode = WM_STA_POOR;
                            LOGW("wifi_rssi < -69 last_4g_connect_time_ms_[%lu] GetSystemTickMs() - last_4g_connect_time_ms_[%lu]",
                                last_4g_connect_time_ms_,GetSystemTickMs() - last_4g_connect_time_ms_);
                        }
                    }
                } else {
                    if (wlan0_model_ == WM_STA_POOR) {
                        good_signal_nums_++;
                        if (good_signal_nums_ > GOOD_WIFI_RSSI_TIMES) {
                            // 防抖机制,五分钟内禁止4g -> wifi切换
                            if (last_4g_connect_time_ms_ == 0 || (last_4g_connect_time_ms_ != 0 && GetSystemTickMs() - last_4g_connect_time_ms_ > CONNECT_4G_TIMEOUT_MS)) {
                                last_4g_connect_time_ms_ = 0;
                                // 4G切WiFi，WiFi RSSI持续稳定、PING连续五次通过丢包率0，切回WiFi
                                if (WifiPingAwsIotHost()) {
                                    ping_count ++;
                                } else {
                                    ping_count = 0;
                                }
                                const size_t PING_COUNT = 5;
                                if (ping_count == PING_COUNT) {
                                    LOGD("wifi_rssi > -69 Wifi ping AwsIotHost success! 4G -> wifi poor_signal_nums_:%d,good_signal_nums_:%d", poor_signal_nums_.load(),good_signal_nums_.load());
                                    new_wlan0_mode = WM_STA;
                                    poor_signal_nums_ = 0;
                                    good_signal_nums_ = 0;
                                    no_net_times = 0;
                                    ping_count = 0;
                                } else {
                                    new_wlan0_mode = WM_STA_POOR;
                                    LOGW("wifi_rssi > -69 new_wlan0_mode = WM_STA_POOR ping_count[%lu]",ping_count);
                                }
                            } else {
                                new_wlan0_mode = WM_STA_POOR;
                                LOGW("wifi_rssi > -69 last_4g_connect_time_ms_[%lu] GetSystemTickMs() - last_4g_connect_time_ms_[%lu]",
                                    last_4g_connect_time_ms_,GetSystemTickMs() - last_4g_connect_time_ms_);
                            }
                        } else {
                            new_wlan0_mode = WM_STA_POOR;
                        }
                        LOGD("wifi_rssi:%d, poor_signal_nums_:%d,good_signal_nums_:%d", wifi_rssi, poor_signal_nums_.load(), good_signal_nums_.load());
                    } else {
                        if (last_4g_connect_time_ms_ != 0) {
                            new_wlan0_mode = WM_STA_POOR; 
                            LOGD("good rssi but recently on 4G, new_wlan0_mode = WM_STA_POOR, last_4g_connect_time_ms_:%lu", last_4g_connect_time_ms_);
                        } else {
                            new_wlan0_mode = WM_STA;
                            // LOGD("new_wlan0_mode = WM_STA");
                            if (GetSystemTickMs() - last_connect_time_ms >= check_time) {
                                // 智能检测 首先判断ping ping不通间隔时间调整到30秒 ping通的话间隔时间调整到3分钟
                                if (PingAwsIotHost(WIFI_NETWORK_INTERFACE, MachineInfo::aws_iot_host(), 4, 1, 75.00, 5) == false) {
                                    if (++no_net_times >= WIFI_NO_NET_TIMES) {
                                        new_wlan0_mode = WM_STA_POOR;
                                        no_net_times = 0;
                                    }
                                    check_time = CHECK_WIFI_TIME;
                                } else {
                                    no_net_times = 0;
                                    check_time = STA_CHECK_WIFI_TIME;
                                }

                                last_connect_time_ms = GetSystemTickMs();
                            }
                        }
                    }
                }
                last_wifi_rssi = wifi_rssi;
                // LOGD("wifi_rssi:%d,4g_rssi:%d, poor_signal_nums_:%d", wifi_rssi, sys_info_.rssi_info.four_g_rssi, poor_signal_nums_.load());
            }
        }
    }
    
    // 防抖：当前在WM_STA(已连上WiFi)但本轮未能确认有效WiFi状态(iw读取失败/无IP/169.254)时，
    // 边缘信号下"iw dev wlan0 link"会偶发返回"Not connected"，单次瞬断不应直接切4G。
    // 连续 WIFI_DISCONNECT_TIMES 次都读不到，才认定真断开，允许后续 WM_STA 分支拉起4G。
    if (wlan0_model_ == WM_STA) {
        if (new_wlan0_mode == WM_STA || new_wlan0_mode == WM_STA_POOR || new_wlan0_mode == WM_AP) {
            wifi_disconnect_nums_ = 0;
        } else {
            // new_wlan0_mode == WM_NULL：本轮没能确认WiFi STA有效
            wifi_disconnect_nums_++;
            if (wifi_disconnect_nums_ < WIFI_DISCONNECT_TIMES) {
                new_wlan0_mode = WM_STA;   // 防抖窗口内保持WiFi，避免抖动切4G
                LOGD("wifi state uncertain, hold WM_STA, wifi_disconnect_nums_:%d/%d",
                     wifi_disconnect_nums_.load(), WIFI_DISCONNECT_TIMES);
            } else {
                LOGW("wifi disconnect confirmed after %d times, allow switch to 4G", wifi_disconnect_nums_.load());
                wifi_disconnect_nums_ = 0;
                // new_wlan0_mode保持WM_NULL，后续switch(WM_STA)分支会开4G
            }
        }
    } else {
        wifi_disconnect_nums_ = 0;
    }

    bool is_exit_4g = IsExist4GNet();   // 4G是否存在
    int register_status = -1;           // 4G注册状态,前后统一用单一变量判断,避免状态漏掉
    if (is_exit_4g) {
        register_status = Check4GRegisterStatus();
    }

    switch (wlan0_model_) {
    case WM_NULL:
    case WM_AP:
    case WM_STA_POOR: {
        if (new_wlan0_mode == WM_STA) {
            // 连接到路由器 或弱网恢复
            LOGD("wlan0_model_ from %d to %d, ip:%s", wlan0_model_.load(), new_wlan0_mode, ip_address);
            Close4G();
            // TODO:关闭4G后，要更新is_exit_4g和register_status
            is_exit_4g = IsExist4GNet();
            if (is_exit_4g) {
                register_status = Check4GRegisterStatus();
                LOGE("4G error still exist, is_exit_4g:%d, register_status:%d", is_exit_4g, register_status);
            }
            ResetMqtt();
        } else {
            if (usb0_model_ == UM_NULL) {
                LOGD("wlan0_model_:%d need open 4G", wlan0_model_.load());
                // 无网络，拉起4G，4g开启成功再切换网络
                if (Connect24GNet() == 0 && (register_status == 1 || register_status == 5)) {
                    ResetMqtt();
                    last_4g_connect_time_ms_ = GetSystemTickMs();
                } else {
                    LOGW("wlan0_model_[%d] register status[%d] connect 4G faild!", wlan0_model_.load(), register_status);
                }
            }
        }
        break;
    }
    case WM_STA: {
        if (new_wlan0_mode == WM_NULL || new_wlan0_mode == WM_AP || new_wlan0_mode == WM_STA_POOR) {
            LOGD("wlan0_model_ from %d to %d, need open 4G", wlan0_model_.load(), new_wlan0_mode);
            if (Connect24GNet() == 0 && (register_status == 1 || register_status == 5)) {
                ResetMqtt();
                last_4g_connect_time_ms_ = GetSystemTickMs();
            } else {
                LOGW("wlan0_model_[%d] register status[%d] connect 4G faild!", wlan0_model_.load(), register_status);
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
            if (new_wlan0_mode != WM_STA_POOR) {
                // 1 -> 0/2 有网络到无网络，弱网状态不关闭WiFi图标
                if (is_distributing_net_ == false) {
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
                }
                ConnectedStatus::wifi_state = 0;
            } else {
                // 弱网傻逼产品经理要改成常亮
                // evb_.SendEvent(EV_WIFI_STA_CONNECTING);
            }
        } else if (new_wlan0_mode == WM_STA) {
            // 0or2 -> 1 无网络到有网络
            ConnectedStatus::wifi_state = 1;
            ConnectedStatus::wifi_sta_ipaddr = ip_address;
            ConnectedStatus::wifi_sta_ssid = GetStaSsid();
        } else if (new_wlan0_mode == WM_AP) {
            // 进入 AP（未配网热点）模式：灭 WiFi 灯，避免常亮被误判为已连上路由器
            ConnectedStatus::wifi_state = 0;
            EventBusService::Instance()->SendEvent(EV_WIFI_CONFIG_RESET);
        }
        wlan0_model_ = new_wlan0_mode;
    }

    char ip_4g_address[16] = "";
    if (is_exit_4g && (register_status == 1 || register_status == 5)) {
        SystemUtils::GetIp(ip_4g_address, NET4G_NETWORK_INTERFACE, sizeof(ip_4g_address));
        new_usb0_mode = UM_4G;
    } else {
        new_usb0_mode = UM_NULL;
    }

    // LOGD("usb0_model_  usb0_model_:%d, new_usb0_mode:%d, ip:%s", usb0_model_.load(), new_usb0_mode, ip_4g_address);

    if (usb0_model_ != new_usb0_mode) {
        LOGD("usb0_model_ from %d to %d, ip:%s", usb0_model_.load(), new_usb0_mode, ip_4g_address);
        if (usb0_model_ == UM_4G) {
            EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);
            ConnectedStatus::net4g_state = new_usb0_mode;
        }
        usb0_model_ = new_usb0_mode;
    }

    NET_MODE new_net_mode = CNM_NULL;
    if (wlan0_model_ == WM_STA) {
        if (usb0_model_ == UM_4G) {
            LOGD("wifi & 4G don`t allow");
            Close4G();
        }
        new_net_mode = CNM_STA;
    } else if (wlan0_model_ == WM_STA_POOR) {
        new_net_mode = (usb0_model_ == UM_4G) ? CNM_4G : CNM_STA;
    } else if (usb0_model_ == UM_4G) {
        new_net_mode = CNM_4G;
    } else {
        new_net_mode = CNM_NULL;
    }
    if (cur_net_model_ != new_net_mode) {
        LOGD("cur_net_model_ from %d to %d", cur_net_model_.load(), new_net_mode);
        cur_net_model_ = new_net_mode;
    }

    UiLightCtl();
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
        LOGD("*****************close 4g net**********");
        LDSpace::FourGSetupController::Instance()->BringInterfaceDown(NET4G_NETWORK_INTERFACE);

        int cnt = 0;
        while (IsExist4GNet() == true) {
            if (++cnt > 10) {
                LOGE("close 4G net failed");
                break;
            }

            LDSpace::FourGSetupController::Instance()->BringInterfaceDown(NET4G_NETWORK_INTERFACE);

            //sleep(1);
            SleepMs(2000);
        }
    }
}

bool NetworkConfig::IsExist4GNet() {
    // 旧实现 route -n | grep usb0 | grep UG 只认"主表+带网关(UG标志)"的默认路由, 会漏判两类真实存在的4G默认路由:
    //   1) 无网关设备路由(udhcpc经default.script添加, 标志只有U没有UG);
    //   2) 非主表策略路由(route -n不显示)。
    // 漏判后果: 4G数据面已通却判定失败 -> usb0_model_恒UM_NULL、cur_net_model_误报CNM_STA,
    // Connect24GNet每轮重复拨号并20秒超时, 全部流量(含日志上传)静默走4G。
    // 现语义: 只要存在任何一条挂在4G网卡上的default路由(带不带网关、哪张路由表都算)即认为4G在网。
    std::string iface = NET4G_NETWORK_INTERFACE;
    std::string cmd =
        "ip route show table all 2>/dev/null | grep '^default' | grep -E 'dev " + iface + "( |$)' || "
        "ip route show 2>/dev/null | grep '^default' | grep -E 'dev " + iface + "( |$)'";
    FILE *pipe = popen(cmd.c_str(), "r");

    if (pipe == nullptr) {
        LOGE("IsExist4GNet: popen failed, cmd:[%s]", cmd.c_str());
        return false;
    }

    char buff[1024] = {0};
    bool exists = (fgets(buff, sizeof(buff), pipe) != nullptr && buff[0] != 0);

    if (pclose(pipe) == -1) {
        LOGE("IsExist4GNet: pclose failed");
    }

    // 仅在探测结果变化时打印一次, 用于对齐"4G路由出现/消失"与状态机切换的时间线, 正常稳态不刷屏
    static std::atomic<bool> last_exist{false};
    if (exists != last_exist.load()) {
        std::string route_line(buff);
        while (!route_line.empty() && (route_line.back() == '\n' || route_line.back() == '\r')) {
            route_line.pop_back();
        }
        if (exists) {
            LOGD("IsExist4GNet: 4G default route found: [%s]", route_line.c_str());
        } else {
            LOGD("IsExist4GNet: 4G default route lost");
        }
        last_exist.store(exists);
    }
    return exists;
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

bool NetworkConfig::GetWifiInfo(bool &connected, int &wifi_rssi) {
    std::string cmd = "iw dev wlan0 link";
    std::regex signal_regex("signal: -(\\d+) dBm");
    FILE *fp;
    char buf[128];
    std::string output;

    fp = popen(cmd.c_str(), "r");
    if (fp == nullptr) {
        LOGE("wlan0 popen failed");
        connected = false;
        wifi_rssi = 0;
        return false;
    }

    // 读取所有输出
    while (fgets(buf, sizeof(buf), fp) != nullptr) {
        output += buf;
    }
    pclose(fp);
    // LOGI("output:%s", output.c_str());

    // 检查是否包含 "Not connected"
    if (output.find("Not connected") != std::string::npos) {
        connected = false;
        wifi_rssi = 0;
        return true;
    }

    // 如果连接，解析信号强度
    std::smatch signal_match;
    if (std::regex_search(output, signal_match, signal_regex) && signal_match.size() > 1) {
        connected = true;
        wifi_rssi = -(std::stoi(signal_match[1].str()));
        return true;
    }

    // 如果既没有"Not connected"也没有信号强度信息，认为未连接
    connected = false;
    wifi_rssi = 0;
    return true;
}

bool NetworkConfig::ParsePingOutput(const std::string& output, int& packets_transmitted, int& packets_received, int& duplicates, float& packet_loss, float& min_time, float& avg_time, float& max_time) {
    std::smatch packets_match;
    size_t foundPos = output.find("duplicates");
    if (foundPos != std::string::npos) {
        // 丢包率可能是小数（如 14.2857%），只匹配整数会导致解析失败误判断网
        std::regex packets_regex("([0-9]+) packets transmitted, ([0-9]+)(?: packets)? received, ([0-9]+) duplicates, ([0-9]+(?:\\.[0-9]+)?)% packet loss");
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
        std::regex packets_regex("([0-9]+) packets transmitted, ([0-9]+)(?: packets)? received, ([0-9]+(?:\\.[0-9]+)?)% packet loss");
        if (std::regex_search(output, packets_match, packets_regex)) {
            packets_transmitted = std::stoi(packets_match[1].str());
            packets_received = std::stoi(packets_match[2].str());
            packet_loss = std::stof(packets_match[3].str());
        } else {
            LOGD("packets_regex error");
            return false;
        }
    }

    std::regex times_regex("(?:rtt )?min/avg/max(?:/mdev)? = ([0-9]+(?:\\.[0-9]+)?)/([0-9]+(?:\\.[0-9]+)?)/([0-9]+(?:\\.[0-9]+)?)(?:/[0-9]+(?:\\.[0-9]+)?)? ms");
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
    auto status = ld4g_module_manager_.Check4GRegisterStatus();
    // LOGD("ld4g_module_manager_.Check4GRegisterStatus() [%d]",status);
    return status;
}

bool NetworkConfig::PingAwsIotHost(const std::string &type, const std::string &host, uint8_t cnt, uint8_t recv, float loss, uint8_t time) {
    if (host == "") {
        return false;
    }

    // std::string ping_cmd = "ping -4 -I " + type + " -c 10 -w 15 " + iot_->GetAwsIotHost() + " &";
    std::string ping_cmd = "";
    // 不能带 & 后台执行：pclose 只等 shell，ping 仍在后台时多笔 ping 的输出存在交叉的可能，
    // 现场出现过 -c 5 输出 7 个包、-c 10 输出 11 个包，发包数不可信
    if (type == WIFI_NETWORK_INTERFACE) {
        ping_cmd = "ping -4 -I " + type + " -c " + std::to_string(cnt) + " -w " + std::to_string(time) + " " + host;
    } else if (type == NET4G_NETWORK_INTERFACE) {
        ping_cmd = "ping -I " + type + " -c " + std::to_string(cnt) + " -w " + std::to_string(time) + " " + host;
    } else {
        return false;
    }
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

    // TODO:测试
    // std::string output = "buffer:10 packets transmitted, 9 packets received, 2 duplicates, 10% packet loss";
    // std::string output = "buffer:10 packets transmitted, 9 packets received, 10% packet loss";

    if (std::regex_search(output, error_match, error_regex)) {
        LOGE("Error: %s", error_match[0].str());
        pclose(pipe);
        return false;
    }

    int packets_transmitted = 0, packets_received = 0, duplicates = 0;
    float packet_loss = 0.00, min_time = 0.00, avg_time = 0.00, max_time = 0.00;
    float avg_time_standard = 1000.00; // 平均延迟阈值1000ms以下 解决能ping通但实际连接失败情况
    // float packet_loss_standard = 30.00;
    if (ParsePingOutput(output, packets_transmitted, packets_received, duplicates, packet_loss, min_time, avg_time, max_time)) {
        LOGI("packets_transmitted:%d, packets_received:%d, duplicates:%d, packet_loss:%.2f", packets_transmitted, packets_received, duplicates, packet_loss);
        LOGI("round-trip times (min/avg/max):%.2fms,%.2fms,%.2fms", min_time, avg_time, max_time);
        if (packets_transmitted != cnt) {
            LOGW("ping transmitted[%d] != cnt[%d], -w deadline may have truncated sending", packets_transmitted, cnt);
        }
        // 弱网下 -w 超时可能先于 -c 触发，packets_transmitted 会小于 cnt，不能强等发包数
        if (packets_transmitted > 0 && packets_received >= recv && packet_loss <= loss && avg_time <= avg_time_standard) {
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

// 维护自检4G检测：RSSI + ping云端(4发1收即算通，不看丢包率)
void NetworkConfig::MaintenanceCheck4G(Check4GResult &result) {
    result.ping_result = false;
    result.rssi_result = false;
    result.four_g_rssi = -2; // 无效值，落在自检判定区间[-109,-51]外

    if (!is_has_4g_) {
        LOGW("maintenance check 4g: no 4g module, quick fail");
        return;
    }

    // RSSI已是dBm(-113+csq*2)，未知(-1)/无效(-2)天然落在判定区间外
    int rssi = ld4g_module_manager_.Get4GRSSI();
    result.four_g_rssi = rssi;
    result.rssi_result = (rssi >= -109 && rssi <= -51);

    // 绑定4G网卡ping云端：cnt=4, recv=1(有包即通), loss=100(关闭丢包率判定), 5s超时
    result.ping_result = PingAwsIotHost(NET4G_NETWORK_INTERFACE, MachineInfo::aws_iot_host(), 4, 1, 100.0f, 5);
}

bool NetworkConfig::WifiPingAwsIotHost() {
    int check_times = 2;
    int index = 0;
    while (index < check_times) {
        if (index == 0) {
            if (PingAwsIotHost(WIFI_NETWORK_INTERFACE, MachineInfo::aws_iot_host(), 5, 3, 40.00, 10) == true) {
                return true;
            }
        } else if (index == 1) {
            if (PingAwsIotHost(WIFI_NETWORK_INTERFACE, MachineInfo::aws_iot_host()) == true) {
                return true;
            }
        }
        index++;
    }
    return false;
}

bool NetworkConfig::CheckLocalNetworkConnection() {
    uint64_t start_time_ms = GetSystemTickMs();
    uint64_t check_time_ms = 5 * 1000;

    // 第一步：检测本地网络连接（获取IP地址）
    char ip_address[16] = "";
    bool has_local_network = false;
    bool has_default_gateway = false;

    while (GetSystemTickMs() - start_time_ms < check_time_ms) {
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
            if (ip_address[0] != 0 && strncmp(ip_address, "169.254", 7) != 0 && strcmp(ip_address, "192.168.78.1") != 0) {
                has_local_network = true;
                // 第二步：检测是否有默认网关
                has_default_gateway = CheckRoute();
                if (has_default_gateway) {
                    break;
                }
            }
        }
        SleepMs(100);
    }

    // 未连接到路由器
    if (has_local_network == false) {
        LOGD("No local network connection detected");
        return false;
    }

    // 连接到路由器但未设置默认网关
    if (has_default_gateway == false) {
        LOGD("Connected to router but no default gateway found, kill udhcpc");
        std::string cmd = "killall udhcpc";
        system(cmd.c_str());
    } else {
        // LOGD("Connected to router and default gateway found");
        return true;
    }

    has_local_network = false;
    has_default_gateway = false;
    start_time_ms = GetSystemTickMs();

    while (GetSystemTickMs() - start_time_ms < check_time_ms) {
        if (SystemUtils::GetIp(ip_address, WIFI_NETWORK_INTERFACE, sizeof(ip_address)) == true) {
            if (ip_address[0] != 0 && strncmp(ip_address, "169.254", 7) != 0 && strcmp(ip_address, "192.168.78.1") != 0) {
                has_local_network = true;
                has_default_gateway = CheckRoute();
                if (has_default_gateway) {
                    break;
                }
            }
        }
        SleepMs(100);
    }

    if (has_default_gateway == false) {
        LOGE("no default gateway");
    }

    // LOGD("has_local_network:%d, has_default_gateway:%d", has_local_network, has_default_gateway);
    return has_local_network && has_default_gateway;
}

bool NetworkConfig::CheckRoute() {
    // std::string cmd = "route -n | grep '^0\\.0\\.0\\.0'";
    std::string cmd = "route -n";
    FILE *fd = popen(cmd.c_str(), "r");
    
    if (fd == NULL) {
        LOGE("Failed to execute route command");
        return false;
    }
    
    char buff[1024] = {0};
    bool has_default_gateway = false;
    
    while (fgets(buff, sizeof(buff), fd) != NULL) {
        std::string route_line = buff;
        // LOGD("Default route found: %s", route_line.c_str());
        
        // 解析路由表行，提取网关地址
        std::istringstream iss(route_line);
        std::string destination, gateway, genmask, flags, metric, ref, use, iface;
        
        if (iss >> destination >> gateway >> genmask >> flags >> metric >> ref >> use >> iface) {
            if (destination == "0.0.0.0" && gateway != "0.0.0.0" && (flags.find('G') != std::string::npos) && iface == "wlan0") {
                // LOGD("Valid default gateway found: %s on interface %s", gateway.c_str(), iface.c_str());
                has_default_gateway = true;
                break; // 找到有效的默认网关就退出
            }
        }
    }
    
    pclose(fd);
    
    if (!has_default_gateway) {
        LOGD("No default gateway found");
        return false;
    }
    
    return true;
}

void NetworkConfig::UiLightCtl() {
    static int last_wlan0_mode = WM_NULL;
    static int last_usb0_mode = UM_NULL;
    static bool error_4G = false;
    static uint8_t no_net_times = 0;
    static uint64_t last_connect_time_ms = GetSystemTickMs();
    static int last_iot_state = 0;

    // LOGD("iot_connect:%d,wlan0_model_:%d,usb0_model_:%d,cur_net_model_:%d", iot_->IsConnected(),wlan0_model_.load(),usb0_model_.load(),cur_net_model_.load());

    if (ConnectedStatus::iot_state() == 1) {
        // 连上服务器
        switch (cur_net_model_) {
        case CNM_STA: {
            if (wlan0_model_ == WM_STA) {
                if (last_wlan0_mode != wlan0_model_) {
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                    SleepMs(50);
                    EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);
                    ConnectedStatus::wifi_state = wlan0_model_;
                    ConnectedStatus::net4g_state = 0;
                    LOGW("cur is wlan0");
                }
            }
            break;
        }
        case CNM_4G: {
            if (usb0_model_ == UM_4G) {
                if (last_usb0_mode != usb0_model_) {
                    EventBusService::Instance()->SendEvent(EV_4G_CONNECTED);
                    SleepMs(50);
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
                    ConnectedStatus::wifi_state = 0;
                    ConnectedStatus::net4g_state = usb0_model_;
                    LOGW("cur is usb0");
                }
            }
            break;
        }
        default: {
            LOGW("error");
            break;
        }
        }
        error_4G = false;
    } else {
        // 没有连上服务器
        switch (cur_net_model_) {
        case CNM_STA: {
            if (wlan0_model_ == WM_STA) {
                if (last_wlan0_mode != wlan0_model_) {
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
                    SleepMs(50);
                    EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);
                    LOGW("EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);");
                    ConnectedStatus::wifi_state = wlan0_model_;
                    ConnectedStatus::net4g_state = usb0_model_;
                    LOGW("cur is wlan0");
                }
            }
            if (GetSystemTickMs() - last_connect_time_ms >= CHECK_WIFI_TIME) {
                // 路由器无网络判断
                if (PingAwsIotHost(WIFI_NETWORK_INTERFACE, MachineInfo::aws_iot_host(), 4, 1, 75.00, 5) == false) {
                    if (++no_net_times >= WIFI_NO_NET_TIMES) {
                        no_net_times = 0;
                        EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTING);
                        ConnectedStatus::wifi_state = 3;
                        LOGW("cur is wlan0, no network, cur_net_model_:%d, cur_wlan0_mode_:%d, cur_usb0_mode_:%d", cur_net_model_.load(), wlan0_model_.load(), usb0_model_.load());
                    }
                } else {
                    no_net_times = 0;
                }
                last_connect_time_ms = GetSystemTickMs();
            }
            error_4G = false;
            break;
        }
        case CNM_4G: {
            if (usb0_model_ == UM_4G) {
                if (last_usb0_mode != usb0_model_) {
                    EventBusService::Instance()->SendEvent(EV_4G_CONNECTING); // 只要连不上iot就闪烁
                    SleepMs(50);
                    EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
                    ConnectedStatus::wifi_state = 0;
                    ConnectedStatus::net4g_state = 3;
                    LOGW("cur is usb0");
                }
            }
            error_4G = false;
            break;
        }
        default: {
            LOGW("error");
            if (is_has_4g_ && error_4G == false) {
                error_4G = true;
                EventBusService::Instance()->SendEvent(EV_4G_CONNECTING);
                SleepMs(50);
                EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
                ConnectedStatus::wifi_state = 0;
                ConnectedStatus::net4g_state = 3;
                LOGW("wlan0 & 4G error");
            }
            break;
        }
        }
    }

    bool cur_net_model_error = false;
    if (last_iot_state == 0 && ConnectedStatus::iot_state() == 1) {
        // TODO:添加mqtt首次连接成功处理逻辑，修复在使用4G或WiFi网络时，mqtt连接成功后，4G或WiFi图标为闪烁非常亮问题
        switch (cur_net_model_) {
        case CNM_STA: {
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_CONNECTED_SUCCESS);
            EventBusService::Instance()->SendEvent(EV_4G_DISCONNECTED);
            ConnectedStatus::wifi_state = 1;
            ConnectedStatus::net4g_state = 0;
            LOGW("cur is wlan0, cur_net_model_:%d, cur_wlan0_mode_:%d, cur_usb0_mode_:%d, mqtt first connected success", cur_net_model_.load(), wlan0_model_.load(), usb0_model_.load());
            break;
        }
        case CNM_4G: {
            EventBusService::Instance()->SendEvent(EV_4G_CONNECTED);
            EventBusService::Instance()->SendEvent(EV_WIFI_STA_DISCONNECTED);
            ConnectedStatus::wifi_state = 0;
            ConnectedStatus::net4g_state = 1;
            LOGW("cur is usb0, cur_net_model_:%d, cur_wlan0_mode_:%d, cur_usb0_mode_:%d, mqtt first connected success", cur_net_model_.load(), wlan0_model_.load(), usb0_model_.load());
            break;
        }
        default: {
            LOGW("cur is error, cur_net_model_:%d, cur_wlan0_mode_:%d, cur_usb0_mode_:%d, mqtt first connected success", cur_net_model_.load(), wlan0_model_.load(), usb0_model_.load());
            cur_net_model_error = true;
            break;
        }
        }
    }

    last_wlan0_mode = wlan0_model_.load();
    last_usb0_mode = usb0_model_.load();
    if (cur_net_model_error == false) {
        last_iot_state = ConnectedStatus::iot_state();
    }
}
