#include "gatt_service.h"
#include "stdlib.h"
#include "stdio.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "file_utils.h"
#include "ld_log.h"
#include "ld_ble_protocol.h"
#include "date_time.h"
#include <string>

// static void ExecCommand(char cmdline[], char recv_buff[], int len) {
// 	LOGD("[BT_DEBUG] execute: %s\n", cmdline);

// 	FILE *stream = NULL;
// 	char *tmp_buff = recv_buff;

// 	memset(recv_buff, 0, len);

// 	if ((stream = popen(cmdline, "r")) != NULL) {
// 		while (fgets(tmp_buff, len, stream)) {
// 			//pr_info("tmp_buf[%d]: %s\n", strlen(tmp_buff), tmp_buff);
// 			tmp_buff += strlen(tmp_buff);
// 			len -= strlen(tmp_buff);
// 			if (len <= 1)
// 				break;
// 		}

// 		LOGD("[BT_DEBUG] execute_r: %s", recv_buff);
// 		pclose(stream);
// 	} else
// 		LOGE("[popen] error: %s\n", cmdline);
// }

static char** VectorToCharArray(const char** chr_props) {
    // 转换为 vector
    std::vector<std::string> vec;
    for (int i = 0; chr_props[i] != NULL; i++) {
        vec.emplace_back(chr_props[i]);
    }

    // 如果需要 char** 给 C API，临时构建
    std::vector<char*> ptrs;
    for (auto& str : vec) {
        ptrs.push_back(str.data());  // C++17 起，或 &str[0]
    }
    ptrs.push_back(nullptr);  // 保持 NULL 结尾

    char** props = ptrs.data();  // 临时使用，注意 vec 必须保持存活！
    return props;
}

GattServer *GattServer::instance_ = nullptr;
std::mutex GattServer::instance_mutex_;
RkBtContent GattServer::bt_content_;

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
	static const char* chr_props[] = { "read", "write", "notify", "indicate", "write-without-response", NULL };
	// static char *chr_notify_props[] = {"notify", NULL };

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
        LOGI("Serial Number [sn]: %s\n", sn.c_str());
    }
    if (ble_name_chr == nullptr) {
        snprintf(ble_name_, sizeof(ble_name_), "MOWER_%s", sn.c_str() + 12);
    } else {
        snprintf(ble_name_, sizeof(ble_name_), ble_name_chr);
    }
    if (ble_broadcast == nullptr) {
        snprintf(broadcast_info_, sizeof(broadcast_info_), "%s_%d", sn.c_str(), BLE_PROTOCOL_VERSION);
    } else {
        snprintf(broadcast_info_, sizeof(broadcast_info_), ble_broadcast);
    }
    LOGI("ble_name_:%s, broadcast_info_:%s", ble_name_, broadcast_info_);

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

	//设备IO能力
	bt_content_.io_capability = IO_CAPABILITY_NOINPUTNOOUTPUT;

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
		gatt->server_uuid.uuid = DEFAULT_SERVICE_UUID;
		gatt->chr_uuid[0].uuid = DEFAULT_CHAR_UUID1;
		gatt->chr_uuid[0].chr_props = VectorToCharArray(chr_props);

		gatt->chr_uuid[1].uuid = DEFAULT_CHAR_UUID2;
		gatt->chr_uuid[1].chr_props = VectorToCharArray(chr_props);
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
		/* Appearance */
		bt_content_.ble_content.Appearance = 0x0080;
        
		/* Tx power */
		//bt_content_.ble_content.tx_power = 0x00;

		/* manufacturer data */
		bt_content_.ble_content.manufacturer_id = 0x0059;
		for (int i = 0; i < 16; i++)
			bt_content_.ble_content.manufacturer_data[i] = i;

		/* Service UUID */
		bt_content_.ble_content.adv_server_uuid.uuid = const_cast<char*>(std::string(AD_SERVICE_UUID16).c_str());

		//callback
		bt_content_.ble_content.cb_ble_recv_fun = BtTestBleRecvDataCallback;
	}
    //注册蓝牙的事件回调，参考RK_BT_STATE（RkBtBase.h）
    //切记不能再bt_test_state_cb函数里面做任何阻塞的操作
    //这里仅反馈event
	rk_bt_register_state_callback(BtTestStateCb);
    //蓝牙的硬件及firmware初始化，不同厂家根据实际修改
    // rk_bt_register_vendor_callback(bt_test_vendor_cb);

	//default state
	bt_content_.init = false;
	bt_content_.connecting = false;
	bt_content_.scanning = false;
	bt_content_.discoverable = false;
	bt_content_.pairable = false;
	bt_content_.power = false;

	//bt config file
	memset(&conf, 0, sizeof(struct bt_conf));
	//both BR/EDR and LE enabled, "dual", "le" or "bredr"
	conf.mode = "dual";
	//0 = disable timer, i.e. stay discoverable forever
	conf.discoverableTimeout = "1800";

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

    rk_bt_set_discoverable(true);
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

	sprintf(cmdline, "Privacy = on\n");
	fputs(cmdline, fp);
	fputs("\n", fp);

	//fputs("Experimental = true\n", fp);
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

/*
 * Function: handle bluetooth authentication event
 * Parameters:
 * @confirm: authentication request confirmation value
 * @code: authentication request code
 * 
 * Return: NULL
 */
void GattServer::AuthFunc(uint8_t *confirm, uint32_t *code) {
	int val = *confirm;
	// pthread_t thread_id;
	LOGD("auth event");

	if (val == RKBT_AUTH_CONFIRM) {
		LOGD("request confirm");
		// pthread_create(&thread_id, NULL, bt_test_thread_func, NULL);
	} else if (val == RKBT_AUTH_CANCEL)
		LOGD("request canceled");
	else
		LOGE("invailed request");

	if (code)
		LOGD("Display code: %06u", *code);
}

/*
 * !!!Never write or call delaying or blocking code or functions within this function.
 * !!!切勿在此函数内编写或调用延迟或阻塞的代码或函数。
 *
 * !!!The rdev of some events is NULL. You must determine whether rdev is NULLL, otherwise a crash will occur.
 * !!!某些event的rdev是NULL，必须判断rdev是否为NULLL,否则会出现crash
 */
void GattServer::BtTestStateCb(RkBtRemoteDev *rdev, RK_BT_STATE state) {
    LOGD("==================BtTestStateCb state[%d]",state);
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
		break;
	case RK_BLE_GATT_SERVER_ENABLE_NOTIFY_BY_REMOTE:
	case RK_BLE_GATT_SERVER_DISABLE_NOTIFY_BY_REMOTE:
		//远程设备启用通知功能以针对特定特征生效
		LOGD("+++ ble server notify is %s by remote uuid: %s",
				(state == RK_BLE_GATT_SERVER_ENABLE_NOTIFY_BY_REMOTE) ? "enable" : "disabled",
				uuid);
		break;
	case RK_BLE_GATT_MTU:
		//已过时
		LOGD("+++ ble server MTU: %d ===", *(uint16_t *)data);
		break;
	case RK_BLE_GATT_SERVER_INDICATE_RESP_BY_REMOTE:
		//该服务会向远程开发人员发送通知，并接收来自远程开发人员的确认信息。
		LOGD("+++ ble server receive remote indicate resp uuid: %s", uuid);
		break;

	//CLIENT ROLE
	case RK_BLE_GATT_SERVER_READ_NOT_PERMIT_BY_REMOTE:
		//error handle: org.bluez.Error.NotPermitted
		LOGE("+++ ble client recv error: %s +++", data);
	case RK_BLE_GATT_CLIENT_READ_BY_LOCAL:
		LOGD("+++ ble client recv from remote: data uuid:%s, len:%d+++", uuid, *len);
		for (int i = 0 ; i < *len; i++) {
			LOGD("%02x ", data[i]);
		}

		/*
		//printf("%02x %02x %02x \n", data[0], data[123], data[246]);
		//account data rate
		totalBytes += *len * 8; // 转换为位
		gettimeofday(&now, NULL);
		long elapsed = (now.tv_sec - start.tv_sec) * 1000000 + now.tv_usec - start.tv_usec;
		if (elapsed >= 1000000) { // 每秒计算一次
			printf("Rate: %ld bits/sec [%s]\n", totalBytes / (elapsed / 1000000), uuid);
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
    // bt_connection_callback_ = callback;
}

void GattServer::RegisterBTWriteMsgCallback(BTWriteMsgCallback callback) {
    // bt_gatts_char_write_req_callback_ = callback;
}

//TODO: 调用该接口会崩溃
void GattServer::Stop() {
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

    ret = rk_ble_adv_start();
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

    return 0;
}

int GattServer::BtDisconnect(void) {
    return 0;
}