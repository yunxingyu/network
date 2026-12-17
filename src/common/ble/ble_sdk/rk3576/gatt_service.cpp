#include "gatt_service.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "file_utils.h"
#include "ld_log.h"
#include "ld_ble_protocol.h"
#include "date_time.h"
#include <string>
#include <thread>
#include <deque>
#include <condition_variable>
#include <memory>
#include "RkBtBase.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <ctype.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <errno.h>

static const char *DIS_REASON_ID[] =
{
	"UNKNOW",
	"TIMEOUT",
	"LOCAL_HOST",
	"REMOTE",
	"AUTH_FAILURE",
	"LOCAL_HOST_SUSPEND",
};

static int GetPsPid(const char *process_name) {
    DIR *dir;
    struct dirent *entry;
    char path[512] = {0};
    char cmdline[256] = {0};
    FILE *fp;
    unsigned int pid = 0;
    
    if (process_name == NULL || process_name[0] == '\0') {
        return 0;
    }
    
    // 打开 /proc 目录
    dir = opendir("/proc");
    if (dir == NULL) {
        perror("opendir /proc failed");
        return 0;
    }
    
    // 遍历所有数字目录（进程目录）
    while ((entry = readdir(dir)) != NULL) {
        // 检查目录名是否为数字（PID）
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }
        
        // 读取 /proc/PID/cmdline
        snprintf(path, sizeof(path), "/proc/%s/cmdline", entry->d_name);
        fp = fopen(path, "r");
        if (fp == NULL) {
            continue;
        }
        
        // 读取命令行内容
        size_t n = fread(cmdline, 1, sizeof(cmdline) - 1, fp);
        fclose(fp);
        
        if (n == 0) {
            continue;
        }
        cmdline[n] = '\0';
        
        // cmdline 以 '\0' 分隔参数，将内部 '\0' 替换为空格便于搜索
        for (size_t i = 0; i < n; i++) {
            if (cmdline[i] == '\0') {
                cmdline[i] = ' ';
            }
        }
        
        // 检查是否包含进程名
        // 匹配完整路径或仅进程名
        if (strstr(cmdline, process_name) != NULL) {
            pid = (unsigned int)atoi(entry->d_name);
            break;  // 找到第一个匹配即返回
        }
        
        // 同时检查 /proc/PID/comm（更准确的进程名）
        snprintf(path, sizeof(path), "/proc/%s/comm", entry->d_name);
        fp = fopen(path, "r");
        if (fp != NULL) {
            if (fgets(cmdline, sizeof(cmdline), fp) != NULL) {
                // 去除换行符
                cmdline[strcspn(cmdline, " ")] = '\0';
                
                if (strcmp(cmdline, process_name) == 0) {
                    pid = (unsigned int)atoi(entry->d_name);
                    fclose(fp);
                    break;
                }
            }
            fclose(fp);
        }
    }
    
    closedir(dir);
    return pid;
}

static int KillTask(const char *process_name) {
    DIR *dir;
    struct dirent *entry;
    char path[256];
    char cmdline[256];
    FILE *fp;
    pid_t pid = 0;
    int found = 0;
    
    if (process_name == NULL || process_name[0] == '\0') {
        fprintf(stderr, "Invalid process name ");
        return -1;
    }
    
    // 防止自杀
    if (strstr(process_name, "self") != NULL || 
        atoi(process_name) == getpid()) {
        fprintf(stderr, "Cannot kill self ");
        return -1;
    }
    
    // 打开 /proc 目录
    dir = opendir("/proc");
    if (dir == NULL) {
        perror("opendir /proc failed");
        return -1;
    }
    
    // 遍历查找进程
    while ((entry = readdir(dir)) != NULL) {
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }
        
        pid = atoi(entry->d_name);
        
        // 跳过自身
        if (pid == getpid() || pid == 0) {
            continue;
        }
        
        // 方法1: 检查 /proc/PID/comm (准确的进程名)
        snprintf(path, sizeof(path), "/proc/%d/comm", pid);
        fp = fopen(path, "r");
        if (fp != NULL) {
            if (fgets(cmdline, sizeof(cmdline), fp) != NULL) {
                cmdline[strcspn(cmdline, " ")] = '\0';
                
                if (strcmp(cmdline, process_name) == 0) {
                    found = 1;
                    fclose(fp);
                    break;
                }
            }
            fclose(fp);
        }
        
        // 方法2: 检查 /proc/PID/cmdline (完整命令行)
        snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
        fp = fopen(path, "r");
        if (fp != NULL) {
            size_t n = fread(cmdline, 1, sizeof(cmdline) - 1, fp);
            fclose(fp);
            
            if (n > 0) {
                cmdline[n] = '\0';
                for (size_t i = 0; i < n; i++) {
                    if (cmdline[i] == '\0') cmdline[i] = ' ';
                }
                
                if (strstr(cmdline, process_name) != NULL) {
                    found = 1;
                    break;
                }
            }
        }
    }
    
    closedir(dir);
    
    if (!found) {
        fprintf(stderr, "Process '%s' not found ", process_name);
        return -1;
    }
    
    // 发送 SIGTERM 信号 (优雅终止)
    LOGD("Killing process '%s' (PID: %d)... ", process_name, pid);
    
    if (kill(pid, SIGTERM) < 0) {
        perror("kill SIGTERM failed");
        
        // 如果 SIGTERM 失败，尝试 SIGKILL (强制终止)
        LOGD("Trying SIGKILL... ");
        if (kill(pid, SIGKILL) < 0) {
            perror("kill SIGKILL failed");
            return -1;
        }
    }
    
    // 等待进程终止 (最多3秒)
    int retries = 30;
    while (retries-- > 0) {
        if (kill(pid, 0) < 0 && errno == ESRCH) {
            LOGD("Process '%s' terminated successfully ", process_name);
            return 0;
        }
        usleep(100000);  // 100ms
    }
    
    fprintf(stderr, "Process '%s' may still be running ", process_name);
    return -1;
}

// 转换为字符串的函数
inline const char* RKBTStateToString(RK_BT_STATE state) {
    switch (state) {
        /* adapter state */
        case RK_BT_STATE_NONE:           return "RK_BT_STATE_NONE";
        case RK_BT_STATE_INIT_OFF:       return "RK_BT_STATE_INIT_OFF";
        case RK_BT_STATE_INIT_ON:        return "RK_BT_STATE_INIT_ON";
        case RK_BT_STATE_TURNING_ON:     return "RK_BT_STATE_TURNING_ON";
        case RK_BT_STATE_TURNING_OFF:    return "RK_BT_STATE_TURNING_OFF";

        /* adapter SCAN state */
        case RK_BT_STATE_SCAN_STARTED:       return "RK_BT_STATE_SCAN_STARTED";
        case RK_BT_STATE_SCAN_START_FAILED:  return "RK_BT_STATE_SCAN_START_FAILED";
        case RK_BT_STATE_SCAN_NEW_REMOTE_DEV: return "RK_BT_STATE_SCAN_NEW_REMOTE_DEV";
        case RK_BT_STATE_SCAN_DEL_REMOTE_DEV: return "RK_BT_STATE_SCAN_DEL_REMOTE_DEV";
        case RK_BT_STATE_SCAN_CHG_REMOTE_DEV: return "RK_BT_STATE_SCAN_CHG_REMOTE_DEV";
        case RK_BT_STATE_SCAN_STOPPED:       return "RK_BT_STATE_SCAN_STOPPED";

        /* device state */
        case RK_BT_STATE_DISCONN_FAILED:              return "RK_BT_STATE_DISCONN_FAILED";
        case RK_BT_STATE_DISCONN:                     return "RK_BT_STATE_DISCONN";
        case RK_BT_STATE_BLE_DISCONN:                 return "RK_BT_STATE_BLE_DISCONN";
        case RK_BT_STATE_DISCONN_ALREADY:             return "RK_BT_STATE_DISCONN_ALREADY";
        case RK_BT_STATE_CONNECT_FAILED:              return "RK_BT_STATE_CONNECT_FAILED";
        case RK_BT_STATE_CONNECT_BLE_FAILED:          return "RK_BT_STATE_CONNECT_BLE_FAILED";
        case RK_BT_STATE_CONNECT_FAILED_INVAILD_ADDR: return "RK_BT_STATE_CONNECT_FAILED_INVAILD_ADDR";
        case RK_BT_STATE_CONNECT_FAILED_NO_FOUND_DEVICE: return "RK_BT_STATE_CONNECT_FAILED_NO_FOUND_DEVICE";
        case RK_BT_STATE_CONNECT_FAILED_SCANNING:     return "RK_BT_STATE_CONNECT_FAILED_SCANNING";
        case RK_BT_STATE_CONNECTED_ALREADY:           return "RK_BT_STATE_CONNECTED_ALREADY";
        case RK_BT_STATE_CONNECTED:                   return "RK_BT_STATE_CONNECTED";
        case RK_BT_STATE_SPP_CONNECTED:               return "RK_BT_STATE_SPP_CONNECTED";
        case RK_BT_STATE_SPP_RECV_DATA:               return "RK_BT_STATE_SPP_RECV_DATA";
        case RK_BT_STATE_SPP_DISCONNECTED:            return "RK_BT_STATE_SPP_DISCONNECTED";
        case RK_BT_STATE_BLE_CONNECTED:               return "RK_BT_STATE_BLE_CONNECTED";
        case RK_BT_STATE_BOND_NONE:                   return "RK_BT_STATE_BOND_NONE";
        case RK_BT_STATE_BONDED:                      return "RK_BT_STATE_BONDED";
        case RK_BT_STATE_BLE_BONDED:                  return "RK_BT_STATE_BLE_BONDED";
        case RK_BT_STATE_PAIR_NONE:                   return "RK_BT_STATE_PAIR_NONE";
        case RK_BT_STATE_BLE_PAIR_NONE:               return "RK_BT_STATE_BLE_PAIR_NONE";
        case RK_BT_STATE_PAIR_FAILED:                 return "RK_BT_STATE_PAIR_FAILED";
        case RK_BT_STATE_BLE_PAIR_FAILED:             return "RK_BT_STATE_BLE_PAIR_FAILED";
        case RK_BT_STATE_PAIRED:                      return "RK_BT_STATE_PAIRED";
        case RK_BT_STATE_BLE_PAIRED:                  return "RK_BT_STATE_BLE_PAIRED";
        case RK_BT_STATE_DEL_DEV_OK:                  return "RK_BT_STATE_DEL_DEV_OK";
        case RK_BT_STATE_DEL_DEV_FAILED:              return "RK_BT_STATE_DEL_DEV_FAILED";
        case RK_BT_STATE_INFO_CHANGE:                 return "RK_BT_STATE_INFO_CHANGE";

        /* adapter state */
        case RK_BT_STATE_ADAPTER_POWER_ON:            return "RK_BT_STATE_ADAPTER_POWER_ON";
        case RK_BT_STATE_ADAPTER_POWER_OFF:           return "RK_BT_STATE_ADAPTER_POWER_OFF";
        case RK_BT_STATE_ADAPTER_DISCOVERYABLED:      return "RK_BT_STATE_ADAPTER_DISCOVERYABLED";
        case RK_BT_STATE_ADAPTER_NO_DISCOVERYABLED:   return "RK_BT_STATE_ADAPTER_NO_DISCOVERYABLED";
        case RK_BT_STATE_ADAPTER_PAIRABLED:           return "RK_BT_STATE_ADAPTER_PAIRABLED";
        case RK_BT_STATE_ADAPTER_NO_PAIRABLED:        return "RK_BT_STATE_ADAPTER_NO_PAIRABLED";
        case RK_BT_STATE_ADAPTER_SCANNING:            return "RK_BT_STATE_ADAPTER_SCANNING";
        case RK_BT_STATE_ADAPTER_NO_SCANNING:         return "RK_BT_STATE_ADAPTER_NO_SCANNING";
        case RK_BT_STATE_ADAPTER_NAME_CHANGE:         return "RK_BT_STATE_ADAPTER_NAME_CHANGE";
        case RK_BT_STATE_ADAPTER_BLE_ADV_START:       return "RK_BT_STATE_ADAPTER_BLE_ADV_START";
        case RK_BT_STATE_ADAPTER_BLE_ADV_STOP:        return "RK_BT_STATE_ADAPTER_BLE_ADV_STOP";
        case RK_BT_STATE_ADAPTER_BLE_ADV_ERR:         return "RK_BT_STATE_ADAPTER_BLE_ADV_ERR";
        case RK_BT_STATE_ADAPTER_LOCAL_NAME:          return "RK_BT_STATE_ADAPTER_LOCAL_NAME";

        /* common cmd resp */
        case RK_BT_STATE_COMMAND_RESP_ERR: return "RK_BT_STATE_COMMAND_RESP_ERR";
        case RK_BT_STATE_COMMAND_RESP_OK:  return "RK_BT_STATE_COMMAND_RESP_OK";

        /* a2dp transport */
        case RK_BT_STATE_TRANSPORT_IDLE:        return "RK_BT_STATE_TRANSPORT_IDLE";
        case RK_BT_STATE_TRANSPORT_PENDING:     return "RK_BT_STATE_TRANSPORT_PENDING";
        case RK_BT_STATE_TRANSPORT_REQUESTING:  return "RK_BT_STATE_TRANSPORT_REQUESTING";
        case RK_BT_STATE_TRANSPORT_ACTIVE:      return "RK_BT_STATE_TRANSPORT_ACTIVE";
        case RK_BT_STATE_TRANSPORT_SUSPENDING:  return "RK_BT_STATE_TRANSPORT_SUSPENDING";
        case RK_BT_STATE_TRANSPORT_VOLUME:      return "RK_BT_STATE_TRANSPORT_VOLUME";

        /* avrcp */
        case RK_BT_STATE_SINK_PLAY:      return "RK_BT_STATE_SINK_PLAY";
        case RK_BT_STATE_SINK_PAUSE:     return "RK_BT_STATE_SINK_PAUSE";
        case RK_BT_STATE_SINK_STOP:      return "RK_BT_STATE_SINK_STOP";
        case RK_BT_STATE_SINK_TRACK:     return "RK_BT_STATE_SINK_TRACK";
        case RK_BT_STATE_SINK_POSITION:  return "RK_BT_STATE_SINK_POSITION";

        /* a2dp event */
        case RK_BT_STATE_SINK_ADD: return "RK_BT_STATE_SINK_ADD";
        case RK_BT_STATE_SINK_DEL: return "RK_BT_STATE_SINK_DEL";
        case RK_BT_STATE_SRC_ADD:  return "RK_BT_STATE_SRC_ADD";
        case RK_BT_STATE_SRC_DEL:  return "RK_BT_STATE_SRC_DEL";

        case RK_BT_STATE_ANCS: return "RK_BT_STATE_ANCS";

        default: return "UNKNOWN_STATE";
    }
}

GattServer *GattServer::instance_ = nullptr;
std::mutex GattServer::instance_mutex_;
RkBtContent GattServer::bt_content_;
BTConnectionCallBack    GattServer::bt_connection_callback_ = nullptr;
BTWriteMsgCallback      GattServer::bt_gatts_char_write_req_callback_ = nullptr;

namespace {

// BLE 单连接状态 + 串行控制队列。
// 为什么需要控制线程：rk SDK 的 rk_ble_adv_stop / rk_ble_adv_start / rk_bt_disconnect_by_addr
// 都是同步 D-Bus 调用；原先在蓝牙状态回调线程里直接调或另起 detached 线程调，既违反 SDK
// “回调里禁止阻塞”的约束，又会和 BleClient 线程的 rk_ble_adv_start 并发乱序执行——典型后果是
// 断连重开广播后迟到的 adv_stop 把广播又关了（两人都连不上）/ 迟到的踢人断开了新连上的设备。
struct KickedDevice {
    char addr[18] = {0};
    uint64_t ms = 0;
};

struct BleConnState {
    std::mutex conn_mutex;
    char active_addr[18] = {0};
    char active_type[7] = {0};
    uint64_t epoch = 0;   // 每次有效连接建立/断开递增，用于丢弃过期的异步控制任务
    KickedDevice kicked[4];   // 最近被拒/正在踢的设备地址（用于识别/吞掉它们的断连事件）

    std::mutex ctrl_mutex;
    std::condition_variable ctrl_cv;
    std::deque<std::function<void()>> ctrl_tasks;
    bool ctrl_running = false;
    std::thread ctrl_thread;

    ~BleConnState() {
        {
            std::lock_guard<std::mutex> lock(ctrl_mutex);
            ctrl_running = false;
        }
        ctrl_cv.notify_all();
        if (ctrl_thread.joinable()) {
            ctrl_thread.join();
        }
    }
};

BleConnState &BleState() {
    static BleConnState state;
    return state;
}

// 以下两个函数要求调用方已持有 state.conn_mutex
void AddKickedLocked(BleConnState &state, const char *addr) {
    const uint64_t now = GetCurrentTickMs();
    for (auto &k : state.kicked) {
        if (k.addr[0] != '\0' && now - k.ms > 10000) {
            k.addr[0] = '\0';
        }
    }
    for (auto &k : state.kicked) {
        if (strcmp(k.addr, addr) == 0) {
            k.ms = now;
            return;
        }
    }
    for (auto &k : state.kicked) {
        if (k.addr[0] == '\0') {
            snprintf(k.addr, sizeof(k.addr), "%s", addr);
            k.ms = now;
            return;
        }
    }
    // 表满：覆盖最旧的一条
    int oldest = 0;
    for (int i = 1; i < 4; ++i) {
        if (state.kicked[i].ms < state.kicked[oldest].ms) {
            oldest = i;
        }
    }
    snprintf(state.kicked[oldest].addr, sizeof(state.kicked[oldest].addr), "%s", addr);
    state.kicked[oldest].ms = now;
}

bool RemoveKickedLocked(BleConnState &state, const char *addr) {
    bool found = false;
    const uint64_t now = GetCurrentTickMs();
    for (auto &k : state.kicked) {
        if (k.addr[0] == '\0') {
            continue;
        }
        if (strcmp(k.addr, addr) == 0) {
            k.addr[0] = '\0';
            found = true;
        } else if (now - k.ms > 10000) {
            k.addr[0] = '\0';
        }
    }
    return found;
}

}  // namespace

GattServer *GattServer::GetInstance() {
    if (instance_ == nullptr) {
        instance_mutex_.lock();
        if (instance_ == nullptr) {
            instance_ = new GattServer();
        }
        instance_mutex_.unlock();
    }
    return instance_;
}

GattServer::GattServer() {}

GattServer::~GattServer() {}

void GattServer::Init(char *ble_name_chr, char *ble_broadcast) {
    struct bt_conf conf = {0};
	RkBleGattService *gatt = nullptr;

	/* 
	 * "read"
	 * "write"
	 * "indicate"
	 * "notify"
	 * "write-without-response"
	 * "encrypt-read"
	 */
	// FFF2: APP → 设备写通道，只需 write 相关属性
	// encrypt-write 触发 BLE 链路层 AES-CCM 加密（BlueZ 权限检查机制）
	static char* chr_write_props[] = {
		(char*)"write", (char*)"write-without-response",
		(char*)"encrypt-write", NULL
	};

	// FFF1: 设备 → APP 通知通道，只需 read/notify 相关属性
	// encrypt-read 触发链路层加密，notify 不能和 indicate 同时存在（BlueZ 拒绝注册）
	static char* chr_notify_props[] = {
		(char*)"read", (char*)"notify",
		(char*)"encrypt-read", NULL
	};

	//必须确定蓝牙是否已开启
	if (rk_bt_is_open()) {
		LOGW("GattServer::Init : GattServer already open !!!");
		return;
	}
    memset(&bt_content_, 0, sizeof(RkBtContent));
	//传统蓝牙的名字
	memset(bt_content_.bt_name, 0, sizeof(bt_content_.bt_name));
	//BLE设备广播的名字
	memset(bt_content_.ble_content.ble_name, 0, sizeof(bt_content_.ble_content.ble_name));


    Json::Value machine_info;
    if (JsoncppParseRead().ReadFileToJson(MACHINE_INFO_PATH, machine_info) == false) {
        LOGE("Read json from file %s failed", MACHINE_INFO_PATH);
        return;
    }
    std::string sn;
    if (machine_info.isMember("sn") && machine_info["sn"].isString()) {
        sn = machine_info["sn"].asString();
        LOGI("Serial Number [sn]: %s ", sn.c_str());
    }
    if (ble_name_chr == nullptr) {
        snprintf(ble_name_, sizeof(ble_name_), "MOWER_%s", sn.c_str() + 12);
    } else {
        snprintf(ble_name_, sizeof(ble_name_), ble_name_chr);
    }
    if (ble_broadcast == nullptr) {
        // broadcast_info_ 会原样填入 manufacturer data（前2字节作 manufacturer_id，其余进 manufacturer_data[25]）。
        // App 按 '_' 分割取第一段为 SN，故必须保证 SN 为首段且内部不含 '_'。
        // 第二段为协议版本号(见 BLE_PROTOCOL_VERSION_*)，App 据此判断安全模式：
        //   version>=2(SECURE) → 发明文；version 1(LEGACY) → 发应用层 AES。
        // 用版本号而非 "sec=1"：rk3576 SDK 把 manufacturer data 硬限 16 字节，SN 占满后只够 1 字符后缀，
        // "_2" 放得下，"_sec=1" 会被截断。与下方 crypto 策略同源于 BLE_DISABLE_APP_ENCRYPT 宏。
#if defined(BLE_DISABLE_APP_ENCRYPT)
        snprintf(broadcast_info_, sizeof(broadcast_info_), "%s_%d", sn.c_str(), BLE_PROTOCOL_VERSION_SECURE);
#else
        snprintf(broadcast_info_, sizeof(broadcast_info_), "%s_%d", sn.c_str(), BLE_PROTOCOL_VERSION_LEGACY);
#endif
    } else {
        snprintf(broadcast_info_, sizeof(broadcast_info_), ble_broadcast);
    }
    LOGI("ble_name_:%s, broadcast_info_:%s", ble_name_, broadcast_info_);

    // 传统蓝牙名字也需要设置，否则 rk_bt_init 通过 D-Bus 设置空串会触发 UTF-8 校验断言崩溃
    snprintf(bt_content_.bt_name, sizeof(bt_content_.bt_name) - 1, "%.30s", ble_name_);

    int len = snprintf(bt_content_.ble_content.ble_name, sizeof(bt_content_.ble_content.ble_name) - 1, "%.31s", ble_name_);
    if (len < 0) {
        // 错误处理
        LOGE("snprintf len[%d] < 0!",len);
        strcpy(bt_content_.ble_content.ble_name, "ERROR");
    } else if ((size_t)len >= sizeof(bt_content_.ble_content.ble_name)) {
        // 截断发生，记录日志或采取其他措施
        // 字符串已被安全截断，无需额外处理
        LOGE("snprintf len[%d] sizeof(bt_content_.ble_content.ble_name) [%lu]",len,sizeof(bt_content_.ble_content.ble_name));
    }

	// IO 能力设置：
	// IO_CAPABILITY_NOINPUTNOOUTPUT = JustWorks，Android 每次都必须弹框（canBondWithoutDialog=false）
	// IO_CAPABILITY_DISPLAYYESNO = Numeric Comparison，配合 JustWorksRepairing=always 可静默重配对
	// phone.log 分析：BOND_STATE_CHANGED 每 3 秒广播一次，每次触发新弹框，根源是 JustWorks 无法静默
	bt_content_.io_capability = IO_CAPABILITY_DISPLAYYESNO;

	//如果要开启文件传输功能，buildroot必须打开BR2_TOOLCHAIN_GLIBC_GCONV_LIBS_COPY配置,且必须全部clean重新编译
	//Buildroot: Must be enable BR2_TOOLCHAIN_GLIBC_GCONV_LIBS_COPY
	//OBEX: OPP(File transfer)/PBAP/MAP
	//bt_content_.profile |= PROFILE_OBEX;

	// 使能蓝牙
	bt_content_.profile |= PROFILE_BLE;
	if (bt_content_.profile & PROFILE_BLE) {
		/* GATT SERVICE/CHARACTERISTIC */
		//SERVICE_UUID
		gatt = &(bt_content_.ble_content.gatt_instance[0]);
		gatt->server_uuid.uuid = LD_NET_CFG_BLUEZ_SERVICE_UUID;
		gatt->chr_uuid[0].uuid = LD_NET_CFG_WRITE_UUID;
		gatt->chr_uuid[0].chr_props = chr_write_props;   // FFF2: 写通道

		gatt->chr_uuid[1].uuid = LD_NET_CFG_NOTIFY_CHARACTERISTIC;
		gatt->chr_uuid[1].chr_props = chr_notify_props;  // FFF1: 通知通道
		gatt->chr_cnt = 2;

		//SERVICE_UUID1
		/*
		gatt = &(bt_content_.ble_content.gatt_instance[1]);
		gatt->server_uuid.uuid = SERVICE_UUID1;
		gatt->chr_uuid[0].uuid = BLE_UUID_SEND1;
		gatt->chr_uuid[0].chr_props = chr_props;
		gatt->chr_uuid[1].uuid = BLE_UUID_RECV1;
		gatt->chr_uuid[1].chr_props = chr_props;
		gatt->chr_cnt = 2;
		*/

		bt_content_.ble_content.srv_cnt = 1;

		/* Fill adv data */
		/* Appearance（改用协议版本号后，_2 数据段=16B 在 16 字节配额内放得下，Appearance 可保留） */
		bt_content_.ble_content.Appearance = 0x0080;
        
		/* Tx power */
		//bt_content_.ble_content.tx_power = 0x00;

		/* manufacturer data - broadcast_info as payload for APP to parse */
		/* 将 broadcast_info_ 前2字节作为 manufacturer_id，其余放入 manufacturer_data，
		   使 APP 端读取的完整 manufacturer data 即为 broadcast_info_ 原始字符串 */
        int blen = strlen(broadcast_info_);
        if (blen >= 2) {
            memcpy(&bt_content_.ble_content.manufacturer_id, broadcast_info_, 2);
            int data_len = blen - 2;
            if (data_len > (int)sizeof(bt_content_.ble_content.manufacturer_data)) {
                data_len = sizeof(bt_content_.ble_content.manufacturer_data);
            }
            memcpy(bt_content_.ble_content.manufacturer_data, broadcast_info_ + 2, data_len);
        } else {
            bt_content_.ble_content.manufacturer_id = 0x0059;
            memcpy(bt_content_.ble_content.manufacturer_data, broadcast_info_, blen);
        }

        /* Service UUID */
		bt_content_.ble_content.adv_server_uuid.uuid = DEFAULT_CHAR_UUID2;

		//callback
		bt_content_.ble_content.cb_ble_recv_fun = BtTestBleRecvDataCallback;
	}
    //注册蓝牙的事件回调，参考RK_BT_STATE（RkBtBase.h）
    //切记不能再bt_test_state_cb函数里面做任何阻塞的操作
    //这里仅反馈event
	rk_bt_register_state_callback(BtTestStateCb);
    rk_bt_register_vendor_callback(BtRegisterVendorCallback);

	// 注册认证回调：当手机端触发配对时，SDK 会调用 AuthFunc
	bt_content_.cb_auth_func = GattServer::AuthFunc;

	//default state
	bt_content_.init = false;
	bt_content_.connecting = false;
	bt_content_.scanning = false;
	bt_content_.discoverable = false;
	bt_content_.pairable = false;
	bt_content_.power = false;

	//bt config file
	memset(&conf, 0, sizeof(struct bt_conf));
	// 使用纯 LE 模式，避免 Classic BT 触发 CTKD 双重配对路径
	// 日志分析：dual 模式下 Android 会同时发起 BR/EDR 和 BLE 配对，导致重复弹框
	conf.mode = "le";
	//0 = disable timer, i.e. stay discoverable forever
	conf.discoverableTimeout = "1800";
    conf.Class = "0x240414";
    conf.BleName = bt_content_.ble_content.ble_name;

	// SSP=on 保留 Just Works 流程支持
	// SecureConnections=on: 加密模式必须开启，建立 AES-128 加密链路
	// 注意：需配合 IO_CAPABILITY_DISPLAYYESNO + JustWorksRepairing=always
	// 才能保证首次配对只弹一次框，后续重连静默处理，不会触发配对弹框循环
	// （历史问题：NOINPUTNOOUTPUT + SecureConnections=on 会在已连接链路上反复发 Security_Request）
	conf.ssp = "on";
	conf.SecureConnections = "on";
	bt_content_.pincode = "1234";

	//gatt client (default true)
	//conf.gatt_client = "false";

	conf.gatt_client_cache = "no";
    CreateBtConf(&conf);
    //开启debug log，log默认存储在/var/log/message
    rk_debug_init(true);
    rk_ble_set_adv_interval(0x0020,0x01E0);
	int max_retries = 3;
	do {
		if (!rk_bt_init(&bt_content_))
			break;
	} while (--max_retries);

	if (!bt_content_.init) {
		LOGE("bt_test_init failed!!!");
		return;
	}

	// 复位单连接状态并启动 BLE 控制线程
	{
		BleConnState &st = BleState();
		{
			std::lock_guard<std::mutex> lock(st.conn_mutex);
			st.active_addr[0] = '\0';
			st.active_type[0] = '\0';
			st.epoch++;
			for (auto &k : st.kicked) {
				k.addr[0] = '\0';
				k.ms = 0;
			}
		}
		std::lock_guard<std::mutex> ctrl_lock(st.ctrl_mutex);
		if (!st.ctrl_running) {
			st.ctrl_running = true;
			st.ctrl_tasks.clear();
			st.ctrl_thread = std::thread(&GattServer::BleCtrlLoop);
		}
	}

	// rk_bt_set_discoverable(true);
}

bool GattServer::BtRegisterVendorCallback(bool enable) {
	if (enable == true) {
        KillTask("brcm_patchram_plus1");
        KillTask("rtk_hciattach");
        KillTask("rk_hciattach");
        KillTask("bluetoothd");
        KillTask("obexd");
        KillTask("hcidump");
		//Start bluetoothd daemon
		BtStartBluetoothd();
	} else {
		BtDeinitVendor();
	}
	return true;
}

bool GattServer::BtDeinitVendor(void) {
	//CLEAN
	system("/etc/init.d/S40bluetooth stop");
	system("busybox ps | grep '[/]usr/bin/dbus-daemon' | awk '{print $1}' | xargs kill -9");

	KillTask("bluetoothd");
	KillTask("obexd");

	//audio server deinit
	KillTask("bluealsa");
	KillTask("bluealsa-alay");

	//vendor deinit
	//exec_command_system("hciconfig hci0 down sleep 0.2");
	KillTask("brcm_patchram_plus1");
	KillTask("rtk_hciattach");
	KillTask("rk_hciattach");
	return true;
}

bool GattServer::BtStartBluetoothd(void) {
    int times = 100;
    system("/usr/libexec/bluetooth/bluetoothd -C -n -E -P profile,battery,hostname,gap,wiimote,mcp,bap,vcp,asha -f /data/main.conf &");

	do {
		if (GetPsPid("bluetoothd"))
            break;
			
		usleep(100 *1000);

		if (times == 0) {
			LOGD("bluetoothd not init!");
			return false;
		}
	} while (times--);

	//debug
	usleep(500 * 1000);

	//obexd
	if (bt_content_.profile & PROFILE_OBEX) {
		system("export $(dbus-launch)");
		system("/usr/libexec/bluetooth/obexd -r /userdata/ -a -n &");
		//check bluetoothd
		times = 100;
		do {
			if (GetPsPid("obexd")) {
                break;
            }
				
			usleep(100 *1000);

			if (times == 0) {
				return false;
			}
		} while (times--);
	}

	return true;
}

int GattServer::CreateBtConf(struct bt_conf *conf) {
	FILE* fp;
	char cmdline[256] = {0};

	fp = fopen(BT_CONF_DIR, "wt+");
	if (NULL == fp)
		return -1;

	fputs("[General]\n", fp);

	//DiscoverableTimeout
	if (conf->discoverableTimeout) {
		sprintf(cmdline, "DiscoverableTimeout = %s\n", conf->discoverableTimeout);
		fputs(cmdline, fp);
	}

	//BleName
	if (conf->BleName) {
		sprintf(cmdline, "BleName = %s\n", conf->BleName);
		fputs(cmdline, fp);
	}

	//class
	if (conf->Class) {
		sprintf(cmdline, "Class = %s\n", conf->Class);
		fputs(cmdline, fp);
	}

	//SSP
	if (conf->ssp) {
		sprintf(cmdline, "SSP = %s\n", conf->ssp);
		fputs(cmdline, fp);
	}

	//mode
	if (conf->mode) {
		sprintf(cmdline, "ControllerMode = %s\n", conf->mode);
		fputs(cmdline, fp);
	}

	//default always
	conf->JustWorksRepairing = "always";
	sprintf(cmdline, "JustWorksRepairing = %s\n", conf->JustWorksRepairing);
	fputs(cmdline, fp);

	//"SecureConnections"
	if (conf->SecureConnections) {
		sprintf(cmdline, "SecureConnections = %s\n", conf->SecureConnections);
		fputs(cmdline, fp);
	}

	// Privacy = off：关闭 RPA（Resolvable Private Address）
	// 日志分析：Privacy=on 导致每次 BT 栈重启生成新 RPA，Android 无法匹配历史 bond
	// （"no record of that device" × 3，两秒内地址从 12:A0 变为 0A:83）
	// 使用固定地址后，Android 可复用 bond 记录，无需重新配对
	sprintf(cmdline, "Privacy = off\n");
	fputs(cmdline, fp);
	fputs("\n", fp);

	//fputs("Experimental = true ", fp);
	fputs("[GATT]\n", fp);

	//#Cache = always 
	if (conf->gatt_client_cache) {
		memset(cmdline, 0, sizeof(cmdline));
		sprintf(cmdline, "Cache = %s\n", conf->gatt_client_cache);
		fputs(cmdline, fp);
	}

	if (conf->gatt_client) {
		memset(cmdline, 0, sizeof(cmdline));
		sprintf(cmdline, "Client = %s\n", conf->gatt_client);
		fputs(cmdline, fp);
	}

	fclose(fp);

	system("cat /data/main.conf");
	return 0;
}

/* rkbt_send_confirm is exported by librkwifibt.so but not declared in SDK headers */
extern "C" void rkbt_send_confirm(uint8_t *confirm, uint32_t *code);

/*
 * Function: handle bluetooth authentication event
 * Parameters:
 * @confirm: authentication request confirmation value
 * @code: authentication request code
 *
 * When RKBT_AUTH_CONFIRM arrives, MUST call rkbt_send_confirm to accept pairing.
 * Without this call, SDK treats it as no-response → pairing timeout → Android
 * re-initiates pairing → infinite pairing dialog loop.
 *
 * Return: NULL
 */
void GattServer::AuthFunc(uint8_t *confirm, uint32_t *code) {
	int val = *confirm;
	LOGD("auth event: val=%d", val);

	if (val == RKBT_AUTH_CONFIRM) {
		uint8_t v = RKBT_AUTH_CONFIRM;
		rkbt_send_confirm(&v, NULL);
		LOGD("pairing auto-accepted (JustWorks)");
	} else if (val == RKBT_AUTH_CANCEL) {
		LOGD("pairing cancelled by peer");
	} else {
		LOGE("invailed auth request: val=%d", val);
	}

	if (code)
		LOGD("Display code: %06u", *code);
}

// ==================== BLE 控制线程 ====================
// 启动/停止广播、按地址踢设备都统一进这个单线程串行执行：
// 1) 蓝牙状态回调线程里绝不直接调用阻塞的 SDK/D-Bus 接口；
// 2) 与 BleClient 线程的 BroadCast() 严格按入队顺序执行，避免“断连重开广播后又被迟到的
//    adv_stop 关掉”、“迟到的踢人任务把刚连上的新活动设备踢掉”等竞争。
void GattServer::BleCtrlLoop() {
	BleConnState &st = BleState();
	for (;;) {
		std::function<void()> task;
		{
			std::unique_lock<std::mutex> lock(st.ctrl_mutex);
			st.ctrl_cv.wait(lock, [&st]() { return !st.ctrl_tasks.empty() || !st.ctrl_running; });
			if (!st.ctrl_running) {
				break;
			}
			task = std::move(st.ctrl_tasks.front());
			st.ctrl_tasks.pop_front();
		}
		if (task) {
			task();
		}
	}
}

void GattServer::BleCtrlPost(std::function<void()> task) {
	BleConnState &st = BleState();
	{
		std::lock_guard<std::mutex> lock(st.ctrl_mutex);
		if (!st.ctrl_running) {
			LOGW("BLE control thread not running, drop task");
			return;
		}
		st.ctrl_tasks.push_back(std::move(task));
	}
	st.ctrl_cv.notify_one();
}

int GattServer::BleCtrlCallSync(std::function<int()> task) {
	struct SyncResult {
		std::mutex mutex;
		std::condition_variable cv;
		bool done = false;
		int ret = -1;
	};
	BleConnState &st = BleState();
	{
		std::lock_guard<std::mutex> lock(st.ctrl_mutex);
		if (!st.ctrl_running) {
			LOGW("BLE control thread not running, sync call failed");
			return -1;
		}
	}
	std::shared_ptr<SyncResult> result = std::make_shared<SyncResult>();
	BleCtrlPost([result, task]() {
		int r = task();
		{
			std::lock_guard<std::mutex> lock(result->mutex);
			result->ret = r;
			result->done = true;
		}
		result->cv.notify_one();
	});
	std::unique_lock<std::mutex> lock(result->mutex);
	if (!result->cv.wait_for(lock, std::chrono::seconds(3), [&result]() { return result->done; })) {
		LOGW("BLE control sync call timeout");
		return -1;
	}
	return result->ret;
}

// 单连接限制：只允许一台手机建立 BLE 连接。
// 第一个连接记为 active；后续其它地址的连接排队踢掉，且不向上层抛连接/断连事件，
// 避免破坏当前正在使用的那台手机的会话状态（connect_flag_ / PIN 校验 / 句柄缓存等）。
void GattServer::HandleBleConnectedEvent(RkBtRemoteDev *rdev) {
	char addr[18] = {0};
	char type[7] = {0};
	if (rdev != nullptr) {
		snprintf(addr, sizeof(addr), "%s", rdev->remote_address);
		snprintf(type, sizeof(type), "%s", rdev->remote_address_type);
	}

	bool accepted = false;
	bool newly_accepted = false;
	bool need_kick = false;
	char kick_addr[18] = {0};
	char kick_type[7] = {0};
	char active_copy[18] = {0};
	uint64_t my_epoch = 0;

	BleConnState &st = BleState();
	{
		std::lock_guard<std::mutex> lock(st.conn_mutex);
		snprintf(active_copy, sizeof(active_copy), "%s", st.active_addr);
		if (addr[0] == '\0') {
			// 事件里没带地址：无法判重，保持原行为放行
			accepted = true;
			newly_accepted = (st.active_addr[0] == '\0');
			if (newly_accepted) {
				st.epoch++;
			}
			my_epoch = st.epoch;
		} else if (st.active_addr[0] == '\0') {
			snprintf(st.active_addr, sizeof(st.active_addr), "%s", addr);
			snprintf(st.active_type, sizeof(st.active_type), "%s", type);
			RemoveKickedLocked(st, addr);
			st.epoch++;
			my_epoch = st.epoch;
			accepted = true;
			newly_accepted = true;
		} else if (strcmp(st.active_addr, addr) == 0) {
			accepted = true;   // 同一台设备的重复事件
			RemoveKickedLocked(st, addr);
			my_epoch = st.epoch;
		} else {
			need_kick = true;
			AddKickedLocked(st, addr);
			snprintf(kick_addr, sizeof(kick_addr), "%s", addr);
			snprintf(kick_type, sizeof(kick_type), "%s", type);
		}
	}

	if (need_kick) {
		LOGW("BLE single-connection: reject second device [%s|%s], active [%s]",
			 kick_addr, kick_type, active_copy);
		// 蓝牙状态回调里禁止阻塞，交给控制线程立刻踢掉。
		// 不能先延时（之前 SleepMs(100)）：并发连接时被拒手机会在延时窗内完成服务发现/写 PIN，
		// 拿到本应发给活动手机的 PIN 回包/会话状态，导致两台手机看到的连接结果颠倒。
		std::string a(kick_addr);
		std::string t(kick_type[0] != '\0' ? kick_type : "auto");
		BleCtrlPost([a, t]() {
			BleConnState &state = BleState();
			for (int attempt = 0; attempt < 5; ++attempt) {
				{
					std::lock_guard<std::mutex> lock(state.conn_mutex);
					if (state.active_addr[0] != '\0' && strcmp(state.active_addr, a.c_str()) == 0) {
						RemoveKickedLocked(state, a.c_str());
						LOGI("BLE single-connection: kick skipped, [%s] is active now", a.c_str());
						return;
					}
				}
				int ret = rk_bt_disconnect_by_addr(const_cast<char*>(a.c_str()),
												   const_cast<char*>(t.c_str()));
				LOGW("BLE single-connection: kick [%s|%s] ret=%d (attempt %d)",
					 a.c_str(), t.c_str(), ret, attempt + 1);
				if (ret == 0) {
					return;
				}
				SleepMs(50);
			}
		});
		return;
	}

	if (accepted) {
		if (newly_accepted) {
			// 已占用连接：排队停广播，避免其它手机继续扫到并发起连接。
			// 带 epoch 校验：若任务执行时连接已经断开/换人，跳过停广播，防止把重开的广播又关掉。
			const uint64_t ep = my_epoch;
			BleCtrlPost([ep]() {
				BleConnState &state = BleState();
				{
					std::lock_guard<std::mutex> lock(state.conn_mutex);
					if (state.epoch != ep || state.active_addr[0] == '\0') {
						LOGI("BLE single-connection: stale adv_stop skipped (epoch=%llu curr=%llu active=%d)",
							 (unsigned long long)ep, (unsigned long long)state.epoch,
							 state.active_addr[0] != '\0');
						return;
					}
				}
				int ret = rk_ble_adv_stop();
				LOGI("BLE single-connection: connected, rk_ble_adv_stop ret=%d", ret);
			});
		}
		if (bt_connection_callback_ != nullptr) {
			gatts_connection_event_t event = gatts_connection_event_t::BT_GATT_CONNECTION;
			bt_connection_callback_(addr[0] != '\0' ? addr : const_cast<char*>("RK_BT_STATE_CONNECTED_ALREADY"),
									event, 0);
		}
	}
}

void GattServer::HandleBleDisconnectedEvent(RkBtRemoteDev *rdev) {
	char addr[18] = {0};
	if (rdev != nullptr) {
		snprintf(addr, sizeof(addr), "%s", rdev->remote_address);
	}

	if (addr[0] == '\0') {
		// 事件没带地址（SDK 部分事件 rdev 为 NULL）：既可能是活动连接断开，也可能是刚被拒的
		// 第二个连接断开。并发连接时若把后者的断连误判成活动连接断开，会把上层会话复位并给
		// 已连上的手机报 EV_BT_DISCONNECTED（手机显示连接失败）。这里交给控制线程用
		// bt_get_dev_info 核实活动连接是否还连着再决定。
		char active_copy[18] = {0};
		uint64_t ep_copy = 0;
		bool active_empty = false;
		BleConnState &st = BleState();
		{
			std::lock_guard<std::mutex> lock(st.conn_mutex);
			snprintf(active_copy, sizeof(active_copy), "%s", st.active_addr);
			ep_copy = st.epoch;
			active_empty = (st.active_addr[0] == '\0');
		}
		if (active_empty) {
			if (bt_connection_callback_ != nullptr) {
				gatts_connection_event_t event = gatts_connection_event_t::BT_GAP_DISCONNECT;
				bt_connection_callback_(const_cast<char*>("RK_BT_STATE_DISCONN_ALREADY"), event, -1);
			}
			return;
		}
		std::string a(active_copy);
		BleCtrlPost([a, ep_copy]() {
			RkBtRemoteDev dev;
			memset(&dev, 0, sizeof(dev));
			int r = bt_get_dev_info(&dev, const_cast<char*>(a.c_str()));
			if (r == 0 && dev.ble_connected) {
				LOGW("BLE single-connection: unknown-address disconnect is from non-active device, active [%s] still connected",
					 a.c_str());
				return;
			}
			bool notify = false;
			{
				BleConnState &state = BleState();
				std::lock_guard<std::mutex> lock(state.conn_mutex);
				if (state.active_addr[0] != '\0' && strcmp(state.active_addr, a.c_str()) == 0 &&
					state.epoch == ep_copy) {
					state.active_addr[0] = '\0';
					state.active_type[0] = '\0';
					state.epoch++;
					notify = true;
				}
			}
			if (notify) {
				LOGW("BLE single-connection: active device [%s] disconnected (resolved in ctrl thread)", a.c_str());
				if (bt_connection_callback_ != nullptr) {
					char addr_buf[18] = {0};
					snprintf(addr_buf, sizeof(addr_buf), "%s", a.c_str());
					gatts_connection_event_t event = gatts_connection_event_t::BT_GAP_DISCONNECT;
					bt_connection_callback_(addr_buf, event, -1);
				}
			}
		});
		return;
	}

	bool ignore_inactive = false;
	bool ignore_kicked = false;
	BleConnState &st = BleState();
	{
		std::lock_guard<std::mutex> lock(st.conn_mutex);
		const bool was_kicked = RemoveKickedLocked(st, addr);
		if (st.active_addr[0] != '\0') {
			if (strcmp(addr, st.active_addr) == 0) {
				// 当前活动连接断开
				st.active_addr[0] = '\0';
				st.active_type[0] = '\0';
				st.epoch++;
			} else if (was_kicked) {
				ignore_kicked = true;   // 刚被拒的第二连接断开，不影响活动连接
			} else {
				ignore_inactive = true; // 其它非活动设备的断开，不打扰当前连接
			}
		} else if (was_kicked) {
			ignore_kicked = true;
		}
	}

	if (ignore_kicked) {
		LOGW("BLE single-connection: kicked device [%s] disconnected, keep active connection", addr);
		return;
	}
	if (ignore_inactive) {
		LOGD("BLE single-connection: ignore disconnect from inactive device [%s]", addr);
		return;
	}
	if (bt_connection_callback_ != nullptr) {
		gatts_connection_event_t event = gatts_connection_event_t::BT_GAP_DISCONNECT;
		bt_connection_callback_(addr, event, -1);
	}
}

/*
 * !!!Never write or call delaying or blocking code or functions within this function.
 * !!!切勿在此函数内编写或调用延迟或阻塞的代码或函数。
 *
 * !!!The rdev of some events is NULL. You must determine whether rdev is NULLL, otherwise a crash will occur.
 * !!!某些event的rdev是NULL，必须判断rdev是否为NULLL,否则会出现crash
 */
void GattServer::BtTestStateCb(RkBtRemoteDev *rdev, RK_BT_STATE state) {
    LOGD("==================BtTestStateCb state[%s]",RKBTStateToString(state));
	switch (state) {
	//BASE STATE
	case RK_BT_STATE_TURNING_ON:
		LOGD("++ RK_BT_STATE_TURNING_ON ");
		break;
	case RK_BT_STATE_INIT_ON:
		LOGD("++ RK_BT_STATE_INIT_ON ");
		//only test
		//exec_command_system("hciconfig hci0 reset");
		/* only test: troggle bug */
		//exec_command_system("echo 200 > /sys/kernel/debug/bluetooth/hci0/conn_max_interval");
		break;
	case RK_BT_STATE_INIT_OFF:
		LOGD("++ RK_BT_STATE_INIT_OFF ");
		break;

	//SCAN STATE
	case RK_BT_STATE_SCAN_NEW_REMOTE_DEV:
		if (rdev != NULL) {
			if (rdev->paired)
				LOGD("+ PAIRED_DEV: [%s|%d]:%s:%s ", rdev->remote_address, rdev->rssi,
						rdev->remote_address_type, rdev->remote_alias);
			else
				LOGD("+ SCAN_NEW_DEV: [%s|%d]:%s:%s ", rdev->remote_address, rdev->connected,
						rdev->remote_address_type, rdev->remote_alias);
		}
		break;
	case RK_BT_STATE_SCAN_CHG_REMOTE_DEV:
		if (rdev != NULL) {
			LOGD("+ %s: addr: %s, rssi: %d, type: %s, name: %s|%s ",
					rdev->connected ? "CONN_CHG_DEV" : "SCAN_CHG_DEV",
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias,
					rdev->change_name);

			if (!strcmp(rdev->change_name, "UUIDs")) {
				for (int index = 0; index < 36; index++) {
					if (!strcmp(rdev->remote_uuids[index], "NULL"))
						break;
					LOGD(" UUIDs: %s ", rdev->remote_uuids[index]);
				}
			} else if (!strcmp(rdev->change_name, "Icon")) {
				LOGD(" Icon: %s ", rdev->icon);
			} else if (!strcmp(rdev->change_name, "Class")) {
				LOGD(" Class: 0x%x ", rdev->cod);
			} else if (!strcmp(rdev->change_name, "Modalias")) {
				LOGD(" Modalias: %s ", rdev->modalias);
			} else if (!strcmp(rdev->change_name, "MTU")) {
				LOGD(" att_mtu: %d ", rdev->att_mtu);
				bt_content_.ble_content.att_mtu = rdev->att_mtu;
			} else if (!strcmp(rdev->change_name, "Reason")) {
				LOGD(" dis_dev_addr_type: %s, reason: %s ",
						rdev->discon_addr_type ? "ble_device" : "bredr_device",
						DIS_REASON_ID[rdev->discon_reason]);
			} else if (!strcmp(rdev->change_name, "ServicesResolved")) {
				//re-enable ancs
			} else if (!strcmp(rdev->change_name, "ManufacturerData")) {
				if (rdev->manufacturer_data.len > 0) {
					LOGD(" AD flags: 0x%x ", rdev->flags);
					LOGD(" Tx Power Level: %d ", rdev->tx_power);
					LOGD(" Manufacturer ID: 0x%04x ", rdev->manufacturer_data.manufacturer_id);
					LOGD(" Manufacturer Data[%lu]:  ", rdev->manufacturer_data.len);
					LOGD(" ");
					for (size_t i = 0; i < rdev->manufacturer_data.len; i++) {
						LOGD("%02x ", rdev->manufacturer_data.data[i]);
						if ((i + 1) % 16 == 0)
							LOGD("  ");
					}
					LOGD(" ");
				}
			} else if (!strcmp(rdev->change_name, "AdvertisingData")) {
				if (rdev->ad_data.len > 0) {
					LOGD(" AD flags: 0x%x ", rdev->flags);
					LOGD(" Advertising ID: 0x%04x ", rdev->ad_data.type);
					LOGD(" Advertising Data[%lu]:  ", rdev->ad_data.len);
					LOGD(" ");
					for (size_t i = 0; i < rdev->ad_data.len; i++) {
						LOGD("%02x ", rdev->ad_data.data[i]);
						if ((i + 1) % 16 == 0)
							LOGD("  ");
					}
					LOGD(" ");
				}
			}
		}
		break;
	case RK_BT_STATE_SCAN_DEL_REMOTE_DEV:
		if (rdev != NULL)
			LOGD("+ SCAN_DEL_DEV: [%s]:%s:%s ", rdev->remote_address,
					rdev->remote_address_type, rdev->remote_alias);
		//bt_init_static_var();
		break;

	//LINK STATE
	case RK_BT_STATE_BLE_CONNECTED:
		if (rdev) {
			LOGI("BLE_CONNECTED [%s] ble_bonded=%d(%s) br_bonded=%d",
				 rdev->remote_address,
				 rdev->ble_bonded, rdev->ble_bonded ? "bond-HIT" : "bond-NEW",
				 rdev->br_bonded);
		}
		HandleBleConnectedEvent(rdev);
		break;
	case RK_BT_STATE_BLE_DISCONN:
		HandleBleDisconnectedEvent(rdev);
		break;
		// if (rdev != NULL)
		// 	LOGD("+ %s [%s|%d]:%s:%s ", rdev->ble_connected ? "STATE_BLE_CONNECTED" : "STATE_BLE_DISCONNECTED",
		// 			rdev->remote_address,
		// 			rdev->rssi,
		// 			rdev->remote_address_type,
		// 			rdev->remote_alias);
		break;
	case RK_BT_STATE_CONNECTED:
	case RK_BT_STATE_DISCONN:
		if (rdev != NULL)
			LOGD("+ %s [%s|%d]:%s:%s ", rdev->br_connected ? "STATE_CONNECTED" : "STATE_DISCONNECTED",
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias);

		break;
	case RK_BT_STATE_INFO_CHANGE:

		break;
	case RK_BT_STATE_BLE_PAIRED:
	case RK_BT_STATE_BLE_PAIR_NONE:
		if (rdev != NULL)
			LOGD("+ %s [%s|%d]:%s:%s ", rdev->ble_paired ? "STATE_BLE_PAIRED" : "STATE_BLE_PAIR_NONE",
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias);
		break;
	case RK_BT_STATE_PAIRED:
	case RK_BT_STATE_PAIR_NONE:
		if (rdev != NULL)
			LOGD("+ %s [%s|%d]:%s:%s ", rdev->br_paired ? "STATE_PAIRED" : "STATE_PAIR_NONE",
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias);
		break;
	case RK_BT_STATE_BONDED:
	case RK_BT_STATE_BLE_BONDED:
		if (rdev != NULL)
			LOGI("+ BOND established(%s) [%s|%d]:%s:%s ", rdev->br_bonded ? "BR" : "BLE",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
		break;
	case RK_BT_STATE_DEL_DEV_OK:
		if (rdev != NULL)
			LOGD("+ RK_BT_STATE_DEL_DEV_OK: %s:%s:%s ",
				rdev->remote_address,
				rdev->remote_address_type,
				rdev->remote_alias);
		break;
	case RK_BT_STATE_PAIR_FAILED:
		LOGW("+ STATE_BOND/PAIR FAILED ");
		break;

	case RK_BT_STATE_CONNECT_FAILED:
		if (rdev != NULL)
			LOGD("+ STATE_FAILED [%s|%d]:%s:%s reason: %s ",
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias,
					rdev->change_name);
		break;
	case RK_BT_STATE_DISCONN_ALREADY:
		LOGD("+ STATE_DISCONNECTED: RK_BT_STATE_DISCONN_ALREADY ");
		HandleBleDisconnectedEvent(rdev);
		break;
	case RK_BT_STATE_DISCONN_FAILED:
		LOGD("+ STATE_FAILED: RK_BT_STATE_DISCONN_FAILED ");
		break;

	case RK_BT_STATE_CONNECTED_ALREADY:
		LOGD("+ STATE_CONNECTED: RK_BT_STATE_CONNECTED_ALREADY ");
		HandleBleConnectedEvent(rdev);
		break;
	case RK_BT_STATE_CONNECT_FAILED_INVAILD_ADDR:
		LOGD("+ STATE_FAILED: RK_BT_STATE_CONNECT_FAILED_INVAILD_ADDR ");
		break;
	case RK_BT_STATE_CONNECT_FAILED_NO_FOUND_DEVICE:
		LOGD("+ STATE_FAILED: RK_BT_STATE_CONNECT_FAILED_NO_FOUND_DEVICE ");
		break;
	case RK_BT_STATE_CONNECT_FAILED_SCANNING:
		LOGD("+ STATE_FAILED: RK_BT_STATE_CONNECT_FAILED_SCANNING ");
		break;

	case RK_BT_STATE_DEL_DEV_FAILED:
		LOGD("+ STATE_FAILED: RK_BT_STATE_DEL_DEV_FAILED ");
		break;

	//MEDIA A2DP SOURCE
	case RK_BT_STATE_SRC_ADD:
	case RK_BT_STATE_SRC_DEL:
		if (rdev != NULL) {
			LOGD("+ STATE SRC MEDIA %s [%s|%d]:%s:%s ",
					(state == RK_BT_STATE_SRC_ADD) ? "ADD" : "DEL",
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias);
			LOGD("+ codec: %s, freq: %s, chn: %s ",
						rdev->media.codec == 0 ? "SBC" : "UNKNOW",
						rdev->media.sbc.frequency == 1 ? "48K" : "44.1K",
						rdev->media.sbc.channel_mode == 1 ? "JOINT_STEREO" : "STEREO");
		}
		break;

	//MEDIA AVDTP TRANSPORT
	case RK_BT_STATE_TRANSPORT_VOLUME:
		if (rdev != NULL)
			LOGD("+ STATE AVDTP TRASNPORT VOLUME[%d] [%s|%d]:%s:%s ",
					rdev->media.volume,
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias);
		break;
	case RK_BT_STATE_TRANSPORT_IDLE:
		if (rdev != NULL) {
			LOGD("+ STATE AVDTP TRASNPORT IDLE [%s|%d]:%s:%s ",
					rdev->remote_address,
					rdev->rssi,
					rdev->remote_address_type,
					rdev->remote_alias);
			//low priority for broadcom
		}
		break;
	case RK_BT_STATE_TRANSPORT_PENDING:
		if (rdev != NULL)
			LOGD("+ STATE AVDTP TRASNPORT PENDING [%s|%d]:%s:%s ",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
		break;
	case RK_BT_STATE_TRANSPORT_ACTIVE:
		if (rdev != NULL) {
			LOGD("+ STATE AVDTP TRASNPORT ACTIVE [%s|%d]:%s:%s ",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
			//high priority for broadcom
			//vendor_set_high_priority(rdev->remote_address, ACL_HIGH_PRIORITY,
			//					 bt_content_.profile & PROFILE_A2DP_SINK_HF ? A2DP_SINK : A2DP_SOURCE);
		}
		break;
	case RK_BT_STATE_TRANSPORT_SUSPENDING:
		if (rdev != NULL)
			LOGD("+ STATE AVDTP TRASNPORT SUSPEND [%s|%d]:%s:%s ",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
		break;

	//MEDIA A2DP SINK
	case RK_BT_STATE_SINK_ADD:
	case RK_BT_STATE_SINK_DEL:
		if (rdev != NULL) {
			LOGD("+ STATE SINK MEDIA %s [%s|%d]:%s:%s ",
				(state == RK_BT_STATE_SINK_ADD) ? "ADD" : "DEL",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
			LOGD("+ codec: %s, freq: %s, chn: %s ",
					rdev->media.codec == 0 ? "SBC" : "UNKNOW",
					rdev->media.sbc.frequency == 1 ? "48K" : "44.1K",
					rdev->media.sbc.channel_mode == 1 ? "JOINT_STEREO" : "STEREO");

			if (state == RK_BT_STATE_SINK_ADD) {
			} else if (state == RK_BT_STATE_SINK_DEL) {
				//rk_bt_rfcomm_close();
			}
		}
		break;
	case RK_BT_STATE_SINK_PLAY:
		if (rdev != NULL)
			LOGD("+ STATE SINK PLAYER PLAYING [%s|%d]:%s:%s ",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
		break;
	case RK_BT_STATE_SINK_STOP:
		if (rdev != NULL)
			LOGD("+ STATE SINK PLAYER STOP [%s|%d]:%s:%s ",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
		break;
	case RK_BT_STATE_SINK_PAUSE:
		if (rdev != NULL)
			LOGD("+ STATE SINK PLAYER PAUSE [%s|%d]:%s:%s ",
				rdev->remote_address,
				rdev->rssi,
				rdev->remote_address_type,
				rdev->remote_alias);
		break;
    case RK_BT_STATE_SINK_TRACK:
        LOGD("+ STATE SINK TRACK INFO [%s|%d]:%s:%s track[%s]-[%s] ",
            rdev->remote_address,
            rdev->rssi,
            rdev->remote_address_type,
            rdev->remote_alias,
            rdev->title,
            rdev->artist);
    break;
    case RK_BT_STATE_SINK_POSITION:
        LOGD("+ STATE SINK TRACK POSITION:[%s|%d]:%s:%s [%u-%u] ",
                rdev->remote_address,
                rdev->rssi,
                rdev->remote_address_type,
                rdev->remote_alias,
                rdev->player_position,
                rdev->player_total_len);
    break;

	//ADV
	case RK_BT_STATE_ADAPTER_BLE_ADV_START:
		bt_content_.ble_content.ble_advertised = true;
		LOGD("RK_BT_STATE_ADAPTER_BLE_ADV_START successful ");
		break;
	case RK_BT_STATE_ADAPTER_BLE_ADV_STOP:
		bt_content_.ble_content.ble_advertised = false;
		LOGD("RK_BT_STATE_ADAPTER_BLE_ADV_STOP successful ");
		break;

	//ADAPTER STATE
	case RK_BT_STATE_ADAPTER_NO_DISCOVERYABLED:
		bt_content_.discoverable = false;
		LOGD("RK_BT_STATE_ADAPTER_NO_DISCOVERYABLED ");
		//re-discoverable
		//rk_bt_set_discoverable(1);
		break;
	case RK_BT_STATE_ADAPTER_DISCOVERYABLED:
		bt_content_.discoverable = true;
		LOGD("RK_BT_STATE_ADAPTER_DISCOVERYABLED ");
		break;
	case RK_BT_STATE_ADAPTER_NO_PAIRABLED:
		bt_content_.pairable = false;
		LOGD("RK_BT_STATE_ADAPTER_NO_PAIRABLED successful ");
		break;
	case RK_BT_STATE_ADAPTER_PAIRABLED:
		bt_content_.pairable = true;
		LOGD("RK_BT_STATE_ADAPTER_PAIRABLED successful ");
		break;
	case RK_BT_STATE_ADAPTER_NO_SCANNING:
		bt_content_.scanning = false;
		LOGD("RK_BT_STATE_ADAPTER_NO_SCANNING successful ");
		break;
	case RK_BT_STATE_ADAPTER_SCANNING:
		bt_content_.scanning = true;
		LOGD("RK_BT_STATE_ADAPTER_SCANNING successful ");
		break;
	case RK_BT_STATE_ADAPTER_POWER_ON:
		bt_content_.power = true;
		LOGD("RK_BT_STATE_ADAPTER_POWER_ON successful ");
		//rk_bt_set_discoverable(1);
		break;
	case RK_BT_STATE_ADAPTER_POWER_OFF:
		bt_content_.power = false;
		LOGD("RK_BT_STATE_ADAPTER_POWER_OFF successful ");
		break;
	case RK_BT_STATE_ADAPTER_LOCAL_NAME:
		LOGD("RK_BT_STATE_ADAPTER_LOCAL_NAME successful ");
		break;
	case RK_BT_STATE_COMMAND_RESP_OK:
		LOGD("RK_BT_STATE CMD OK ");
		break;
	case RK_BT_STATE_COMMAND_RESP_ERR:
		LOGD("RK_BT_STATE CMD ERR ");
		break;
	case RK_BT_STATE_ANCS:
		LOGD("RK_BT_STATE_ANCS ");
		break;
	case RK_BT_STATE_SPP_CONNECTED:
		break;
	case RK_BT_STATE_SPP_RECV_DATA:
		LOGD("RK_BT_STATE_SPP_RECV_DATA ");
		break;
	case RK_BT_STATE_SPP_DISCONNECTED:
		LOGD("RK_BT_STATE_SPP_DISCONNECTED ");
		break;
	default:
		if (rdev != NULL)
			LOGD("+ DEFAULT STATE %d: %s:%s:%s RSSI: %d [CBP: %d:%d:%d] ", state,
				rdev->remote_address,
				rdev->remote_address_type,
				rdev->remote_alias,
				rdev->rssi,
				rdev->connected,
				rdev->paired,
				rdev->bonded);
		break;
	}
}

void GattServer::BtTestBleRecvDataCallback(const char *uuid, char *data, int *len, RK_BLE_GATT_STATE state) {
	rANCS_EVENT *p_event;

	switch (state) {
	//SERVER ROLE
	case RK_BLE_GATT_SERVER_READ_BY_REMOTE:
		//远程开发人员读取特征信息并将其数据存入“数据”变量中。
		LOGD("+++ ble server is read by remote uuid: %s", uuid);
		*len = strlen("hello rockchip");
		if (*len > bt_content_.ble_content.att_mtu)
			*len = bt_content_.ble_content.att_mtu;
		memcpy(data, "hello rockchip", *len);
		break;
	case RK_BLE_GATT_SERVER_WRITE_BY_REMOTE:
		//远程开发人员将数据写入特定区域并进行打印。
		LOGD("+++ ble server is writeen by remote uuid: %s", uuid);
		for (int i = 0 ; i < *len; i++) {
			LOGD("%02x ", data[i]);
		}
        // 接收数据回调；
        if (bt_gatts_char_write_req_callback_ != nullptr) {
            gatts_char_write_req_t char_write = {0};
            if (static_cast<size_t>(*len) > sizeof(char_write.value)) {
                LOGW("RK_BLE_GATT_SERVER_WRITE_BY_REMOTE: len[%d] > char_write.value_len[%lu]!!! ",*len,sizeof(char_write.value));
                memcpy(char_write.value,data,sizeof(char_write.value));
                char_write.value_len = sizeof(char_write.value);
            } else {
                memcpy(char_write.value,data,*len);
                char_write.value_len = *len;
            }
            
            bt_gatts_char_write_req_callback_(&char_write);
        }
		break;
	case RK_BLE_GATT_SERVER_ENABLE_NOTIFY_BY_REMOTE:
	case RK_BLE_GATT_SERVER_DISABLE_NOTIFY_BY_REMOTE:
		//远程设备启用通知功能以针对特定特征生效
		LOGD("+++ ble server notify is %s by remote uuid: %s",
				(state == RK_BLE_GATT_SERVER_ENABLE_NOTIFY_BY_REMOTE) ? "enable" : "disabled",
				uuid);
		break;
	case RK_BLE_GATT_MTU:
		// Obsolete：RK SDK demo 明确标注此回调已过时，仅打印。
		// MTU 的有效上报路径是：RK_BT_STATE_SCAN_CHG_REMOTE_DEV + change_name=="MTU"
		if (data != nullptr)
			LOGD("+++ ble server MTU(obsolete cb): %d ===", *(uint16_t *)data);
		break;
	case RK_BLE_GATT_SERVER_INDICATE_RESP_BY_REMOTE:
		//该服务会向远程开发人员发送通知，并接收来自远程开发人员的确认信息。
		LOGD("+++ ble server receive remote indicate resp uuid: %s", uuid);
		break;

	//CLIENT ROLE
	case RK_BLE_GATT_SERVER_READ_NOT_PERMIT_BY_REMOTE:
		//error handle: org.bluez.Error.NotPermitted —— 链路未加密时 encrypt-read/write 被拒
		LOGE("+++ ble link NOT encrypted, encrypt-* rejected: %s +++", data);
	case RK_BLE_GATT_CLIENT_READ_BY_LOCAL:
		LOGD("+++ ble client recv from remote: data uuid:%s, len:%d+++", uuid, *len);
		for (int i = 0 ; i < *len; i++) {
			LOGD("%02x ", data[i]);
		}

		/*
		//LOGD("%02x %02x %02x  ", data[0], data[123], data[246]);
		//account data rate
		totalBytes += *len * 8; // 转换为位
		gettimeofday(&now, NULL);
		long elapsed = (now.tv_sec - start.tv_sec) * 1000000 + now.tv_usec - start.tv_usec;
		if (elapsed >= 1000000) { // 每秒计算一次
			LOGD("Rate: %ld bits/sec [%s] ", totalBytes / (elapsed / 1000000), uuid);
			totalBytes = 0; // 重置计数器
			start = now; // 重置时间
		}
		*/
		break;
	case RK_BLE_GATT_CLIENT_WRITE_RESP_BY_LOCAL:
		LOGD("+++ ble client recv write resp msg: %p %s", data, data ? data : "NULL");
		break;
	case RK_BLE_GATT_CLIENT_NOTIFY_ENABLE:
	case RK_BLE_GATT_CLIENT_NOTIFY_DISABLE:
		LOGD("+++ ble client uuid: %s notify is %s ",
				uuid,
				(state == RK_BLE_GATT_CLIENT_NOTIFY_ENABLE) ? "enable" : "disabled"
				);
		break;
	case RK_BLE_GATT_CLIENT_ANCS:
		p_event = (rANCS_EVENT *)data;
		LOGD("ANCS notification NEW [%s] %s %s %s %s", \
				p_event->appid, \
				p_event->title, \
				p_event->message, \
				p_event->positive_action_label, \
				p_event->negative_action_label);
		break;
	case RK_BLE_GATT_CLIENT_NOTIFY_ERR:
		LOGE("RK_BLE_GATT_CLIENT_NOTIFY_ERR");
	default:
		break;
	}
}

void GattServer::RegisterBtConnectionCallback(BTConnectionCallBack callback) {
    bt_connection_callback_ = callback;
}

void GattServer::RegisterBTWriteMsgCallback(BTWriteMsgCallback callback) {
    bt_gatts_char_write_req_callback_ = callback;
}

void GattServer::Stop() {
	{
		BleConnState &st = BleState();
		{
			std::lock_guard<std::mutex> lock(st.ctrl_mutex);
			st.ctrl_running = false;
			st.ctrl_tasks.clear();
		}
		st.ctrl_cv.notify_all();
		if (st.ctrl_thread.joinable()) {
			st.ctrl_thread.join();
		}
	}
	rk_bt_deinit();
	//exec_command_system("echo 0 > /sys/class/rfkill/rfkill0/state");
}

bool GattServer::BroadCast() {
    LOGW("ble_name_:%s,broadcast_info_:%s", ble_name_, broadcast_info_);
    int ret = 0;

    // ret = SetAdvData(ble_name_, 0xfff1);
    // if (ret != 0) {
    //     LOGW("SetAdvData ret:%d", ret);
    //     return false;
    // }

    // ret = SetScanRsp(broadcast_info_, 0xff);
    // if (ret != 0) {
    //     LOGW("SetScanRsp ret:%d", ret);
    //     return false;
    // }

    // 经 BLE 控制线程串行执行，保证与 adv_stop / 断连任务严格按入队顺序生效
    ret = BleCtrlCallSync([]() -> int { return rk_ble_adv_start(); });
    if (ret != 0) {
        LOGW("rk_ble_adv_start ret:%d", ret);
        return false;
    }

    LOGI("Broadcast btmg success");
    return true;
}

int GattServer::BtSendNotify(int attr_handle, char *data, int len) {
    if (data == nullptr || len == 0) {
        return -1;
    }	
	// 按 RK demo (bt_test.c) 的约定：RK SDK 内 att_mtu 字段存的就是 notify 可用最大负载。
	// 该值仅在 RK_BT_STATE_SCAN_CHG_REMOTE_DEV(change_name=="MTU") 路径中被上报；
	// 实测发现部分连接场景下未上报（仍为 0），此时直发、由底层 BlueZ 处理。
	// 本层不截断数据，因为上层是 header+AES(16字节对齐)+CRC 的完整协议包。
	uint16_t att_mtu = bt_content_.ble_content.att_mtu;
	if (att_mtu > 0 && len > att_mtu) {
		LOGW("BtSendNotify: len[%d] > att_mtu[%u], may be dropped by stack. "
			 "APP should requestMtu() to enlarge.", len, att_mtu);
	}
	// auto t0 = std::chrono::steady_clock::now();
	int ret = rk_ble_send_notify(LD_NET_CFG_NOTIFY_CHARACTERISTIC, data, len);
	// auto t1 = std::chrono::steady_clock::now();
    // LOGI("rk_ble_send_notify cost: %lld us", 
    //      std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count());
	
	// 	rk_ble_send_notify 为同步 D-Bus 调用，单次耗时约等于当前协商的连接间隔
	// （本项目实测/经验值 ~100ms），144B/包时吞吐约 1.4KB/s ——
	// 这是 BLE 连接间隔时序的固有代价，而非 125KB/s 理论值（PHY 原始速率）的"缩水"。

	LOGD("rk_ble_send_notify ret:%d, len:%d, att_mtu:%u", ret, len, att_mtu);
    return ret;
}


uint16_t GattServer::GetAttMtu(void) {
	return bt_content_.ble_content.att_mtu;
}

int GattServer::BtDisconnect(void) {
	char addr[18] = {0};
	char type[7] = {0};
	BleConnState &st = BleState();
	{
		std::lock_guard<std::mutex> lock(st.conn_mutex);
		snprintf(addr, sizeof(addr), "%s", st.active_addr);
		snprintf(type, sizeof(type), "%s", st.active_type);
	}
	if (addr[0] == '\0') {
		LOGW("BtDisconnect: no active ble connection");
		return 0;
	}
	std::string a(addr);
	std::string t(type[0] != '\0' ? type : "auto");
	int ret = BleCtrlCallSync([a, t]() -> int {
		return rk_bt_disconnect_by_addr(const_cast<char*>(a.c_str()),
										const_cast<char*>(t.c_str()));
	});
	LOGI("BtDisconnect [%s|%s] ret=%d", a.c_str(), t.c_str(), ret);
	if (ret == 0) {
		std::lock_guard<std::mutex> lock(st.conn_mutex);
		if (strcmp(st.active_addr, a.c_str()) == 0) {
			st.active_addr[0] = '\0';
			st.active_type[0] = '\0';
			st.epoch++;
		}
	}
	return ret;
}