/**
 * @file 4g_setup_controller.cpp
 * @brief 4G模块初始化控制器实现
 *
 * 用系统调用和API替换4g_setup.sh脚本的全部操作:
 *  - GPIO电源控制: 直接读写sysfs文件
 *  - 网络接口启停: ioctl(SIOCGIFFLAGS/SIOCSIFFLAGS)
 *  - APN配置: 通过串口发送AT指令
 *  - DHCP: 启动udhcpc进程
 */

#include "4g_setup_controller.h"

#ifdef _WIN32
#include "MyCommon.h"
#include "ld_log.h"
#else
#include "system_utils.h"
#include "file_utils.h"
#include "date_time.h"
#include "ld_log.h"
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <net/if.h>
#include <csignal>
#endif

#include <cstring>
#include <fstream>
#include <regex>
#include <sstream>
#include <algorithm>

#define APN_MAX_RETRIES        10    // QCCID读取最大重试次数
#define AT_DEFAULT_TIMEOUT_MS  2000  // AT指令默认超时
#define IFACE_WAIT_INTERVAL_S  1     // 接口等待轮询间隔(秒)

namespace LDSpace {

FourGSetupController *FourGSetupController::instance_ = nullptr;

FourGSetupController::FourGSetupController() {}

FourGSetupController::~FourGSetupController() {}

FourGSetupController *FourGSetupController::Instance() {
    if (instance_ == nullptr) {
        instance_ = new FourGSetupController();
    }
    return instance_;
}

// ============================================================
// GPIO控制 (sysfs)
// ============================================================

bool FourGSetupController::IsGpioExported(int gpio_num) {
    std::string path = "/sys/class/gpio/gpio" + std::to_string(gpio_num);
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool FourGSetupController::ExportGpio(int gpio_num) {
    if (IsGpioExported(gpio_num)) {
        return true;
    }

    int fd = open("/sys/class/gpio/export", O_WRONLY);
    if (fd < 0) {
        LOGE("ExportGpio: open export failed: %s", strerror(errno));
        return false;
    }

    std::string val = std::to_string(gpio_num) + "\n";
    ssize_t ret = write(fd, val.c_str(), val.size());
    close(fd);

    if (ret < 0) {
        LOGE("ExportGpio: write GPIO%d failed: %s", gpio_num, strerror(errno));
        return false;
    }

    usleep(100000);  // 等待sysfs节点创建 (100ms)
    return true;
}

bool FourGSetupController::SetGpioDirection(int gpio_num, const std::string &direction) {
    std::string path = "/sys/class/gpio/gpio" + std::to_string(gpio_num) + "/direction";
    int fd = open(path.c_str(), O_WRONLY);
    if (fd < 0) {
        LOGE("SetGpioDirection: open %s failed: %s", path.c_str(), strerror(errno));
        return false;
    }

    std::string val = direction + "\n";
    ssize_t ret = write(fd, val.c_str(), val.size());
    close(fd);

    if (ret < 0) {
        LOGE("SetGpioDirection: GPIO%d failed: %s", gpio_num, strerror(errno));
        return false;
    }
    return true;
}

bool FourGSetupController::SetGpioValue(int gpio_num, int value) {
    std::string path = "/sys/class/gpio/gpio" + std::to_string(gpio_num) + "/value";
    int fd = open(path.c_str(), O_WRONLY);
    if (fd < 0) {
        LOGE("SetGpioValue: open %s failed: %s", path.c_str(), strerror(errno));
        return false;
    }

    std::string val = std::to_string(value) + "\n";
    ssize_t ret = write(fd, val.c_str(), val.size());
    close(fd);

    if (ret < 0) {
        LOGE("SetGpioValue: GPIO%d failed: %s", gpio_num, strerror(errno));
        return false;
    }
    return true;
}

bool FourGSetupController::PowerUp() {
    LOGI("PowerUp: GPIO%d=1", s_4g_gpio_num_);

    if (!ExportGpio(s_4g_gpio_num_)) {
        LOGE("PowerUp: export GPIO%d failed", s_4g_gpio_num_);
        return false;
    }

    if (!SetGpioDirection(s_4g_gpio_num_, "out")) {
        LOGE("PowerUp: set direction failed");
        return false;
    }

    if (!SetGpioValue(s_4g_gpio_num_, 1)) {
        LOGE("PowerUp: set value=1 failed");
        return false;
    }

    LOGI("PowerUp: success");
    return true;
}

bool FourGSetupController::PowerDown() {
    LOGI("PowerDown: GPIO%d=0", s_4g_gpio_num_);

    if (!ExportGpio(s_4g_gpio_num_)) {
        LOGE("PowerDown: export GPIO%d failed", s_4g_gpio_num_);
        return false;
    }

    if (!SetGpioDirection(s_4g_gpio_num_, "out")) {
        LOGE("PowerDown: set direction failed");
        return false;
    }

    if (!SetGpioValue(s_4g_gpio_num_, 0)) {
        LOGE("PowerDown: set value=0 failed");
        return false;
    }

    LOGI("PowerDown: success");
    return true;
}

// ============================================================
// 网络接口控制 (ioctl)
// ============================================================

bool FourGSetupController::IsInterfaceExists(const std::string &ifname) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return false;
    }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname.c_str(), IFNAMSIZ - 1);

    bool exists = (ioctl(fd, SIOCGIFFLAGS, &ifr) == 0);
    close(fd);
    return exists;
}

bool FourGSetupController::WaitForInterface(const std::string &ifname, int timeout_sec) {
    LOGI("WaitForInterface: %s (timeout=%ds)", ifname.c_str(), timeout_sec);

    for (int i = 0; i < timeout_sec; ++i) {
        if (IsInterfaceExists(ifname)) {
            LOGI("WaitForInterface: %s found after %ds", ifname.c_str(), i + 1);
            return true;
        }
        LOGD("WaitForInterface: waiting %d/%d ...", i + 1, timeout_sec);
        sleep(IFACE_WAIT_INTERVAL_S);
    }

    LOGE("WaitForInterface: %s timed out", ifname.c_str());
    return false;
}

bool FourGSetupController::BringInterfaceUp(const std::string &ifname) {
    LOGI("BringInterfaceUp: %s", ifname.c_str());

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        LOGE("BringInterfaceUp: socket failed: %s", strerror(errno));
        return false;
    }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname.c_str(), IFNAMSIZ - 1);

    if (ioctl(fd, SIOCGIFFLAGS, &ifr) < 0) {
        LOGE("BringInterfaceUp: get flags failed: %s", strerror(errno));
        close(fd);
        return false;
    }

    if (ifr.ifr_flags & IFF_UP) {
        LOGI("BringInterfaceUp: %s already up", ifname.c_str());
        close(fd);
        return true;
    }

    ifr.ifr_flags |= IFF_UP;
    if (ioctl(fd, SIOCSIFFLAGS, &ifr) < 0) {
        LOGE("BringInterfaceUp: set flags failed: %s", strerror(errno));
        close(fd);
        return false;
    }

    if (ioctl(fd, SIOCGIFFLAGS, &ifr) < 0) {
        LOGE("BringInterfaceUp: verify flags failed: %s", strerror(errno));
        close(fd);
        return false;
    }

    close(fd);
    LOGI("BringInterfaceUp: %s up (flags=0x%x)", ifname.c_str(), ifr.ifr_flags);
    return true;
}

bool FourGSetupController::BringInterfaceDown(const std::string &ifname) {
    LOGI("BringInterfaceDown: %s", ifname.c_str());

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        LOGE("BringInterfaceDown: socket failed: %s", strerror(errno));
        return false;
    }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname.c_str(), IFNAMSIZ - 1);

    if (ioctl(fd, SIOCGIFFLAGS, &ifr) < 0) {
        LOGE("BringInterfaceDown: get flags failed: %s", strerror(errno));
        close(fd);
        return false;
    }

    ifr.ifr_flags &= ~IFF_UP;
    if (ioctl(fd, SIOCSIFFLAGS, &ifr) < 0) {
        LOGE("BringInterfaceDown: set flags failed: %s", strerror(errno));
        close(fd);
        return false;
    }

    close(fd);
    LOGI("BringInterfaceDown: %s down", ifname.c_str());
    return true;
}

// ============================================================
// 串口与AT指令
// ============================================================

int FourGSetupController::OpenSerial(const std::string &device) {
    int fd = open(device.c_str(), O_RDWR | O_NOCTTY | O_NDELAY | O_CLOEXEC);
    if (fd < 0) {
        LOGE("OpenSerial: %s failed: %s", device.c_str(), strerror(errno));
        return -1;
    }

    struct termios options;
    tcgetattr(fd, &options);

    cfsetispeed(&options, B115200);
    cfsetospeed(&options, B115200);

    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;
    options.c_cflag &= ~PARENB;
    options.c_cflag &= ~CSTOPB;
    options.c_cflag |= CLOCAL | CREAD;

    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    options.c_oflag &= ~OPOST;

    options.c_cc[VMIN] = 0;
    options.c_cc[VTIME] = 10;

    tcsetattr(fd, TCSANOW, &options);
    tcflush(fd, TCIOFLUSH);

    return fd;
}

std::string FourGSetupController::FindTtyDevice() {
    const char *priority_ports[] = {"/dev/ttyUSB2", "/dev/ttyUSB4", "/dev/ttyUSB3"};
    for (const char *port : priority_ports) {
        struct stat st;
        if (stat(port, &st) == 0 && S_ISCHR(st.st_mode)) {
            LOGI("FindTtyDevice: %s", port);
            return port;
        }
    }

    for (int i = 5; i < 20; ++i) {
        std::string dev = "/dev/ttyUSB" + std::to_string(i);
        struct stat st;
        if (stat(dev.c_str(), &st) == 0 && S_ISCHR(st.st_mode)) {
            LOGI("FindTtyDevice: %s", dev.c_str());
            return dev;
        }
    }

    LOGW("FindTtyDevice: not found, default /dev/ttyUSB2");
    return "/dev/ttyUSB2";
}

bool FourGSetupController::SendATCommand(const std::string &tty_dev, const std::string &at_cmd,
                                         std::string &response, int timeout_ms) {
    int fd = OpenSerial(tty_dev);
    if (fd < 0) {
        return false;
    }

    std::string cmd = at_cmd + "\r\n";
    if (write(fd, cmd.c_str(), cmd.size()) < 0) {
        LOGE("SendATCommand: write failed: %s", strerror(errno));
        close(fd);
        return false;
    }
    LOGI("SendATCommand: >>> %s", at_cmd.c_str());

    char buffer[256] = {0};
    response.clear();
    auto start = GetSystemTickMs();

    while (GetSystemTickMs() - start < static_cast<uint64_t>(timeout_ms)) {
        ssize_t n = read(fd, buffer, sizeof(buffer) - 1);
        if (n > 0) {
            buffer[n] = '\0';
            response.append(buffer, n);
        }

        if (response.find("OK") != std::string::npos ||
            response.find("ERROR") != std::string::npos) {
            break;
        }

        SleepMs(10);
    }

    close(fd);
    LOGI("SendATCommand: <<< %s", response.c_str());
    return response.find("OK") != std::string::npos;
}

bool FourGSetupController::ReadQCCID(const std::string &tty_dev, std::string &iccid) {
    std::string response;
    SendATCommand(tty_dev, "ATE0", response);

    for (int i = 0; i < APN_MAX_RETRIES; ++i) {
        response.clear();
        if (!SendATCommand(tty_dev, "AT+QCCID", response)) {
            LOGW("ReadQCCID: retry %d/%d failed", i + 1, APN_MAX_RETRIES);
            SleepMs(1000);
            continue;
        }

        std::regex pattern(R"(\+QCCID:\s*(\d+))");
        std::smatch match;
        if (std::regex_search(response, match, pattern) && match.size() > 1) {
            iccid = match[1].str();
            LOGI("ReadQCCID: %s", iccid.c_str());
            return true;
        }

        LOGW("ReadQCCID: parse failed, retry %d/%d", i + 1, APN_MAX_RETRIES);
        SleepMs(1000);
    }

    LOGE("ReadQCCID: failed after %d attempts", APN_MAX_RETRIES);
    return false;
}

std::string FourGSetupController::GetApnByIccid(const std::string &iccid) {
    if (iccid.size() < 6) {
        LOGW("GetApnByIccid: ICCID too short: %s", iccid.c_str());
        return "";
    }

    std::string prefix = iccid.substr(0, 6);

    if (prefix == "893204") {
        LOGI("GetApnByIccid: bicsapn (BICS)");
        return "bicsapn";
    }
    if (prefix == "893301") {
        LOGI("GetApnByIccid: orange.m2m.spec (Orange)");
        return "orange.m2m.spec";
    }
    if (prefix == "891030") {
        LOGI("GetApnByIccid: altanwifi (Altan)");
        return "altanwifi";
    }

    LOGW("GetApnByIccid: unknown prefix %s", prefix.c_str());
    return "";
}

bool FourGSetupController::ConfigureApn() {
    LOGI("ConfigureApn: start");

    std::string tty_dev = FindTtyDevice();
    LOGI("ConfigureApn: tty=%s", tty_dev.c_str());

    std::string iccid;
    if (!ReadQCCID(tty_dev, iccid)) {
        LOGE("ConfigureApn: read ICCID failed");
        return false;
    }

    std::string apn = GetApnByIccid(iccid);
    if (apn.empty()) {
        LOGW("ConfigureApn: no matching APN, skip");
        return true;
    }

    std::string qnetdev_cmd = "AT+QNETDEVCTL=3,1,1";
    std::string pdp_cmd = "AT+CGDCONT=1,\"IPV4V6\",\"" + apn + "\"";
    std::string combined_cmd = qnetdev_cmd + "\r\n" + pdp_cmd;

    std::string response;
    bool ret = SendATCommand(tty_dev, combined_cmd, response, 3000);

    if (ret) {
        LOGI("ConfigureApn: APN '%s' success", apn.c_str());
    } else {
        LOGE("ConfigureApn: APN '%s' failed", apn.c_str());
    }

    return ret;
}

// ============================================================
// DHCP客户端
// ============================================================

bool FourGSetupController::StartDhcpClient(const std::string &ifname) {
    LOGI("StartDhcpClient: %s", ifname.c_str());

    StopDhcpClient();

    std::string pid_file = "/var/run/udhcpc." + ifname + ".pid";
    std::string cmd = "udhcpc -i " + ifname + " -p " + pid_file +
                      " -x hostname:Sweep -s /usr/share/udhcpc/default.script -S &";

    int ret = system(cmd.c_str());
    if (ret != 0) {
        LOGE("StartDhcpClient: ret=%d", ret);
        return false;
    }

    LOGI("StartDhcpClient: %s success", ifname.c_str());
    return true;
}

bool FourGSetupController::StopDhcpClient() {
    std::string pid_file = "/var/run/udhcpc.usb0.pid";
    std::ifstream pf(pid_file);
    if (pf.is_open()) {
        std::string pid_str;
        std::getline(pf, pid_str);
        pf.close();

        if (!pid_str.empty()) {
            int pid = std::stoi(pid_str);
            kill(pid, SIGTERM);
            LOGI("StopDhcpClient: killed pid=%d", pid);
        }
    }

    system("killall udhcpc 2>/dev/null");
    return true;
}

// ============================================================
// 完整启动/关闭流程
// ============================================================

bool FourGSetupController::Start4G(const std::string &ifname) {
    LOGI("Start4G: ...");

    mkdir("/tmp/4g", 0755);

    if (!PowerUp()) {
        LOGE("Start4G: PowerUp failed");
        return false;
    }

    if (!WaitForInterface(ifname, 10)) {
        LOGE("Start4G: WaitForInterface(%s) failed", ifname.c_str());
        return false;
    }

    if (!BringInterfaceUp(ifname)) {
        LOGE("Start4G: BringInterfaceUp(%s) failed", ifname.c_str());
        return false;
    }

    SleepMs(2000);

    ConfigureApn();

    if (!StartDhcpClient(ifname)) {
        LOGE("Start4G: StartDhcpClient(%s) failed", ifname.c_str());
        return false;
    }

    LOGI("Start4G: success");
    return true;
}

bool FourGSetupController::Stop4G(const std::string &ifname) {
    LOGI("Stop4G: ...");

    StopDhcpClient();
    BringInterfaceDown(ifname);

    if (!PowerDown()) {
        LOGE("Stop4G: PowerDown failed");
        return false;
    }

    LOGI("Stop4G: success");
    return true;
}

}  // namespace LDSpace
