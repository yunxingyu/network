/*
 *
 *  BlueZ - Bluetooth protocol stack for Linux
 *
 *  Copyright (C) 2006-2010  Nokia Corporation
 *  Copyright (C) 2004-2010  Marcel Holtmann <marcel@holtmann.org>
 *  Copyright (C) 2007-2008  Fabien Chevalier <fabchevalier@free.fr>
 *
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 */
#ifndef GATT_SERVICE_H
#define GATT_SERVICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "gdbus.h"
#include <dbus.h>
#include <glib.h>

#define ERROR_INTERFACE "org.bluez.Error"

typedef void (*DisconnectCallback) (void);
typedef void (*PropertyCallback) (const char *interface, const char *name, int yes);
typedef void (*GattClientCallback) (int);
typedef void (*ReadCallback)(uint8_t* buf, int len);
typedef void (*WriteCallback)(uint8_t* buf, int len);
typedef void (*SendCallback)(const uint8_t* buf, int len);
typedef void (*RecvCallback)(const uint8_t* buf, int len);
void    bluez_acquire_notify(GattClientCallback cb);
void    bluez_acquire_write(GattClientCallback cb);
void    bluez_set_read_cb(ReadCallback cb);

struct ad_data {
	uint8_t data[25];
	uint8_t len;
};

struct GDBusClientAppData
{
    char                *service_uuid;
    char                *write_uuid;
    char                *notify_uuid;
	GDBusClientFunction readyCb;
	GDBusClientFunction connectCb;
	GDBusClientFunction notifyPropertyCb;
    PropertyCallback    propertyCb;
    SendCallback        sendCb;
    RecvCallback        recvCb;
    DisconnectCallback  disconnectCb;
};
typedef struct GDBusClientAppData GDBusClientAppData;

DBusMessage *btd_error_invalid_args(DBusMessage *msg);
DBusMessage *btd_error_invalid_args_str(DBusMessage *msg, const char *str);
DBusMessage *btd_error_busy(DBusMessage *msg);
DBusMessage *btd_error_already_exists(DBusMessage *msg);
DBusMessage *btd_error_not_supported(DBusMessage *msg);
DBusMessage *btd_error_not_connected(DBusMessage *msg);
DBusMessage *btd_error_already_connected(DBusMessage *msg);
DBusMessage *btd_error_not_available(DBusMessage *msg);
DBusMessage *btd_error_in_progress(DBusMessage *msg);
DBusMessage *btd_error_does_not_exist(DBusMessage *msg);
DBusMessage *btd_error_not_authorized(DBusMessage *msg);
DBusMessage *btd_error_not_permitted(DBusMessage *msg, const char *str);
DBusMessage *btd_error_no_such_adapter(DBusMessage *msg);
DBusMessage *btd_error_agent_not_available(DBusMessage *msg);
DBusMessage *btd_error_not_ready(DBusMessage *msg);
DBusMessage *btd_error_failed(DBusMessage *msg, const char *str);

/*
	开启/关闭蓝牙电源
*/
void cmd_power(dbus_bool_t powered);

/*
	开启/关闭蓝牙扫描
*/
void cmd_scan(dbus_bool_t enable);

/*
	连接蓝牙设备
*/
void cmd_connect(char *mac);

/*
	选择gatt属性
*/
void cmd_select_attribute(char *arg);

/*
	开启通知功能
*/
void cmd_notify(dbus_bool_t enable);

/*
	读数据
*/
void cmd_read(char *uuid);

/*
	写数据
	@param str: 传来的字符串是以空格分开的字符的ASCII
*/
void cmd_write(char *str);

/*
    断开连接
*/
void cmd_disconn();

/*
	设置蓝牙名字
*/
void cmd_advertise_name(char * name);

/*
    set advertise discoverable
*/
void cmd_advertise_discoverable(dbus_bool_t enable);

/*
    设置广播UUID
    example:
        const char *argv[] = {"0x1234", NULL};
    必须以NULL结尾
*/
void cmd_advertise_uuids(const char *argv[]);

/*
    Set/Get advertise service data
*/
void cmd_advertise_service(int argc, char *argv[]);

/*
    Set/Get advertise manufacturer data
    不区分厂商id和buffer，放在同一个buffer里
*/
void cmd_advertise_manufacturer(uint16_t id, char *data, uint8_t len);

/*
    Set advertise data all 
*/
void cmd_advertise_manufactur_data(uint8_t *data, int len);
/*
    Set advertise data
*/
void cmd_advertise_data(uint8_t type, char **data, uint8_t len);


/*
    Set advertise data
*/
void new_cmd_advertise_data(uint8_t type, struct ad_data tmp_data);

/*
	开启/关闭蓝牙广播
*/
void cmd_advertise(dbus_bool_t enable);

/*
	注册gatt服务
*/
void cmd_create_gatt_service(char *uuid, char *chr_uuid, char *desc_uuid, char *chr_uuid1,char *desc_uuid1);

/*
    开启从模式
*/
int slave_pattern();


/*
    从模式初始化: 放到线程函数里，该函数会阻塞，也包括释放资源
    @param readyCb:             读回调函数
    @param connectCb:           连接回调函数
    @param notifyPropertyCb:    通知开关开启/关闭的回调函数
    @param propertyCb:          属性变化回调函数
    @param sendCb:              发送回调函数
    @param recvCb:              接收回调函数
*/
int bluez_slave_pattern_init(GDBusClientFunction readyCb,
    GDBusClientFunction connectCb,
    GDBusClientFunction notifyPropertyCb,
    PropertyCallback propertyCb,
    SendCallback sendCb,
    RecvCallback recvCb);
/*
    从模式：主动发送数据
*/
void bluez_slave_send_data(const uint8_t *buf, int len);


/*
    从模式初始化：分配资源
*/
int bluez_slave_init(GDBusClientAppData data);

/*
    从模式：释放资源
*/
int bluez_slave_uninit();
#ifdef __cplusplus
}
#endif

#endif