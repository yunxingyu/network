#ifndef __BT_MANAGER_H
#define __BT_MANAGER_H
typedef enum {
    BT_GAP_CONNECTION,
    BT_GAP_DISCONNECT,
    BT_GATT_CONNECTION,
    BT_GATT_DISCONNECT,
} gatts_connection_event_t;

#define GATT_MAX_ATTR_LEN 600
typedef struct {
    unsigned int trans_id;
    int attr_handle;
    int offset;
    char value[GATT_MAX_ATTR_LEN];
    int value_len;
    bool need_rsp;
} gatts_char_write_req_t;
#endif