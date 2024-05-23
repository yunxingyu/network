#ifndef GATT_SERVER_H
#define GATT_SERVER_H
#include <bt_manager.h>
#ifdef __cplusplus
extern "C" {
#endif
extern int bt_init();
extern void bt_gatt_server_register_callback(btmg_callback_t *cb);
extern int bt_gatt_server_init();
extern int bt_gatt_server_deinit();
extern int bt_send_indication(int attr_handle, char *data, int len);
extern int bt_send_notify(int attr_handle, char *data, int len);
extern void bt_set_scan_rsp(const char *data, const uint8_t type);
extern void bt_set_adv_data(const char *ble_name, uint16_t uuid);
#ifdef __cplusplus
}
#endif
#endif