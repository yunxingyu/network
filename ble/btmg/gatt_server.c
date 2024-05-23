/*
 * Copyright (c) 2018-2022 Allwinner Technology Co. Ltd. All rights reserved.
 * Author: BT Team
 * Date: 2022.03.12
 * Description: gatt-server test demo.
 */

#include <bt_manager.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "bt_dev_list.h"
#include "bt_log.h"
#include "gatt_server.h"

#define TEST_SERVICE_UUID ((char *)"1112")
#define TEST_CHAR_UUID1 ((char *)"2223")
#define TEST_CHAR_UUID2 ((char *)"3334")
#define DEV_NAME_CHAR_UUID2 ((char *)"5555")
#define CCCD_UUID ((char *)"2902")

#define TEST_DESC_UUID ((char *)"00006666-0000-1000-8000-00805F9B34FB")

#define NORDIC_UART_SERVICE_UUID ((char *)"6e400001-b5a3-f393-e0a9-e50e24dcca9e")
#define NORDIC_UART_CHAR_RX_UUID ((char *)"6e400002-b5a3-f393-e0a9-e50e24dcca9e")
#define NORDIC_UART_CHAR_TX_UUID ((char *)"6e400003-b5a3-f393-e0a9-e50e24dcca9e")

#define TEST_BLE_RATE 0

static uint16_t service_handle;
char device_name[28] = "aw-ble-test-007";

static void bt_test_gatt_connection_cb(char *addr, gatts_connection_event_t event, int err) {
    if (event == BT_GATT_CONNECTION) {
        printf("gatt server Connected: %s.\n", addr);
    } else if (event == BT_GATT_DISCONNECT) {
        printf("gatt server Disconnected: %s (reason UNKONW)\n", addr);
    } else {
        printf("gatt server event unkown.\n");
    }
}

static void bt_test_gatt_add_service_cb(gatts_add_svc_msg_t *msg) {
    if (msg != NULL) {
        service_handle = msg->svc_handle;
        printf("add service handle: %d, handle max number: %d\n",
               service_handle, msg->handle_num);
    }
}

static int char_handle = 0;
static int dev_name_char_handle = 0;
static int notify_handle = 0;
static int indicate_handle = 0;

static void bt_test_gatts_add_char_cb(gatts_add_char_msg_t *msg) {
    if (msg != NULL) {
        printf("add char,uuid: %s,chr handle is 0x%04x\n", msg->uuid, msg->char_handle);
        if (strcmp(msg->uuid, DEV_NAME_CHAR_UUID2) == 0) {
            dev_name_char_handle = msg->char_handle;
        } else if (strcmp(msg->uuid, TEST_CHAR_UUID2) == 0) {
            notify_handle = msg->char_handle;
        } else if (strcmp(msg->uuid, TEST_CHAR_UUID1) == 0) {
            indicate_handle = msg->char_handle;
        } else {
            char_handle = msg->char_handle;
        }
    }
}

static void bt_test_gatt_add_desc_cb(gatts_add_desc_msg_t *msg) {
    if (msg != NULL) {
        printf("desc handle is 0x%04x\n", msg->desc_handle);
    }
}

static void bt_test_gatt_char_read_request_cb(gatts_char_read_req_t *chr_read) {
    char value[1];
    static unsigned char count = 0;
    char dev_name[] = "aw_ble_test_1149";

    printf("trans_id:%d,attr_handle:0x%04x,offset:%d\n", chr_read->trans_id, chr_read->attr_handle,
           chr_read->offset);

    if (chr_read) {
        if (chr_read->attr_handle == dev_name_char_handle) {
            gatts_send_read_rsp_t data;
            data.trans_id = chr_read->trans_id;
            data.attr_handle = chr_read->attr_handle;
            data.status = 0x0b;
            data.auth_req = 0x00;
            value[0] = count;
            data.value = dev_name;
            data.value_len = strlen(dev_name);
            bt_manager_gatt_server_send_read_response(&data);
            return;
        }
        gatts_send_read_rsp_t data;
        data.trans_id = chr_read->trans_id;
        data.attr_handle = chr_read->attr_handle;
        data.status = 0x0b;
        data.auth_req = 0x00;
        value[0] = count;
        data.value = value;
        data.value_len = 1;
        bt_manager_gatt_server_send_read_response(&data);
        count++;
    }
}

static void bt_test_gatts_send_indication_cb(gatts_send_indication_t *send_ind) {
    printf("enter_func %d\n", __LINE__);
}

static void bt_test_gatt_char_write_request_cb(gatts_char_write_req_t *char_write) {
    int ret = 0;

#if TEST_BLE_RATE
    uint8_t read_buf[512];
    const int LOOP = 1000;
    static unsigned long int start_ms, end_ms = 0;
    struct timeval tv;

    if ((char_write->trans_id % LOOP) == 1) {
        gettimeofday(&tv, NULL);
        start_ms = tv.tv_sec * 1000 + tv.tv_usec / 1000;
    } else if ((char_write->trans_id % LOOP) == 0) {
        gettimeofday(&tv, NULL);
        end_ms = tv.tv_sec * 1000 + tv.tv_usec / 1000;
        BTMG_INFO("speed: %.2f KB/S", char_write->value_len * (LOOP - 1) * 1.0f / 1024 / (end_ms - start_ms) * 1000);
        memset(read_buf, 0, sizeof(read_buf));
        memcpy(read_buf, char_write->value, char_write->value_len);
        BTMG_INFO("attr_handle: 0x%04x, tran_id: %d, len: %d\n%s", char_write->attr_handle,
                  char_write->trans_id, char_write->value_len, read_buf);
    }
#else
    BTMG_INFO("write need rsp: %d", char_write->need_rsp);
    if (char_write) {
        BTMG_INFO("attr_handle: 0x%04x, tran_id: %d, len: %d", char_write->attr_handle, char_write->trans_id, char_write->value_len);
        bt_manager_hex_dump((char *)" ", 20, (unsigned char *)char_write->value, char_write->value_len);
    }
#endif

    if (char_write->need_rsp) {
        gatts_write_rsp_t data;
        data.trans_id = char_write->trans_id;
        data.attr_handle = char_write->attr_handle;
        data.state = BT_GATT_SUCCESS;
        ret = bt_manager_gatt_server_send_write_response(&data);
        if (ret != 0)
            BTMG_DEBUG("send write response failed!\n");
        else
            BTMG_DEBUG("send write response success!\n");
    }
}

static void bt_test_gatt_desc_read_requset_cb(gatts_desc_read_req_t *desc_read) {
    printf("enter\n");
    char value[1];
    static unsigned char count = 0;
    printf("enter\n");

    printf("trans_id:%d,attr_handle:0x%04x,offset:%d\n", desc_read->trans_id, desc_read->attr_handle,
           desc_read->offset);

    if (desc_read) {
        gatts_send_read_rsp_t data;
        data.trans_id = desc_read->trans_id;
        data.attr_handle = desc_read->attr_handle;
        data.status = 0x0b;
        data.auth_req = 0x00;
        value[0] = count;
        data.value = value;
        data.value_len = 1;
        bt_manager_gatt_server_send_read_response(&data);
        count++;
    }
}

static void bt_test_gatt_desc_write_request_cb(gatts_desc_write_req_t *desc_write) {
    int ret = 0;

    printf("enter\n");
    printf("desc_write->need_rsp: %d\n", desc_write->need_rsp);
    printf("desc_write->attr_handle: 0x%04x\n", desc_write->attr_handle);

    if (desc_write->need_rsp) {
        gatts_write_rsp_t data;
        data.trans_id = desc_write->trans_id;
        data.attr_handle = desc_write->attr_handle;
        data.state = BT_GATT_SUCCESS;
        ret = bt_manager_gatt_server_send_write_response(&data);
        if (ret != 0)
            printf("send write response failed!\n");
        else
            printf("send write response success!\n");
    }
}

static void set_adv_param(void) {
    btmg_le_advertising_parameters_t adv_params;

    adv_params.min_interval = 0x0020;
    adv_params.max_interval = 0x01E0; /*range from 0x0020 to 0x4000*/
    adv_params.own_addr_type = BTMG_LE_RANDOM_ADDRESS;
    adv_params.adv_type = BTMG_LE_ADV_IND; /*ADV_IND*/
    adv_params.chan_map =
        BTMG_LE_ADV_CHANNEL_ALL; /*0x07, *bit0:channel 37, bit1: channel 38, bit2: channel39*/
    adv_params.filter = BTMG_LE_PROCESS_ALL_REQ;
    bt_manager_le_set_adv_param(&adv_params);
}

static void le_set_adv_data(const char *ble_name, uint16_t uuid) {
    int index, ret;
    char advdata[31] = {0};
    index = 0;

    advdata[index] = 0x02;     /* flag len */
    advdata[index + 1] = 0x01; /* type for flag */
    advdata[index + 2] = 0x1A; // 0x05

    index += advdata[index] + 1;

    advdata[index] = strlen(ble_name) + 1; /* name len */
    advdata[index + 1] = 0x09;             /* type for local name */
    int name_len;
    name_len = strlen(ble_name);
    strcpy(&(advdata[index + 2]), ble_name);
    index += advdata[index] + 1;

    advdata[index] = 0x03;     /* uuid len */
    advdata[index + 1] = 0x03; /* type for complete list of 16-bit uuid */
    advdata[index + 2] = (char)(uuid & 0xFF);
    advdata[index + 3] = (char)((uuid >> 8) & 0xFF);
    index += advdata[index] + 1;

    BTMG_INFO("ble name = [%s]", ble_name);

    btmg_scan_rsp_data_t adv;
    adv.data_len = index;
    memcpy(adv.data, advdata, 31);
    bt_manager_le_set_scan_rsp_data(&adv);
}

void bt_gatt_server_register_callback(btmg_callback_t *cb) {
    cb->btmg_gatt_server_cb.gatts_add_svc_cb = bt_test_gatt_add_service_cb;
    cb->btmg_gatt_server_cb.gatts_add_char_cb = bt_test_gatts_add_char_cb;
    cb->btmg_gatt_server_cb.gatts_add_desc_cb = bt_test_gatt_add_desc_cb;
    cb->btmg_gatt_server_cb.gatts_connection_event_cb = bt_test_gatt_connection_cb;
    cb->btmg_gatt_server_cb.gatts_char_read_req_cb = bt_test_gatt_char_read_request_cb;
    cb->btmg_gatt_server_cb.gatts_char_write_req_cb = bt_test_gatt_char_write_request_cb;
    cb->btmg_gatt_server_cb.gatts_desc_read_req_cb = bt_test_gatt_desc_read_requset_cb;
    cb->btmg_gatt_server_cb.gatts_desc_write_req_cb = bt_test_gatt_desc_write_request_cb;
    cb->btmg_gatt_server_cb.gatts_send_indication_cb = bt_test_gatts_send_indication_cb;
}

static int bt_gatt_server_register_bt_test_svc() {
    gatts_add_svc_t svc;
    gatts_add_char_t chr1;
    gatts_add_char_t chr2;
    gatts_add_char_t chr3;
    gatts_add_desc_t desc1;
    gatts_add_desc_t desc2;

    printf("add service,uuid:%s\n", TEST_SERVICE_UUID);
    svc.number = 10;
    svc.uuid = TEST_SERVICE_UUID;
    svc.primary = true;
    bt_manager_gatt_server_create_service(&svc);

    chr1.permissions = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    chr1.properties = BT_GATT_CHAR_PROPERTY_READ | BT_GATT_CHAR_PROPERTY_WRITE |
                      BT_GATT_CHAR_PROPERTY_INDICATE;
    chr1.svc_handle = service_handle;
    chr1.uuid = TEST_CHAR_UUID1;
    bt_manager_gatt_server_add_characteristic(&chr1);

    desc1.permissions = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    desc1.uuid = CCCD_UUID;
    desc1.svc_handle = service_handle;
    bt_manager_gatt_server_add_descriptor(&desc1);

    chr2.permissions = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    chr2.properties =
        BT_GATT_CHAR_PROPERTY_READ | BT_GATT_CHAR_PROPERTY_WRITE | BT_GATT_CHAR_PROPERTY_NOTIFY;
    chr2.svc_handle = service_handle;
    chr2.uuid = TEST_CHAR_UUID2;
    bt_manager_gatt_server_add_characteristic(&chr2);

    desc2.permissions = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE;
    desc2.uuid = CCCD_UUID;
    desc2.svc_handle = service_handle;
    bt_manager_gatt_server_add_descriptor(&desc2);

    chr3.permissions = BT_GATT_PERM_READ;
    chr3.properties = BT_GATT_CHAR_PROPERTY_READ;
    chr3.svc_handle = service_handle;
    chr3.uuid = DEV_NAME_CHAR_UUID2;
    bt_manager_gatt_server_add_characteristic(&chr3);

    return 0;
}

static btmg_callback_t *bt_callback = NULL;

int bt_gatt_server_init() {
  
    bt_manager_gatt_server_init();

    bt_gatt_server_register_bt_test_svc();
    set_adv_param();
    le_set_adv_data(device_name, 0);
    //bt_manager_le_enable_adv(true);
    return 0;
}

int bt_init(){
    if (bt_manager_preinit(&bt_callback) != 0) {
        printf("bt preinit failed!\n");
        return -1;
    }

    bt_manager_set_default_profile(true);

    bt_gatt_server_register_callback(bt_callback);

    if (bt_manager_init(bt_callback) != 0) {
        printf("bt manager init failed.\n");
        return -1;
    }

    btmg_dev_list_new();

    system("/etc/bluetooth/bt_init.sh ble_start");
    /*gatt server*/
    bt_gatt_server_init();

    return 0;
}

int bt_gatt_server_deinit() {
    bt_manager_gatt_server_deinit();
    return 0;
}

int bt_send_indication(int attr_handle, char *data, int len) {
    char default_data[] = "hello";
    gatts_indication_data_t indication_data;
    indication_data.attr_handle = attr_handle;
    indication_data.value = data;
    indication_data.value_len = len;

    if (data == NULL || len == 0) {
        indication_data.value = default_data;
        indication_data.value_len = strlen(default_data);
    }
    int ret = bt_manager_gatt_server_send_indication(&indication_data);
    return ret;
}

int bt_send_notify(int attr_handle, char *data, int len) {
    char default_data[] = "hello";

    gatts_notify_data_t notify_data;
    notify_data.attr_handle = attr_handle;
    notify_data.value = data;
    notify_data.value_len = len;

    if (data == NULL || len == 0) {
        notify_data.value = default_data;
        notify_data.value_len = strlen(default_data);
    }
    int ret = bt_manager_gatt_server_send_notify(&notify_data);
    return ret;
}


