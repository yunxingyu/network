#ifndef HCI_INTERFACE_
#define HCI_INTERFACE_

#ifdef __cplusplus
extern "C" {
#endif

#include "bluetooth/bluetooth.h"
#include "bluetooth/hci.h"
#include "bluetooth/hci_lib.h"
#include "gdbus.h"
#include <dbus.h>
#include <glib.h>

// int hci_open_dev(int dev_id);

// int hci_close_dev(int fd);

// int hci_send_cmd(int fd, uint16_t ogf, uint16_t ocf, uint8_t plen, void *param);

int hci_set_filter(int fd);

int hci_read_event(int fd, void *buf, int size);

int hci_control_advertisiment(int enable, int dev_index);

int hci_set_advertising_param(unsigned char *param, int dev_index);

int hci_set_advertisiment_data(unsigned char *data, unsigned int size, int dev_index);

int hci_set_scanres_data(unsigned char *data, unsigned int size, int dev_index);

#ifdef __cplusplus
}
#endif

#endif