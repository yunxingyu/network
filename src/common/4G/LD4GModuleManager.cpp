#include "LD4GModuleManager.h"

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
#include <string>
#include <regex>
#include <fstream>
#include <vector>
#include <sstream>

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
    float lossThreshold = 50.0f)
{
#ifdef _WIN32
    return false;
#else
    // -c: 发送 count 个包
    // -W: 每个包等待最大 1 秒
    // -w: 整体最大等待时间 5 秒
    std::string cmd = "ping -c " + std::to_string(count) + " -W 1 -w 5 " + host;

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
    static long long prev = GetSystemTickMs();
    auto curr = GetSystemTickMs();
    const int NORMAL_INTERVAL_SEC = 30;     // 正常检测周期
    const int ERROR_INTERVAL_SEC = 18;      // 错误状态下的检测周期
    int waitts = (mNetErrorCount > 0) ? ERROR_INTERVAL_SEC : NORMAL_INTERVAL_SEC;
    if (curr - prev < waitts * 1000ULL) {
        return;
    }
    prev = curr;           // 避免频率过高
    if (0 == mResetTsMs) { // mResetTsMs 不等于0，说明正在重启。不获取状态。
        if(!check4GFdIsOpen()){
            auto rrr = OpenOrClose4GFd(true);
            LOGI("+++++++++++++++++++++++++ penOrClose4GFd:%d ...", rrr);
        }
        checkout4GStatus();
    }
    if (bNeedOpen4GFdFlag) { // 延时打开串口文件描述符的逻辑
        auto diff = GetSystemTickMs() - mResetTsMs;
        if (diff > 1000 * 20) { // 20秒后再打开串口
            OpenOrClose4GFd(true);
            bNeedOpen4GFdFlag = false;
            mResetTsMs = 0; // 重置时间
        }
    }    

    bool bcurrswitch4g = false;
    auto diff = GetSystemTickMs() - nConnect24GNetTsMs;
    if(diff < 3000) {   // 3秒内认为4G处于切换中
        bcurrswitch4g = true;
    }

    LOGI("+++++++++++++++++ LD4GModuleManager::Run() currCNM:%d(1:STA 2:4G 3:AP) iotConnect:%d bcurrswitch4g:%d mNetErrorCount:%d ... ", 
        mcurrCNM, biotConnect, bcurrswitch4g, mNetErrorCount);

    if (bcurrswitch4g) {
        // 切换4G时也检测
    } else {
        if (mcurrCNM != 2) {
            cleanResetParam();
            if(mNetErrorCount){
                LOGI("++++++++++++++++++++++++ LD4GModuleManager::Run() mNetErrorCount set 0 ... ");
            }
            mNetErrorCount = 0;
            return;
        }
    }

    if (biotConnect) {
        cleanResetParam();
        if(mNetErrorCount){
            LOGI("++++++++++++++++++++++++++ LD4GModuleManager::Run() mNetErrorCount set 0 ... ");
         }
        mNetErrorCount = 0;
        return;
    }

    auto tt0 = GetSystemTickMs();
    if (netStatusIsOk()) {
        cleanResetParam();
        if(mNetErrorCount){
            LOGI("++++++++++++++++++++ LD4GModuleManager::Run() mNetErrorCount set 0 ... ");
        }
        mNetErrorCount = 0;
        return;
    }
    mNetErrorCount++;
    auto spend = GetSystemTickMs() - tt0;
    LOGI("+++++++++++++++++++++++++ LD4GModuleManager::Run() mNetErrorCount:%d. netStatusIsOk spend:[%lld]ms ... ", mNetErrorCount, spend);
    if (mNetErrorCount > 4) {
        dealResetOpt();
    }
    dealRebootAlgorithmBoard();
}

// 更新连接4G时的时间戳。run()中检测
void LDSpace::LD4GModuleManager::Connect24GNet() {
    nConnect24GNetTsMs =  GetSystemTickMs();
    LOGD("+++++++++++++++++++++++ LD4GModuleManager::Connect24GNet() nConnect24GNetTsMs[%lu]", nConnect24GNetTsMs);
}

void LDSpace::LD4GModuleManager::SetCurrNetModel(const int newCNM){ 
    mcurrCNM = newCNM;
    if (mprevCNM != mcurrCNM) {
        LOGD("+++++++++++++++++++++++ SetCurrNetModel. net switch: [%d] -> [%d] 1:STA 2:4G 3:AP", mprevCNM, mcurrCNM);
    }     
    mprevCNM = mcurrCNM;
}

void LDSpace::LD4GModuleManager::SetIOTConnect(bool state) {
    LOGD("+++++++++++++++++++++++ SetIOTConnect biotConnect[%d]",biotConnect?1:0);
    biotConnect = state;
}

bool LDSpace::LD4GModuleManager::sendATCommandAndCheckResult(const std::string& atCmd, std::string& response){
    if(!check4GFdIsOpen()){
        LOGE("++++++++++++++++++++ check4GFdIsOpen error. m4GFd:[%d] ----- ", m4GFd);
        return false;
    }
    std::string cmd = atCmd + "\r\n";
    write(m4GFd, cmd.c_str(), cmd.size());
    LOGI("+++++++++++++++++++++ Send comm:[%s] command: %s +++++++++++++++ ", m4GModuleCommName.c_str(), atCmd.c_str());

    char buffer[128] = {0};
    ssize_t n;
    response.clear();

    auto curr = GetSystemTickMs();
    do {
        n = read(m4GFd, buffer, sizeof(buffer) - 1); // 读取响应（带超时）
        if (n > 0) {
            response += buffer;
        }
        if (GetSystemTickMs() - curr > 2000) {
            break; // 超时
        }
        if (response.find("OK") != std::string::npos ||
            response.find("ERROR") != std::string::npos) {
            break; // 收到 OK 或 ERROR，立即退出
        }
        SleepMs(10);

    } while (1);
    auto spendTime = GetSystemTickMs() - curr;
    LOGI("+++++++++++++++++++++ ATCmd:[%s] spend:[%lld]ms Response:[%s] --------------- ", atCmd.c_str(), spendTime, response.c_str());
    return (response.find("OK") != std::string::npos);
}

void LDSpace::LD4GModuleManager::praseCEREG(const std::string &str) {
    std::regex pattern(R"(\+CEREG:\s*\d+,(\d+))");
    std::smatch match;
    if (std::regex_search(str, match, pattern) && match.size() > 1) {
        try {
            m4GRegisterStatus = std::stoi(match[1].str()); // 将捕获的字符串转换为整数
            LOGI("++++++++++++++++++++ praseCEREG.  m4GRegisterStatus:[%d] 1[Registered, Home Network], 2[Not Registered], 3[Registration Denied], 4[Unknown], 5[Registered, Roaming]  ...  ", m4GRegisterStatus);
        } catch (...) {   
            LOGE("++++++++++++++++++ praseCEREG.  111 error ...  ");
            m4GRegisterStatus = -1; // 转换失败时设为 -1 表示无效值
        }
    } else {
        LOGE("+++++++++++++++++++ praseCEREG.  222 error ...  ");
        m4GRegisterStatus = -1; // 未找到匹配项，设为 -1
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
            m4GRSSI = -113 + rssi * 2;
        } else if (rssi == 99) {
            m4GRSSI = -1;  // 99 means not known or not detectable
        } else {
            m4GRSSI = -2;  // invalid
        }
        LOGI("+++++++++++++++++ praseCSQ.  m4GRSSI:%d ...  ", m4GRSSI);
    } else {
        LOGE("+++++++++++++++++++ praseCEREG.  222 error ...  ");
    }
}

void LDSpace::LD4GModuleManager::checkout4GStatus() {
    std::string response;
    if (sendATCommandAndCheckResult("AT+cereg?", response)) {
        praseCEREG(response);
    }
    if (sendATCommandAndCheckResult("AT+CSQ", response)) {
        praseCSQ(response);
    }
    sendATCommandAndCheckResult("AT+CGDCONT?", response); // 德达要求，仅仅输出即可。
}

bool LDSpace::LD4GModuleManager::OpenOrClose4GFd(bool bopen)
{
    if(bopen){
        auto device = Get4GModuleDevName();
        int serial_fd = open(device.c_str(), O_RDWR | O_NOCTTY | O_NDELAY);
        if (serial_fd == -1) {
            LOGE("+++++++++++++++++++++++++ OpenOrClose4GFd. open comm:[%s] failed ... ", device.c_str());
            m4GFd = -1;
            return false;
        }
        m4GModuleCommName = device;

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
        m4GFd = serial_fd;
        LOGI("++++++++++++++++++++ OpenOrClose4GFd. open comm:[%s] success ... ", device.c_str());
        return true;
    }
    else{
        if(m4GFd != -1){
            close(m4GFd);
            m4GFd = -1;
            LOGI("+++++++++++++++++++ OpenOrClose4GFd. close comm success ");
        }
        else  {
            LOGE("+++++++++++++++++++ OpenOrClose4GFd. close comm fail ");
        }
    }
    return true;
}

bool LDSpace::LD4GModuleManager::reset4GModule(){
    // at+cfun=1,1        软复位
    std::string response;
    bool result = sendATCommandAndCheckResult("AT+CFUN=1,1", response);
    // 重启后不能立即打开串口。会变成ttyUSB4.  所以先记个时间和标志位。再Run()打开串口
    mResetTsMs = GetSystemTickMs(); 
    bNeedOpen4GFdFlag = true; 
    if (result) {
        LOGI("+++++++++++++++++++ AT Command succeeded. Response: %s", response.c_str());
    }
    else {
        LOGE("+++++++++++++++++++ AT Command failed or timed out. Response: %s", response.c_str());
    }
	return result;
}

void LDSpace::LD4GModuleManager::cleanResetParam() {
    if(mresetCount || mprevResetTsMs || mNeedResetTsMs){
        LOGI("+++++++++++++++++++ cleanResetParam. clean data...");
    }
    mNeedResetTsMs = mprevResetTsMs = mresetCount = 0;
}

void LDSpace::LD4GModuleManager::dealResetOpt() {
    if (mprevResetTsMs == 0){
        LOGI("+++++++++++++++++++ dealResetOpt. start reset 4g ...");
        mresetCount = 0;
        mNeedResetTsMs = 0;
    }

    long long  curr = GetSystemTickMs();
    if (curr > mNeedResetTsMs){
        mprevResetTsMs = GetSystemTickMs();
        mresetCount++;
        int nextResetMin = mresetCount * 5;  //  下一次重启的间隔。10： 表示10分钟后重启下一次
        mNeedResetTsMs = mprevResetTsMs + mresetCount * 60 * 1000 * 5; // 计算下一次重启的时间
        if (mNeedResetTsMs > mprevResetTsMs + 30 * 60 * 1000) {
            mNeedResetTsMs = mprevResetTsMs + 30 * 60 * 1000; // 最长间隔是30分钟
            nextResetMin = 30;
        }
        LOGI("+++++++++++++++++++ dealResetOpt. soft reset 4G module Count:%d nextResetMin:%d ...", mresetCount, nextResetMin);
        reset4GModule();
        OpenOrClose4GFd(false);
        return;
    }
}

bool  LDSpace::LD4GModuleManager::netStatusIsOk() {
    return checkNetworkPing(mstrUrl) || checkNetworkPing("1.1.1.1");
}

// 返回分钟。
long long LDSpace::LD4GModuleManager::getPrevResetTime()
{
    return nReboot4GModuleTsMins;
}

// 注意time是分钟。注意：此处使用 int 存储 UTC 分钟时间戳，仅适用于 2038 年前的设备。
bool LDSpace::LD4GModuleManager::setResetTime(long long time, int flag){
    nReboot4GModuleTsMins = time;
    return true;
}

void LDSpace::LD4GModuleManager::dealRebootAlgorithmBoard() {
    if (mresetCount < 3) 
        return;
    
    auto diff = GetSystemTickMs() - mprevResetTsMs;
    if(diff < 1000 * 60 * 4) // 软重启4分钟内，不进行硬重启。
        return;

    // 镜像版本小于2.7.4 则不处理。
    if (checkVerSionLess_2_7_4()) {
        LOGE("+++++++++++++++++++ dealRebootAlgorithmBoard.  system image no support reboot algorithm board. ");
        return;
    }

    #define REBOOT_INTERVAL_MIN (60 * 4)  // 4小时内不重启
    long long prevTsMin = getPrevResetTime(); // 返回的是分钟
    long long currMin = GetSystemTickSec() / 60LL;
    LOGI("+++++++++++++++++++ dealRebootAlgorithmBoard.  prevTsMin:%lld currMin:%lld... ", prevTsMin, currMin);   
    if (prevTsMin > 0 && (currMin - prevTsMin) < REBOOT_INTERVAL_MIN) {
        LOGI("+++++++++++++++++++ dealRebootAlgorithmBoard.  It has been reset within 4 hours. This time it will be ignored. prevReboot:[%s] currReboot:[%s] ... ", 
            minutesToTimeString(prevTsMin).c_str(), minutesToTimeString(currMin).c_str());
        return; 
    }

    if (setResetTime(currMin, 0)) {  // 更新标志文件。
        OpenOrClose4GFd(false);
        system("/oem/bin/4g_setup.sh off &");	// 先掉电
        LOGI("++++++++++++++++++ dealRebootAlgorithmBoard.  power off ... ");
        SleepMs(1500);
        system("/oem/bin/4g_setup.sh  &");	 // 再上电
        LOGI("++++++++++++++++++ dealRebootAlgorithmBoard.  power on ... ");
        mResetTsMs = GetSystemTickMs(); 
        bNeedOpen4GFdFlag = true;  // 记录上电时间，待会要重新打开fd
    }
}
