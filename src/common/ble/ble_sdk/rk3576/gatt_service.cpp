#include "gatt_service.h"
#include "bt_dev_list.h"
#include "bt_log.h"
#include "stdlib.h"
#include "stdio.h"

#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "file_utils.h"
#include "ld_log.h"
#include "ld_ble_protocol.h"
#include "date_time.h"

static void ExecCommand(char cmdline[], char recv_buff[], int len) {
	LOGD("[BT_DEBUG] execute: %s\n", cmdline);

	FILE *stream = NULL;
	char *tmp_buff = recv_buff;

	memset(recv_buff, 0, len);

	if ((stream = popen(cmdline, "r")) != NULL) {
		while (fgets(tmp_buff, len, stream)) {
			//pr_info("tmp_buf[%d]: %s\n", strlen(tmp_buff), tmp_buff);
			tmp_buff += strlen(tmp_buff);
			len -= strlen(tmp_buff);
			if (len <= 1)
				break;
		}

		LOGD("[BT_DEBUG] execute_r: %s", recv_buff);
		pclose(stream);
	} else
		LOGE("[popen] error: %s\n", cmdline);
}

GattServer *GattServer::instance_ = nullptr;
std::mutex GattServer::instance_mutex_;
uint16_t GattServer::service_handle = 0;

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
	static char *chr_props[] = { "read", "write", "notify", "indicate", "write-without-response", NULL };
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
    snprintf(bt_content_.ble_content.ble_name, sizeof(bt_content_.ble_content.ble_name) - 1, "%s", ble_name_);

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
		gatt->chr_uuid[0].chr_props = chr_props;

		gatt->chr_uuid[1].uuid = DEFAULT_CHAR_UUID2;
		gatt->chr_uuid[1].chr_props = chr_props;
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
		bt_content_.ble_content.adv_server_uuid.uuid = AD_SERVICE_UUID16;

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

int CreateBtConf(struct bt_conf *conf) {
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
    bt_connection_callback_ = callback;
}

void GattServer::RegisterBTAddSvcMsgCallback(BTAddSvcMsgCallback callback) {
    bt_gatts_add_service_callback_ = callback;
}

void GattServer::RegisterBTAddCharMsgCallback(BTAddCharMsgCallback callback) {
    bt_gatts_add_char_callback_ = callback;
}

void GattServer::RegisterBTAddDescMsgCallback(BTAddDescMsgCallback callback) {
    bt_gatts_add_desc_callback_ = callback;
}

void GattServer::RegisterBTReadMsgCallback(BTReadMsgCallback callback) {
    bt_gatts_char_read_req_callback_ = callback;
}

void GattServer::RegisterBTWriteMsgCallback(BTWriteMsgCallback callback) {
    bt_gatts_char_write_req_callback_ = callback;
}

void GattServer::RegisterBTDescReadReqCallback(BTDescReadReqCallback callback) {
    bt_gatts_desc_read_req_callback_ = callback;
}

void GattServer::RegisterBTDescWriteReqCallback(BTDescWriteReqCallback callback) {
    bt_gatts_desc_write_req_callback_ = callback;
}

void GattServer::RegisterBTSendIndicationCallback(BTSendIndicationCallback callback) {
    bt_gatts_send_indication_callback_ = callback;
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

void GattServer::BtConnectionCb(char *addr, gatts_connection_event_t event, int err) {
    GattServer::GetInstance()->bt_connection_callback_(addr, event, err);
}

void GattServer::BtAddSvcMsgCb(gatts_add_svc_msg_t *p_data) {
    GattServer::GetInstance()->bt_gatts_add_service_callback_(p_data);
}

void GattServer::BtAddCharMsgCb(gatts_add_char_msg_t *p_data) {
    GattServer::GetInstance()->bt_gatts_add_char_callback_(p_data);
}

void GattServer::BtAddDescMsgCb(gatts_add_desc_msg_t *p_data) {
    GattServer::GetInstance()->bt_gatts_add_desc_callback_(p_data);
}

void GattServer::BtReadMsgCb(gatts_char_read_req_t *char_read) {
    GattServer::GetInstance()->bt_gatts_char_read_req_callback_(char_read);
}

void GattServer::BtWriteRequestCb(gatts_char_write_req_t *char_write) {
    if (char_write == nullptr) {
        BTMG_WARNG("ble recv NULL data");
        return;
    }

    // {
    //     BTMG_INFO("char_write_cb trans_id:%d,attr_handle:0x%04x,value_len:%d", char_write->trans_id,char_write->attr_handle,char_write->value_len);
    //     bt_manager_hex_dump((char *)" ", 20, (unsigned char *)char_write->value, char_write->value_len);
    // }

    GattServer::GetInstance()->bt_gatts_char_write_req_callback_(char_write);

    if (char_write->need_rsp) {
        GattServer::GetInstance()->SendWriteResponse(char_write);
    }
}

void GattServer::BtDescReadReqCb(gatts_desc_read_req_t *desc_read) {
    GattServer::GetInstance()->bt_gatts_desc_read_req_callback_(desc_read);
}

void GattServer::BtDescWriteReqCb(gatts_desc_write_req_t *desc_write) {
    GattServer::GetInstance()->bt_gatts_desc_write_req_callback_(desc_write);
}

void GattServer::BtSendIndicationCb(gatts_send_indication_t *send_ind) {
    GattServer::GetInstance()->bt_gatts_send_indication_callback_(send_ind);
}

void GattServer::RegisterBtServer() {
    gatts_add_svc_t     svc;
    gatts_add_char_t    chr1;
    gatts_add_char_t    chr2;
    gatts_add_desc_t    desc1;
    gatts_add_desc_t    desc2;

    BTMG_INFO("add gtt_service uuid:%s\n", DEFAULT_SERVICE_UUID);
    svc.number          = 10;
    svc.uuid            = DEFAULT_SERVICE_UUID;
    svc.primary         = true;
    bt_manager_gatt_server_create_service(&svc);

    chr1.permissions    = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    chr1.properties     = BT_GATT_CHAR_PROPERTY_WRITE;
    chr1.svc_handle     = service_handle;
    chr1.uuid           = DEFAULT_CHAR_UUID1;
    bt_manager_gatt_server_add_characteristic(&chr1);

    desc1.permissions   = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    desc1.uuid          = CCCD_UUID;
    desc1.svc_handle    = service_handle;
    bt_manager_gatt_server_add_descriptor(&desc1);

    chr2.permissions    = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    chr2.properties     = BT_GATT_CHAR_PROPERTY_READ | BT_GATT_CHAR_PROPERTY_WRITE | BT_GATT_CHAR_PROPERTY_NOTIFY;
    chr2.svc_handle     = service_handle;
    chr2.uuid           = DEFAULT_CHAR_UUID2;
    bt_manager_gatt_server_add_characteristic(&chr2);

    desc2.permissions   = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    desc2.uuid          = CCCD_UUID;
    desc2.svc_handle    = service_handle;
    bt_manager_gatt_server_add_descriptor(&desc2);
}

void GattServer::SetAdvParam(void) {
    btmg_le_advertising_parameters_t adv_params;

    adv_params.min_interval     = 0x0020;
    adv_params.max_interval     = 0x01E0; /*range from 0x0020 to 0x4000*/
    adv_params.own_addr_type    = BTMG_LE_RANDOM_ADDRESS;
    adv_params.adv_type         = BTMG_LE_ADV_IND; /*ADV_IND*/
    adv_params.chan_map         = BTMG_LE_ADV_CHANNEL_ALL; /*0x07, *bit0:channel 37, bit1: channel 38, bit2: channel39*/
    adv_params.filter           = BTMG_LE_PROCESS_ALL_REQ;
    bt_manager_le_set_adv_param(&adv_params);
}

int GattServer::SetAdvData(const char *ble_name_, uint16_t uuid) {
    int index = 0;
    char advdata[31] = {0};

    advdata[index]      = 0x02;     // flag len
    advdata[index + 1]  = 0x01;     // type for flag
    advdata[index + 2]  = 0x1A;     // 0x05

    index += advdata[index] + 1;

    advdata[index]      = strlen(ble_name_) + 1; // name len
    advdata[index + 1]  = 0x09;                 // type for local name
    strcpy(&(advdata[index + 2]), ble_name_);
    index += advdata[index] + 1;

    advdata[index]      = 0x03;     // uuid len
    advdata[index + 1]  = 0x03;     // type for complete list of 16-bit uuid
    advdata[index + 2]  = (char)(uuid & 0xFF);
    advdata[index + 3]  = (char)((uuid >> 8) & 0xFF);
    index += advdata[index] + 1;
    btmg_adv_data_t adv;
    adv.data_len = index;
    memcpy(adv.data, advdata, 31);
    return bt_manager_le_set_adv_data(&adv);
}

int GattServer::SetScanRsp(const char *rspdata, const uint8_t type) {
    int index = 0;
    char rsp_data[31] = {0};
    rsp_data[index] = strlen(rspdata) + sizeof(uint8_t);
    rsp_data[index + 1] = type;
    strcpy(&(rsp_data[index + 2]), rspdata);
    index += rsp_data[index] + sizeof(uint8_t);

    btmg_scan_rsp_data_t adv;
    adv.data_len = index;
    memcpy(adv.data, rsp_data, 31);

    printf("index:%d\n", index);
    for (int i = 0; i < 31; i++) {
        printf("%d ", rsp_data[i]);
    }
    printf("\n");

    return bt_manager_le_set_scan_rsp_data(&adv);
}

int GattServer::BtSendIndication(int attr_handle, char *data, int len) {
    if (data == nullptr || len == 0) {
        return -1;
    }

    gatts_indication_data_t     indication_data;
    indication_data.attr_handle = attr_handle;
    indication_data.value       = data;
    indication_data.value_len   = len;

    return bt_manager_gatt_server_send_indication(&indication_data);
}

int GattServer::BtSendNotify(int attr_handle, char *data, int len) {
    if (data == nullptr || len == 0) {
        return -1;
    }

    gatts_notify_data_t     notify_data;
    notify_data.attr_handle = attr_handle;
    notify_data.value       = data;
    notify_data.value_len   = len;
    return bt_manager_gatt_server_send_notify(&notify_data);
}

void GattServer::SendWriteResponse(gatts_char_write_req_t *char_write) {
    gatts_write_rsp_t   data;
    data.trans_id       = char_write->trans_id;
    data.attr_handle    = char_write->attr_handle;
    data.state          = BT_GATT_SUCCESS;
    if (bt_manager_gatt_server_send_write_response(&data) != 0) {
        LOGE("send write response failed!\n");
    }
}

void GattServer::DefaultBtConnectionCb(char *addr, gatts_connection_event_t event, int err) {
    if (event == BT_GATT_CONNECTION) {
        BTMG_INFO("gatt server Connected: %s\n", addr);
    } else if (event == BT_GATT_DISCONNECT) {
        BTMG_INFO("gatt server Disconnected: %s\n", addr);
    } else {
        BTMG_INFO("gatt server event unkown.\n");
    }
}

void GattServer::DefaultBtAddSvcMsgCb(gatts_add_svc_msg_t *p_data) {
    if (p_data != nullptr) {
        service_handle = p_data->svc_handle;
        BTMG_INFO("add service handle: %d, handle max number: %d\n", service_handle, p_data->handle_num);
    }
}

void GattServer::DefaultBtAddCharMsgCb(gatts_add_char_msg_t *p_data) {
    static int char_handle = 0;
    static int notify_handle = 0;
    static int indicate_handle = 0;
    if (p_data != nullptr) {
        BTMG_INFO("add char,uuid: %s,chr handle is 0x%04x\n", p_data->uuid, p_data->char_handle);
        if (strcmp(p_data->uuid, DEFAULT_CHAR_UUID2) == 0) {
            notify_handle = p_data->char_handle;
            BTMG_INFO("notify_handle:%d", notify_handle);
        } else if (strcmp(p_data->uuid, DEFAULT_CHAR_UUID1) == 0) {
            indicate_handle = p_data->char_handle;
            BTMG_INFO("indicate_handle:%d", indicate_handle);
        } else {
            char_handle = p_data->char_handle;
            BTMG_INFO("char_handle:%d", char_handle);
        }
    }
}

void GattServer::DefaultBtAddDescMsgCb(gatts_add_desc_msg_t *p_data) {
    if (p_data != nullptr) {
        BTMG_INFO("desc handle is 0x%04x\n", p_data->desc_handle);
    }
}

void GattServer::DefaultBtReadMsgCb(gatts_char_read_req_t *char_read) {
    char value[1];
    static unsigned char count = 0;

    if(char_read == nullptr) {
        BTMG_INFO("input null point !!!");
        return;
    }
    BTMG_INFO("trans_id:%d,attr_handle:0x%04x,offset:%d\n", char_read->trans_id, char_read->attr_handle, char_read->offset);

    if (char_read) {
        gatts_send_read_rsp_t data;
        data.trans_id       = char_read->trans_id;
        data.attr_handle    = char_read->attr_handle;
        data.status         = 0x0b;
        data.auth_req       = 0x00;
        value[0]            = count;
        data.value          = value;
        data.value_len      = 1;
        bt_manager_gatt_server_send_read_response(&data);
        count++;
    }
}

void GattServer::DefaultBtWriteRequestCb(gatts_char_write_req_t *char_write) {
    if (char_write == nullptr) {
        BTMG_INFO("ble recv NULL data");
        return;
    }

    {
        BTMG_INFO("char_write_cb trans_id:%d,attr_handle:0x%04x,value_len:%d", char_write->trans_id,char_write->attr_handle,char_write->value_len);
        bt_manager_hex_dump((char *)" ", 20, (unsigned char *)char_write->value, char_write->value_len);
    }

    if (char_write->need_rsp) {
        GattServer::GetInstance()->SendWriteResponse(char_write);
    }
}

void GattServer::DefaultBtDescReadReqCb(gatts_desc_read_req_t *desc_read) {
    if(desc_read == nullptr) {
        BTMG_INFO("input null point !!!");
        return;
    }

    char value[1];
    static unsigned char count = 0;
    BTMG_INFO("trans_id:%d,attr_handle:0x%04x,offset:%d\n", desc_read->trans_id, desc_read->attr_handle, desc_read->offset);

    if (desc_read) {
        gatts_send_read_rsp_t data;
        data.trans_id       = desc_read->trans_id;
        data.attr_handle    = desc_read->attr_handle;
        data.status         = 0x0b;
        data.auth_req       = 0x00;
        value[0]            = count;
        data.value          = value;
        data.value_len      = 1;
        bt_manager_gatt_server_send_read_response(&data);
        count++;
    }
}
 
void GattServer::DefaultBtDescWriteReqCb(gatts_desc_write_req_t *desc_write) {
    // BTMG_INFO("char_write_cb trans_id:%d,attr_handle:0x%04x,value_len:%d", desc_write->trans_id,desc_write->attr_handle,desc_write->value_len);

    if (desc_write->need_rsp) {
        gatts_write_rsp_t data;
        data.trans_id       = desc_write->trans_id;
        data.attr_handle    = desc_write->attr_handle;
        data.state          = BT_GATT_SUCCESS;
        if (bt_manager_gatt_server_send_write_response(&data) == 0) {
            BTMG_INFO("send write response success!\n");
        } else {
            BTMG_WARNG("send write response failed!\n");
        }
    }
}

void GattServer::DefaultBtSendIndicationCb(gatts_send_indication_t *send_ind) {
    BTMG_INFO("enter_func %d\n", __LINE__);
}
