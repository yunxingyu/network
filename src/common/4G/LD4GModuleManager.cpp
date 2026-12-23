#include "LD4GModuleManager.h"
#include "connect_status.h"
#include "event_service.h"
#include "4g_setup_controller.h"
#include "default_config.h"

#ifdef _WIN32
#include "MyCommon.h"
#include "ld_log.h"
using namespace LDCommonSpace;
#else 
#include "system_utils.h"
#include "date_time.h"
#include "file_utils.h"
#include "event_bus.h"
#include "event_def.h"
#include "data_common.h"
#include "mower_def.h"
#include "data_protocol.h"
#include "shm_cfg.h"
#include "shm_mod.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include <ld_log.h>
#endif

#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h> // 如果你用到了串口控制
#include <iostream>
#include <iomanip>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <regex>
#include <fstream>
#include <vector>
#include <sstream>
#include <algorithm>

std::string minutesToTimeString(long long minutesSinceUtcEpoch) {
    // 将分钟转换为秒
    time_t secondsSinceUtcEpoch = static_cast<time_t>(minutesSinceUtcEpoch * 60);
    struct tm *tm_info = gmtime(&secondsSinceUtcEpoch); // UTC 时间
    if (tm_info == nullptr) {
        return "Invalid Time";
    }    
    char buffer[64] = {0}; // 格式化输出：2025.6.23 15:56:40
    strftime(buffer, sizeof(buffer), "%Y.%m.%d %H:%M:%S", tm_info);
    LOGD("+++++++++++++++++ minutesToTimeString[%s]",buffer);
    return std::string(buffer) + " UTC+0";
}

// 读取系统版本号
static std::string getSystemVersion() {
    std::ifstream versionFile("/oem/bin/sys_data/sysversion");
    std::string version;
    if (versionFile.is_open()) {
        std::getline(versionFile, version);
        versionFile.close();
    } else {
        LOGE("+++++++++++++++++ 无法打开版本文件: /oem/bin/sys_data/sysversion");
    }
    return version;
}

// 将版本号字符串按 '.' 分割，转换为整数列表
static std::vector<int> parseVersion(const std::string &versionStr) {
    std::vector<int> result;
    std::istringstream iss(versionStr);
    std::string segment;
    while (std::getline(iss, segment, '.')) {
        if (!segment.empty()) {
            try {
                result.push_back(std::stoi(segment));
            } catch (const std::invalid_argument &) {
                std::cerr << "无效的版本号格式: " << segment << std::endl;
                LOGE("+++++++++++++++++ 无效的版本号格式[%s]",segment.c_str());
            }
        }
    }
    return result;
}

// 判断版本是否 <= 2.7.4
static bool isVersionLessThanOrEqualTo_2_7_4(const std::string &versionStr) {
    std::vector<int> target = {2, 7, 4};
    std::vector<int> current = parseVersion(versionStr);
    // 确保版本号有至少三段
    if (current.size() < 3) {
        LOGE("+++++++++++++++++ 版本号格式不完整[%s]",versionStr.c_str());
        return false;
    }

    for (size_t i = 0; i < 3; ++i) {
        if (current[i] < target[i])
            return true;
        else if (current[i] > target[i])
            return false;
        // 如果相等，继续比较下一段
    }
    // 所有部分都相等时返回 true（即等于 2.7.4）
    return true;
}

// 镜像版本小于2.7.4则返回true
static bool checkVerSionLess_2_7_4() {
    return isVersionLessThanOrEqualTo_2_7_4(getSystemVersion());
}

/**
 * 检测指定主机是否可达（使用 ping 命令）
 * @param host 目标 IP 或域名，如 "8.8.8.8" 或 "www.baidu.com"
 * @param count 发送的 ICMP 包数量，默认为 4
 * @param avg_latency 返回平均延迟（ms）
 * @param packet_loss 返回丢包率百分比（0~100）
 * @param lossThreshold 丢包率阈值，超过该值视为网络不通，默认为 50%
 * @return 是否网络通（false 表示不通）
 */
static bool checkNetworkPing(const std::string& host,
    int count = 4,
    float* avg_latency = nullptr,
    float* packet_loss = nullptr,
    float lossThreshold = 50.0f,
    const std::string& interface = "")
{
#ifdef _WIN32
    return false;
#else
    // -c: 发送 count 个包
    // -W: 每个包等待最大 1 秒
    // -w: 整体最大等待时间 5 秒
    // -I: 指定网络接口
    std::string cmd;
    if (!interface.empty()) {
        cmd = "ping -I " + interface + " -c " + std::to_string(count) + " -W 1 -w 5 " + host;
    } else {
        cmd = "ping -c " + std::to_string(count) + " -W 1 -w 5 " + host;
    }

    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        LOGE("+++++++++++++++++ Failed to run command[%s]",cmd.c_str());
        return false;
    }

    char buffer[2048];
    std::string result = "";
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        result += buffer;
    }
    pclose(pipe);

    float current_loss = 0.0f;
    float current_latency = 0.0f;

    // 提取丢包率：x% packet loss
    std::regex loss_regex("([0-9]+)% packet loss");
    std::smatch match;
    if (std::regex_search(result, match, loss_regex) && match.size() > 1) {
        current_loss = std::stof(match[1].str());
    }
    else {
        current_loss = 100.0f; // 默认无法解析时认为全丢包
    }

    // 提取 rtt 行：rtt min/avg/max/mdev = 15.693/15.693/15.693/0.000 ms
    std::regex rtt_regex("rtt min/avg/max/mdev = ([0-9]+\\.[0-9]+)/([0-9]+\\.[0-9]+)/");
    if (std::regex_search(result, match, rtt_regex) && match.size() > 2) {
        current_latency = std::stof(match[2].str());
    }
    else {
        current_latency = 0.0f;
    }

    // 设置输出参数
    if (packet_loss) *packet_loss = current_loss;
    if (avg_latency) *avg_latency = current_latency;

    // 判断是否“网络通”
    bool isReachable = (current_loss <= lossThreshold);
    LOGI("++++++++++++++++++++++++ checkNetworkPing. host:[%s] current_loss:%.2f NetOk:[%d] ... ", host.c_str(), current_loss, isReachable);
    return isReachable;
#endif
}

// ttyUSB0 和 ttyUSB1 不能发。
std::string Get4GModuleDevName() {
    if (FileUtils::FileExist("/dev/ttyUSB2")) {
        return "/dev/ttyUSB2";
    }
    if (FileUtils::FileExist("/dev/ttyUSB4")) {
        return "/dev/ttyUSB4";
    }
    if (FileUtils::FileExist("/dev/ttyUSB3")) {
        return "/dev/ttyUSB3";
    }
    std::string devName = "/dev/ttyUSB";
    for (int i = 5; i < 20; i++) {
        std::string dev = devName + std::to_string(i);
        if (FileUtils::FileExist(dev)) {
            return dev;
        }
    }
    // 后面考虑做个查找串口号的函数。
    return "/dev/ttyUSB2";
}

LDSpace::LD4GModuleManager::LD4GModuleManager() { 
    OpenOrClose4GFd(true);
}
LDSpace::LD4GModuleManager::~LD4GModuleManager()  {  }

void LDSpace::LD4GModuleManager::Run() {
    static uint64_t prev = 0;        // 初始化为0，确保第一次调用时能够执行检测
    static bool is_first_run = true;  // 标记是否为第一次调用
    static uint64_t start_atcmd_timeout_time = 0; // 开始AT指令超时时间
    
    const int NORMAL_INTERVAL_SEC = 30;     // 正常检测周期（秒）
    const int MAX_ERROR_COUNT = 10;         // 连续失败次数阈值
    const int ATCMD_TIMEOUT_RESET_4G_TIME = 5 * 60 * 1000;        // AT指令连续超时时间，达到这个时间会触发4G硬重启 单位[毫秒]
    
    uint64_t curr = GetSystemTickMs();
    
    // 计算检测间隔：错误状态下逐步累加（1秒、2秒、4秒、8秒、8秒...）
    uint64_t check_interval_ms = NORMAL_INTERVAL_SEC * 1000;
    if (m_net_error_count_ > 0) {
        if (m_net_error_count_ == 1) {
            check_interval_ms = 1 * 1000;      // 第1次失败：1秒
        } else if (m_net_error_count_ == 2) {
            check_interval_ms = 2 * 1000;      // 第2次失败：2秒
        } else if (m_net_error_count_ == 3) {
            check_interval_ms = 4 * 1000;      // 第3次失败：4秒
        } else {
            check_interval_ms = 8 * 1000;      // 第4次及以后：8秒
        }
    }
    
    // 检查时间间隔，第一次调用直接执行
    if (!is_first_run && (curr - prev < check_interval_ms)) {
        return;
    }
    is_first_run = false;
    prev = curr;
    
    // 1. 管理4G串口文件描述符
    if (m_reset_ts_ms_ == 0) {  // 不在重启状态时，检查并打开串口
        if (!check4GFdIsOpen()) {
            auto rrr = OpenOrClose4GFd(true);
            LOGI("OpenOrClose4GFd:%d ...", rrr);
        }
        if (checkout4GStatus() == AT_CMD_RESULT_TIMEOUT) {
            if (start_atcmd_timeout_time == 0) {
                start_atcmd_timeout_time = GetSystemTickMs();
            }
            if (!netStatusIsOk()) {
                m_4g_register_status_ = -1; //  AT 指令查询注册状态超时且网络不通则复位4G注册状态
            } else {
                // AT指令查询超时，但4G网络能ping通时，不重置注册状态，避免CheckNetworkState()误判断关闭4G
                LOGI("LD4GModuleManager::Run() AT timeout but 4G ping OK, keep register status[%d]", m_4g_register_status_);
            }
        } else {
            start_atcmd_timeout_time = 0;
        }
    }
    
    // 延时打开串口文件描述符的逻辑（重启后20秒再打开）
    if (is_need_open_4g_fd_) {
        auto diff = GetSystemTickMs() - m_reset_ts_ms_;
        if (diff > 1000 * 20) { // 20秒后再打开串口
            OpenOrClose4GFd(true);
            is_need_open_4g_fd_ = false;
            m_reset_ts_ms_ = 0; // 重置时间
        }
    }
    
    // 2. 检查是否正在切换到4G网络（3秒内认为处于切换中）
    bool is_switching_to_4g = false;
    auto switch_diff = GetSystemTickMs() - n_connect_to_4g_net_ts_ms_;
    if (switch_diff < 3000) {
        is_switching_to_4g = true;
    }
    
    LOGI("LD4GModuleManager::Run() currCNM:%d(1:STA 2:4G 3:AP) iotConnect:%d isSwitching4G:%d m_net_error_count_:%d ... ", 
        m_curr_cnm_, is_iot_connect_, is_switching_to_4g, m_net_error_count_);
    
    // 3. 检查网络模式：非4G模式且不在切换中时，直接返回
    if (!is_switching_to_4g && m_curr_cnm_ != 2 && m_curr_cnm_ != 0) {
        cleanResetParam();
        if (m_net_error_count_ > 0) {
            LOGI("LD4GModuleManager::Run() m_net_error_count_ set 0 (non-4G mode) ... ");
        }
        m_net_error_count_ = 0;
        return;
    }
    
    // 4. 如果IoT已连接，无需检测网络
    if (is_iot_connect_) {
        cleanResetParam();
        if (m_net_error_count_ > 0) {
            LOGI("LD4GModuleManager::Run() m_net_error_count_ set 0 (IoT connected) ... ");
        }
        m_net_error_count_ = 0;
        return;
    }
    
    // 5. 检测网络状态
    LOGD("LD4GModuleManager::Run() m_4g_register_status_[%d]",m_4g_register_status_);
    auto check_start_time = GetSystemTickMs();
    if ((m_4g_register_status_ == 1 || m_4g_register_status_ == 5) && netStatusIsOk()) {
        cleanResetParam();
        if (m_net_error_count_ > 0) {
            LOGI("LD4GModuleManager::Run() m_net_error_count_ set 0 (network OK) ... ");
        }
        m_net_error_count_ = 0;
        return;
    }
    
    // 6. 网络检测失败，处理错误
    m_net_error_count_++;
    auto check_spend = GetSystemTickMs() - check_start_time;
    LOGI("LD4GModuleManager::Run() network check failed. m_net_error_count_:%d, check_spend:[%lld]ms ... ", 
        m_net_error_count_, check_spend);
    
    if (m_net_error_count_ > MAX_ERROR_COUNT) {
        dealResetOpt();
    }

    bool is_force_reset = false;
    if (start_atcmd_timeout_time != 0 && (GetSystemTickMs() - start_atcmd_timeout_time >= ATCMD_TIMEOUT_RESET_4G_TIME)) {
        is_force_reset = true;
        start_atcmd_timeout_time = 0;
    }
    LOGD("LD4GModuleManager::Run() dealRebootAlgorithmBoard is_force_reset[%d]",is_force_reset ? 1 : 0);
    dealRebootAlgorithmBoard(is_force_reset);
}

// 更新连接4G时的时间戳。run()中检测
void LDSpace::LD4GModuleManager::Connect24GNet() {
    n_connect_to_4g_net_ts_ms_ =  GetSystemTickMs();
    LOGD("LD4GModuleManager::Connect24GNet() n_connect_to_4g_net_ts_ms_[%lu]", n_connect_to_4g_net_ts_ms_);
}

void LDSpace::LD4GModuleManager::SetCurrNetModel(const int newCNM){ 
    m_curr_cnm_ = newCNM;
    if (m_prev_cnm_ != m_curr_cnm_) {
        LOGD("SetCurrNetModel. net switch: [%d] -> [%d] 1:STA 2:4G 3:AP", m_prev_cnm_, m_curr_cnm_);
    }     
    m_prev_cnm_ = m_curr_cnm_;
}

void LDSpace::LD4GModuleManager::SetIOTConnect(bool state) {
    // LOGD("SetIOTConnect is_iot_connect_[%d]",is_iot_connect_?1:0);
    is_iot_connect_ = state;
}

/**
 * @brief 检查响应是否匹配发送的AT命令
 * 
 * @param at_cmd AT命令
 * @param response 响应
 * @return true 匹配
 * @return false 不匹配
 */
static bool is_response_match_command(const std::string& at_cmd, const std::string& response) {
    // 提取AT命令的关键部分（去掉AT前缀和参数）
    std::string cmd_key;
    if (at_cmd.length() >= 3 && at_cmd.compare(0, 3, "AT+") == 0) {
        size_t pos = at_cmd.find('?');
        size_t pos2 = at_cmd.find('=');
        size_t end_pos = std::string::npos;
        if (pos != std::string::npos && pos2 != std::string::npos) {
            end_pos = std::min(pos, pos2);
        } else if (pos != std::string::npos) {
            end_pos = pos;
        } else if (pos2 != std::string::npos) {
            end_pos = pos2;
        }
        if (end_pos != std::string::npos) {
            cmd_key = at_cmd.substr(3, end_pos - 3); // 去掉"AT+"
        } else {
            cmd_key = at_cmd.substr(3); // 去掉"AT+"
        }
    } else if (at_cmd.length() >= 2 && at_cmd.compare(0, 2, "AT") == 0) {
        // 处理简单的AT命令（如AT+CFUN=1,1）
        size_t pos = at_cmd.find('=');
        if (pos != std::string::npos) {
            cmd_key = at_cmd.substr(2, pos - 2);
        } else {
            cmd_key = at_cmd.substr(2);
        }
    } else {
        return false;
    }
    
    // 转换为大写进行比较
    std::string cmd_key_upper = cmd_key;
    std::transform(cmd_key_upper.begin(), cmd_key_upper.end(), cmd_key_upper.begin(), ::toupper);
    
    // 检查响应中是否包含对应的响应标识（如+CEREG:, +CSQ:等）
    // 响应格式通常是：+COMMAND: 或 +COMMAND
    std::string expected_response = "+" + cmd_key_upper;
    
    // 对于某些命令，响应可能只包含OK（如AT+CFUN=1,1）
    // 这种情况下，如果响应包含OK且没有其他命令的响应标识，也认为匹配
    if (cmd_key_upper == "CFUN") {
        // CFUN命令可能只返回OK，检查响应中是否有其他命令的响应
        bool has_other_command_response = (response.find("+CEREG:") != std::string::npos ||
                                       response.find("+CSQ:") != std::string::npos ||
                                       response.find("+QCCID:") != std::string::npos ||
                                       response.find("+CGDCONT:") != std::string::npos);
        if (!has_other_command_response && response.find("OK") != std::string::npos) {
            return true;
        }
    }
    
    // 检查响应中是否包含期望的响应标识
    if (response.find(expected_response) != std::string::npos) {
        return true;
    }
    
    return false;
}

LDSpace::AT_CMD_RESULT LDSpace::LD4GModuleManager::sendATCommandAndCheckResult(const std::string& atCmd, std::string& response){
    if(!check4GFdIsOpen()){
        LOGE("check4GFdIsOpen error. m_4g_fd_:[%d] ----- ", m_4g_fd_);
        return AT_CMD_RESULT_FAILED;
    }
    std::string cmd = atCmd + "\r\n";
    write(m_4g_fd_, cmd.c_str(), cmd.size());
    LOGI("Send comm:[%s] command: %s ", module_comm_name_.c_str(), atCmd.c_str());

    char buffer[128] = {0};
    ssize_t n;
    response.clear();

    const int max_rounds = 3; // 最多读取3轮
    int round = 0;
    bool found_match = false;
    
    auto curr = GetSystemTickMs();
    auto round_start_time = curr;
    
    for (round = 0; round < max_rounds; round++) {
        std::string round_response;
        round_start_time = GetSystemTickMs();
        bool has_data = false; // 标记是否读到了数据
        
        // 每轮读取响应，直到超时或收到OK/ERROR
        do {
            memset(buffer, 0, sizeof(buffer)); // 清空buffer
            n = read(m_4g_fd_, buffer, sizeof(buffer) - 1);
            if (n > 0) {
                has_data = true; // 标记读到了数据
                buffer[n] = '\0'; // 确保字符串结束
                round_response.append(buffer, n); // 只添加实际读取的字节
            }
            
            if (GetSystemTickMs() - round_start_time > 2000) {
                break; // 单轮超时
            }
            
            if (round_response.find("OK") != std::string::npos ||
                round_response.find("ERROR") != std::string::npos) {
                break; // 收到 OK 或 ERROR
            }
            
            SleepMs(10);
        } while (1);
        
        // 如果超时且没有读到任何数据，直接结束，不再继续下一轮
        if (!has_data && round_response.empty()) {
            LOGW("ATCmd:[%s] round:%d timeout with no data, stop reading", atCmd.c_str(), round + 1);
            return AT_CMD_RESULT_TIMEOUT; // 超时且无数据，直接退出循环
        }
        
        response = round_response;
        
        // 检查这一轮的响应是否匹配发送的命令
        if (is_response_match_command(atCmd, round_response)) {
            found_match = true;
            break; // 找到匹配的响应，退出循环
        }

        LOGI("ATCmd:[%s] round:%d response not match, continue reading... Response:[%s]", atCmd.c_str(), round + 1, round_response.c_str());
        SleepMs(50);
    }
    
    auto spend_time = GetSystemTickMs() - curr;
    if (found_match) {
        LOGI("ATCmd:[%s] spend:[%lld]ms Response:[%s] (matched)", atCmd.c_str(), spend_time, response.c_str());
    } else {
        LOGW("ATCmd:[%s] spend:[%lld]ms Response:[%s] (not matched after %d rounds)", 
             atCmd.c_str(), spend_time, response.c_str(), max_rounds);
    }
    
    return (response.find("OK") != std::string::npos) ? AT_CMD_RESULT_SUCCESS : AT_CMD_RESULT_FAILED;
}

void LDSpace::LD4GModuleManager::praseCEREG(const std::string &str) {
    std::regex pattern(R"(\+CEREG:\s*\d+,(\d+))");
    std::smatch match;
    if (std::regex_search(str, match, pattern) && match.size() > 1) {
        try {
            m_4g_register_status_ = std::stoi(match[1].str()); // 将捕获的字符串转换为整数
            LOGI("praseCEREG.  m_4g_register_status_:[%d] 1[Registered, Home Network], 2[Not Registered], 3[Registration Denied], 4[Unknown], 5[Registered, Roaming]  ...  ", m_4g_register_status_);
        } catch (...) {   
            LOGE("praseCEREG.  111 error ...  ");
            m_4g_register_status_ = -1; // 转换失败时设为 -1 表示无效值
        }
    } else {
        LOGE("praseCEREG.  222 error ...  ");
        m_4g_register_status_ = -1; // 未找到匹配项，设为 -1
    }
}

void LDSpace::LD4GModuleManager::praseCSQ(const std::string &str) {
    std::regex reg(R"(\+CSQ:\s*(\d+),\d+)");  // 匹配 "+CSQ: x,y"
    std::smatch match;
    if (std::regex_search(str, match, reg) && match.size() > 1) {
        int rssi = 0;
        std::istringstream(match[1].str()) >> rssi;
        // RSSI value: 0-31 and 99, real RSSI in dBm = -113 + rssi * 2
        if (rssi >= 0 && rssi <= 31) {
            m_4g_rssi_ = -113 + rssi * 2;
        } else if (rssi == 99) {
            m_4g_rssi_ = -1;  // 99 means not known or not detectable
        } else {
            m_4g_rssi_ = -2;  // invalid
        }
        LOGI("praseCSQ.  m_4g_rssi_:%d ...  ", m_4g_rssi_);
    } else {
        LOGE("praseCSQ.  222 error ...  ");
    }
}

void LDSpace::LD4GModuleManager::praseQCCID(const std::string &str) {
    std::regex pattern(R"(\+QCCID:\s*(\d+))");
    std::smatch match;
    if (std::regex_search(str, match, pattern) && match.size() > 1) {
        ConnectedStatus::net_4g_ccid = match[1].str();
        LOGI("praseQCCID.  ConnectedStatus::net_4g_ccid:[%s] ...  ", ConnectedStatus::net_4g_ccid.c_str());
    } else {
        LOGE("praseQCCID.  222 error ...  ");
    }
}

LDSpace::AT_CMD_RESULT LDSpace::LD4GModuleManager::checkout4GStatus() {
    std::string response;
    AT_CMD_RESULT result = sendATCommandAndCheckResult("AT+cereg?", response);
    if (result == AT_CMD_RESULT_SUCCESS) {
        praseCEREG(response);
        if (m_4g_register_status_ == 1 || m_4g_register_status_ == 5) {
            sendATCommandAndCheckResult("AT+CGPADDR", response); // 4G已注册成功后查询ip，供应商要求仅输出即可
        }
    } else if (result == AT_CMD_RESULT_TIMEOUT) {
        return AT_CMD_RESULT_TIMEOUT;
    }
    SleepMs(100);

    result = sendATCommandAndCheckResult("AT+CSQ", response);
    if (result == AT_CMD_RESULT_SUCCESS) {
        praseCSQ(response);
    } else if (result == AT_CMD_RESULT_TIMEOUT) {
        return AT_CMD_RESULT_TIMEOUT;
    }
    SleepMs(100);

    if (ConnectedStatus::net_4g_ccid.empty()) {
        result = sendATCommandAndCheckResult("AT+QCCID", response);
        if (result == AT_CMD_RESULT_SUCCESS) {
            praseQCCID(response);
        } else if (result == AT_CMD_RESULT_TIMEOUT) {
            return AT_CMD_RESULT_TIMEOUT;
        }
        SleepMs(100);
    }
    sendATCommandAndCheckResult("AT+CGDCONT?", response); // 德达要求，仅仅输出即可。
    sendATCommandAndCheckResult("AT+QENG=\"servingcell\"", response); // 供应商要求，仅输出即可
    return result;
}

bool LDSpace::LD4GModuleManager::OpenOrClose4GFd(bool bopen)
{
    if(bopen){
        auto device = Get4GModuleDevName();
        int serial_fd = open(device.c_str(), O_RDWR | O_NOCTTY | O_NDELAY | O_CLOEXEC);
        if (serial_fd == -1) {
            LOGE("OpenOrClose4GFd. open comm:[%s] failed ... ", device.c_str());
            m_4g_fd_ = -1;
            return false;
        }
        module_comm_name_ = device;

        // 设置串口参数
        struct termios options;
        tcgetattr(serial_fd, &options);

        cfsetispeed(&options, B115200);
        cfsetospeed(&options, B115200);

        options.c_cflag = (options.c_cflag & ~CSIZE) | CS8;     // 8 data bits
        options.c_cflag &= ~(PARENB | CSTOPB);                  // No parity, 1 stop bit
        options.c_cflag |= CLOCAL | CREAD;                      // Enable receiver and ignore modem control lines

        options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);     // Raw input
        options.c_oflag &= ~OPOST;                              // Raw output

        options.c_cc[VMIN] = 0;      // Non-blocking read
        options.c_cc[VTIME] = 10;    // Wait up to 1s for data

        tcsetattr(serial_fd, TCSANOW, &options);
        tcflush(serial_fd, TCIOFLUSH);
        m_4g_fd_ = serial_fd;
        LOGI("OpenOrClose4GFd. open comm:[%s] success ... ", device.c_str());
        return true;
    }
    else{
        if(m_4g_fd_ != -1){
            close(m_4g_fd_);
            m_4g_fd_ = -1;
            LOGI("OpenOrClose4GFd. close comm success ");
        }
        else  {
            LOGE("OpenOrClose4GFd. close comm fail ");
        }
    }
    return true;
}

bool LDSpace::LD4GModuleManager::reset4GModule(){
    // at+cfun=1,1        软复位
    std::string response;
    bool result = sendATCommandAndCheckResult("AT+CFUN=1,1", response);
    // 重启后不能立即打开串口。会变成ttyUSB4.  所以先记个时间和标志位。再Run()打开串口
    m_reset_ts_ms_ = GetSystemTickMs(); 
    is_need_open_4g_fd_ = true; 
    if (result) {
        LOGI("AT Command succeeded. Response: %s", response.c_str());
    }
    else {
        LOGE("AT Command failed or timed out. Response: %s", response.c_str());
    }
	return result;
}

void LDSpace::LD4GModuleManager::cleanResetParam() {
    if(m_reset_count_ || m_prev_reset_ts_ms_ || m_need_reset_ts_ms_){
        LOGI("cleanResetParam. clean data...");
    }
    m_need_reset_ts_ms_ = m_prev_reset_ts_ms_ = m_reset_count_ = 0;
}

void LDSpace::LD4GModuleManager::dealResetOpt() {
    if (m_prev_reset_ts_ms_ == 0){
        LOGI("dealResetOpt. start reset 4g ...");
        m_reset_count_ = 0;
        m_need_reset_ts_ms_ = 0;
    }

    long long  curr = GetSystemTickMs();
    if (curr > m_need_reset_ts_ms_){
        m_prev_reset_ts_ms_ = GetSystemTickMs();
        m_reset_count_++;
        int nextResetMin = m_reset_count_ * 5;  //  下一次重启的间隔。10： 表示10分钟后重启下一次
        m_need_reset_ts_ms_ = m_prev_reset_ts_ms_ + m_reset_count_ * 60 * 1000 * 5; // 计算下一次重启的时间
        if (m_need_reset_ts_ms_ > m_prev_reset_ts_ms_ + 30 * 60 * 1000) {
            m_need_reset_ts_ms_ = m_prev_reset_ts_ms_ + 30 * 60 * 1000; // 最长间隔是30分钟
            nextResetMin = 30;
        }
        LOGI("dealResetOpt. soft reset 4G module Count:%d nextResetMin:%d ...", m_reset_count_, nextResetMin);
        reset4GModule();
        OpenOrClose4GFd(false);
        return;
    }
}

bool  LDSpace::LD4GModuleManager::netStatusIsOk() {
    return checkNetworkPing(m_str_url_) || checkNetworkPing("1.1.1.1");
}

bool  LDSpace::LD4GModuleManager::net4GStatusIsOk() {
    return checkNetworkPing(m_str_url_, 4, nullptr, nullptr, 50.0f, NET4G_NETWORK_INTERFACE)
        || checkNetworkPing("1.1.1.1", 4, nullptr, nullptr, 50.0f, NET4G_NETWORK_INTERFACE);
}

// 返回分钟。
long long LDSpace::LD4GModuleManager::getPrevResetTime()
{
    return n_reboot_4g_module_ts_mins_;
}

// 注意time是分钟。注意：此处使用 int 存储 UTC 分钟时间戳，仅适用于 2038 年前的设备。
bool LDSpace::LD4GModuleManager::setResetTime(long long time, int flag){
    n_reboot_4g_module_ts_mins_ = time;
    return true;
}

void LDSpace::LD4GModuleManager::dealRebootAlgorithmBoard(bool is_force_reset) {
    if (m_reset_count_ < 3 && is_force_reset == false) {
        LOGW("deal RebootAlgorithmBoard() failed! m_reset_count_[%d]",m_reset_count_);
        return;
    }
          
    auto diff = GetSystemTickMs() - m_prev_reset_ts_ms_;
    if (diff < 1000 * 60 * 4 && is_force_reset == false) {// 软重启4分钟内，不进行硬重启。1000 * 60 * 4 暂时测试
        LOGW("deal RebootAlgorithmBoard() failed! soft reset within 4 minute");
        return;
    } 

    // 镜像版本小于2.7.4 则不处理。
    if (checkVerSionLess_2_7_4()) {
        LOGE("deal RebootAlgorithmBoard.  system image no support reboot algorithm board. ");
        return;
    }

    #define REBOOT_INTERVAL_MIN (60 * 4)  // 4小时内不重启
    long long prevTsMin = getPrevResetTime(); // 返回的是分钟
    long long currMin = GetSystemTickSec() / 60LL;
    LOGI("deal RebootAlgorithmBoard.  prevTsMin:%lld currMin:%lld... ", prevTsMin, currMin);   
    if (prevTsMin > 0 && (currMin - prevTsMin) < REBOOT_INTERVAL_MIN && is_force_reset == false) {
        LOGI("deal RebootAlgorithmBoard.  It has been reset within 4 hours. This time it will be ignored. prevReboot:[%s] currReboot:[%s] ... ", 
            minutesToTimeString(prevTsMin).c_str(), minutesToTimeString(currMin).c_str());
        return;
    }

    if (setResetTime(currMin, 0)) {  // 更新标志文件。
        OpenOrClose4GFd(false);
        FourGSetupController::Instance()->PowerDown();  // 先掉电
        LOGI("deal RebootAlgorithmBoard.  power off ... ");
        SleepMs(1500);
        FourGSetupController::Instance()->Start4G(NET4G_NETWORK_INTERFACE);    // 再上电
        LOGI("deal RebootAlgorithmBoard.  power on ... ");
        m_reset_ts_ms_ = GetSystemTickMs(); 
        is_need_open_4g_fd_ = true;  // 记录上电时间，待会要重新打开fd

        if (is_force_reset) {
            EventBusService::Instance()->SendEvent(EV_AT_TIMEOUT_4G_RESET);
            LOGI("deal RebootAlgorithmBoard.  send event EV_AT_TIMEOUT_4G_RESET ... ");
        }
    }
}
