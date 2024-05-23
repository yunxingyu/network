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
#ifdef __cplusplus
}
#endif
#endif