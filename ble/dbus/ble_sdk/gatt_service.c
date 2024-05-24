/*
 *
 *  BlueZ - Bluetooth protocol stack for Linux
 *
 *  Copyright (C) 2014  Instituto Nokia de Tecnologia - INdT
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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <unistd.h>

#include <dbus.h>
#include <glib.h>

#include "gdbus.h"

#include "gatt_service.h"

#define GATT_MGR_IFACE "org.bluez.GattManager1"
#define GATT_SERVICE_IFACE "org.bluez.GattService1"
#define GATT_CHR_IFACE "org.bluez.GattCharacteristic1"
#define GATT_DESCRIPTOR_IFACE "org.bluez.GattDescriptor1"

/* Immediate Alert Service UUID */
#define IAS_UUID "0000FFFF-0000-1000-8000-00805f9b34fb"
#define ALERT_LEVEL_CHR_UUID "0000AAAA-0000-1000-8000-00805f9b34fb"
#define IAS_UUID1 "A00B"
#define IAS_UUID2 "A00C"
#define IAS_UUID3 "A00D"
#define ALERT_LEVEL_CHR_UUID1 "00002b06-0000-1000-8000-00805f9b34fb"
#define ALERT_LEVEL_CHR_UUID2 "00002c07-0000-1000-8000-00805f9b34fb"
/* Random UUID for testing purpose */

/* Random UUID for testing purpose */
#define READ_WRITE_DESCRIPTOR_UUID "8260c653-1a54-426b-9e36-e84c238bc669"
#define READ_WRITE_DESCRIPTOR_UUID1 "0260c653-1a54-426b-9e36-e84c238bc669"
#define READ_WRITE_DESCRIPTOR_UUID2 "FFFF"

// 乐动服务UUID
// advertise uuid
#define LD_NET_CFG_BLUEZ_SERVICE_UUID "0000FFF0-0000-1000-8000-00805f9b34fb"

// charateristics
#define LD_NET_CFG_NOTIFY_UUID "00002B10-0000-1000-8000-00805f9b34fb"
#define LD_NET_CFG_WRITE_UUID "00002B11-0000-1000-8000-00805f9b34fb"

static char service_uuid[64] = {0};
static char notify_uuid[64] = {0};
static char write_uuid[64] = {0};

#define LD_NET_CFG_NOTIFY_RW_DESC_UUID NULL
#define LD_NET_CFG_WRITE_RW_DESC_UUID NULL

static const char *ld_chr_notify_props[] = {"notify", "read", "write", NULL};
static const char *ld_desc_notify_props[] = {"read", NULL, NULL};

static const char *ld_chr_write_props[] = {"write", "write-without-response", NULL, NULL};
static const char *ld_desc_write_props[] = {"read", NULL, NULL};

#define AD_PATH "/org/bluez/advertising"
#define AD_IFACE "org.bluez.LEAdvertisement1"

struct pipe_io {
    GDBusProxy *proxy;
    struct io *io;
    uint16_t mtu;
    GattClientCallback cb;
};

static struct pipe_io notify_io;
static struct pipe_io write_io;

static ReadCallback notify_cb = NULL;

static GDBusProxy *characteristicRd;
static GDBusProxy *characteristicWr;

// static const char *ad_arguments[] = {
// 	"on",
// 	"off",
// 	"peripheral",
// 	"broadcast",
// 	NULL
// };

// 基站特征 UUID
// 通过UUID来选择属性的时候，目前不支持切换，还不知道具体原因
#define BASE_STATION_READ_UUID "0000fff1-0000-1000-8000-00805f9b34fb"
// #define BASE_STATION_READ_UUID "/org/bluez/hci0/dev_20_21_11_28_03_97/service0001/char0004"
#define BASE_STATION_WRITE_UUID "0000fff2-0000-1000-8000-00805f9b34fb"
// #define BASE_STATION_WRITE_UUID	"/org/bluez/hci0/dev_20_21_11_28_03_97/service0001/char0002"

bool client_ready_flag = FALSE;
bool slave_client_ready_flag = FALSE;

// #define EXIT_FAILURE -1
// #define EXIT_SUCCESS 0

// 以下参数来源于util.c
static const struct {
    uint16_t uuid;
    const char *str;
} uuid16_table[] = {
    {0x0001, "SDP"},
    {0x0003, "RFCOMM"},
    {0x0005, "TCS-BIN"},
    {0x0007, "ATT"},
    {0x0008, "OBEX"},
    {0x000f, "BNEP"},
    {0x0010, "UPNP"},
    {0x0011, "HIDP"},
    {0x0012, "Hardcopy Control Channel"},
    {0x0014, "Hardcopy Data Channel"},
    {0x0016, "Hardcopy Notification"},
    {0x0017, "AVCTP"},
    {0x0019, "AVDTP"},
    {0x001b, "CMTP"},
    {0x001e, "MCAP Control Channel"},
    {0x001f, "MCAP Data Channel"},
    {0x0100, "L2CAP"},
    /* 0x0101 to 0x0fff undefined */
    {0x1000, "Service Discovery Server Service Class"},
    {0x1001, "Browse Group Descriptor Service Class"},
    {0x1002, "Public Browse Root"},
    /* 0x1003 to 0x1100 undefined */
    {0x1101, "Serial Port"},
    {0x1102, "LAN Access Using PPP"},
    {0x1103, "Dialup Networking"},
    {0x1104, "IrMC Sync"},
    {0x1105, "OBEX Object Push"},
    {0x1106, "OBEX File Transfer"},
    {0x1107, "IrMC Sync Command"},
    {0x1108, "Headset"},
    {0x1109, "Cordless Telephony"},
    {0x110a, "Audio Source"},
    {0x110b, "Audio Sink"},
    {0x110c, "A/V Remote Control Target"},
    {0x110d, "Advanced Audio Distribution"},
    {0x110e, "A/V Remote Control"},
    {0x110f, "A/V Remote Control Controller"},
    {0x1110, "Intercom"},
    {0x1111, "Fax"},
    {0x1112, "Headset AG"},
    {0x1113, "WAP"},
    {0x1114, "WAP Client"},
    {0x1115, "PANU"},
    {0x1116, "NAP"},
    {0x1117, "GN"},
    {0x1118, "Direct Printing"},
    {0x1119, "Reference Printing"},
    {0x111a, "Basic Imaging Profile"},
    {0x111b, "Imaging Responder"},
    {0x111c, "Imaging Automatic Archive"},
    {0x111d, "Imaging Referenced Objects"},
    {0x111e, "Handsfree"},
    {0x111f, "Handsfree Audio Gateway"},
    {0x1120, "Direct Printing Refrence Objects Service"},
    {0x1121, "Reflected UI"},
    {0x1122, "Basic Printing"},
    {0x1123, "Printing Status"},
    {0x1124, "Human Interface Device Service"},
    {0x1125, "Hardcopy Cable Replacement"},
    {0x1126, "HCR Print"},
    {0x1127, "HCR Scan"},
    {0x1128, "Common ISDN Access"},
    /* 0x1129 and 0x112a undefined */
    {0x112d, "SIM Access"},
    {0x112e, "Phonebook Access Client"},
    {0x112f, "Phonebook Access Server"},
    {0x1130, "Phonebook Access"},
    {0x1131, "Headset HS"},
    {0x1132, "Message Access Server"},
    {0x1133, "Message Notification Server"},
    {0x1134, "Message Access Profile"},
    {0x1135, "GNSS"},
    {0x1136, "GNSS Server"},
    {0x1137, "3D Display"},
    {0x1138, "3D Glasses"},
    {0x1139, "3D Synchronization"},
    {0x113a, "MPS Profile"},
    {0x113b, "MPS Service"},
    /* 0x113c to 0x11ff undefined */
    {0x1200, "PnP Information"},
    {0x1201, "Generic Networking"},
    {0x1202, "Generic File Transfer"},
    {0x1203, "Generic Audio"},
    {0x1204, "Generic Telephony"},
    {0x1205, "UPNP Service"},
    {0x1206, "UPNP IP Service"},
    {0x1300, "UPNP IP PAN"},
    {0x1301, "UPNP IP LAP"},
    {0x1302, "UPNP IP L2CAP"},
    {0x1303, "Video Source"},
    {0x1304, "Video Sink"},
    {0x1305, "Video Distribution"},
    /* 0x1306 to 0x13ff undefined */
    {0x1400, "HDP"},
    {0x1401, "HDP Source"},
    {0x1402, "HDP Sink"},
    /* 0x1403 to 0x17ff undefined */
    {0x1800, "Generic Access Profile"},
    {0x1801, "Generic Attribute Profile"},
    {0x1802, "Immediate Alert"},
    {0x1803, "Link Loss"},
    {0x1804, "Tx Power"},
    {0x1805, "Current Time Service"},
    {0x1806, "Reference Time Update Service"},
    {0x1807, "Next DST Change Service"},
    {0x1808, "Glucose"},
    {0x1809, "Health Thermometer"},
    {0x180a, "Device Information"},
    /* 0x180b and 0x180c undefined */
    {0x180d, "Heart Rate"},
    {0x180e, "Phone Alert Status Service"},
    {0x180f, "Battery Service"},
    {0x1810, "Blood Pressure"},
    {0x1811, "Alert Notification Service"},
    {0x1812, "Human Interface Device"},
    {0x1813, "Scan Parameters"},
    {0x1814, "Running Speed and Cadence"},
    {0x1815, "Automation IO"},
    {0x1816, "Cycling Speed and Cadence"},
    /* 0x1817 undefined */
    {0x1818, "Cycling Power"},
    {0x1819, "Location and Navigation"},
    {0x181a, "Environmental Sensing"},
    {0x181b, "Body Composition"},
    {0x181c, "User Data"},
    {0x181d, "Weight Scale"},
    {0x181e, "Bond Management"},
    {0x181f, "Continuous Glucose Monitoring"},
    {0x1820, "Internet Protocol Support"},
    {0x1821, "Indoor Positioning"},
    {0x1822, "Pulse Oximeter"},
    {0x1823, "HTTP Proxy"},
    {0x1824, "Transport Discovery"},
    {0x1825, "Object Transfer"},
    {0x1826, "Fitness Machine"},
    {0x1827, "Mesh Provisioning"},
    {0x1828, "Mesh Proxy"},
    /* 0x1829 to 0x27ff undefined */
    {0x2800, "Primary Service"},
    {0x2801, "Secondary Service"},
    {0x2802, "Include"},
    {0x2803, "Characteristic"},
    /* 0x2804 to 0x28ff undefined */
    {0x2900, "Characteristic Extended Properties"},
    {0x2901, "Characteristic User Description"},
    {0x2902, "Client Characteristic Configuration"},
    {0x2903, "Server Characteristic Configuration"},
    {0x2904, "Characteristic Format"},
    {0x2905, "Characteristic Aggregate Formate"},
    {0x2906, "Valid Range"},
    {0x2907, "External Report Reference"},
    {0x2908, "Report Reference"},
    {0x2909, "Number of Digitals"},
    {0x290a, "Value Trigger Setting"},
    {0x290b, "Environmental Sensing Configuration"},
    {0x290c, "Environmental Sensing Measurement"},
    {0x290d, "Environmental Sensing Trigger Setting"},
    {0x290e, "Time Trigger Setting"},
    /* 0x290f to 0x29ff undefined */
    {0x2a00, "Device Name"},
    {0x2a01, "Appearance"},
    {0x2a02, "Peripheral Privacy Flag"},
    {0x2a03, "Reconnection Address"},
    {0x2a04, "Peripheral Preferred Connection Parameters"},
    {0x2a05, "Service Changed"},
    {0x2a06, "Alert Level"},
    {0x2a07, "Tx Power Level"},
    {0x2a08, "Date Time"},
    {0x2a09, "Day of Week"},
    {0x2a0a, "Day Date Time"},
    /* 0x2a0b undefined */
    {0x2a0c, "Exact Time 256"},
    {0x2a0d, "DST Offset"},
    {0x2a0e, "Time Zone"},
    {0x2a0f, "Local Time Information"},
    /* 0x2a10 undefined */
    {0x2a11, "Time with DST"},
    {0x2a12, "Time Accuracy"},
    {0x2a13, "Time Source"},
    {0x2a14, "Reference Time Information"},
    /* 0x2a15 undefined */
    {0x2a16, "Time Update Control Point"},
    {0x2a17, "Time Update State"},
    {0x2a18, "Glucose Measurement"},
    {0x2a19, "Battery Level"},
    /* 0x2a1a and 0x2a1b undefined */
    {0x2a1c, "Temperature Measurement"},
    {0x2a1d, "Temperature Type"},
    {0x2a1e, "Intermediate Temperature"},
    /* 0x2a1f and 0x2a20 undefined */
    {0x2a21, "Measurement Interval"},
    {0x2a22, "Boot Keyboard Input Report"},
    {0x2a23, "System ID"},
    {0x2a24, "Model Number String"},
    {0x2a25, "Serial Number String"},
    {0x2a26, "Firmware Revision String"},
    {0x2a27, "Hardware Revision String"},
    {0x2a28, "Software Revision String"},
    {0x2a29, "Manufacturer Name String"},
    {0x2a2a, "IEEE 11073-20601 Regulatory Cert. Data List"},
    {0x2a2b, "Current Time"},
    {0x2a2c, "Magnetic Declination"},
    /* 0x2a2d to 0x2a30 undefined */
    {0x2a31, "Scan Refresh"},
    {0x2a32, "Boot Keyboard Output Report"},
    {0x2a33, "Boot Mouse Input Report"},
    {0x2a34, "Glucose Measurement Context"},
    {0x2a35, "Blood Pressure Measurement"},
    {0x2a36, "Intermediate Cuff Pressure"},
    {0x2a37, "Heart Rate Measurement"},
    {0x2a38, "Body Sensor Location"},
    {0x2a39, "Heart Rate Control Point"},
    /* 0x2a3a to 0x2a3e undefined */
    {0x2a3f, "Alert Status"},
    {0x2a40, "Ringer Control Point"},
    {0x2a41, "Ringer Setting"},
    {0x2a42, "Alert Category ID Bit Mask"},
    {0x2a43, "Alert Category ID"},
    {0x2a44, "Alert Notification Control Point"},
    {0x2a45, "Unread Alert Status"},
    {0x2a46, "New Alert"},
    {0x2a47, "Supported New Alert Category"},
    {0x2a48, "Supported Unread Alert Category"},
    {0x2a49, "Blood Pressure Feature"},
    {0x2a4a, "HID Information"},
    {0x2a4b, "Report Map"},
    {0x2a4c, "HID Control Point"},
    {0x2a4d, "Report"},
    {0x2a4e, "Protocol Mode"},
    {0x2a4f, "Scan Interval Window"},
    {0x2a50, "PnP ID"},
    {0x2a51, "Glucose Feature"},
    {0x2a52, "Record Access Control Point"},
    {0x2a53, "RSC Measurement"},
    {0x2a54, "RSC Feature"},
    {0x2a55, "SC Control Point"},
    {0x2a56, "Digital"},
    /* 0x2a57 undefined */
    {0x2a58, "Analog"},
    /* 0x2a59 undefined */
    {0x2a5a, "Aggregate"},
    {0x2a5b, "CSC Measurement"},
    {0x2a5c, "CSC Feature"},
    {0x2a5d, "Sensor Location"},
    /* 0x2a5e to 0x2a62 undefined */
    {0x2a63, "Cycling Power Measurement"},
    {0x2a64, "Cycling Power Vector"},
    {0x2a65, "Cycling Power Feature"},
    {0x2a66, "Cycling Power Control Point"},
    {0x2a67, "Location and Speed"},
    {0x2a68, "Navigation"},
    {0x2a69, "Position Quality"},
    {0x2a6a, "LN Feature"},
    {0x2a6b, "LN Control Point"},
    {0x2a6c, "Elevation"},
    {0x2a6d, "Pressure"},
    {0x2a6e, "Temperature"},
    {0x2a6f, "Humidity"},
    {0x2a70, "True Wind Speed"},
    {0x2a71, "True Wind Direction"},
    {0x2a72, "Apparent Wind Speed"},
    {0x2a73, "Apparent Wind Direction"},
    {0x2a74, "Gust Factor"},
    {0x2a75, "Pollen Concentration"},
    {0x2a76, "UV Index"},
    {0x2a77, "Irradiance"},
    {0x2a78, "Rainfall"},
    {0x2a79, "Wind Chill"},
    {0x2a7a, "Heat Index"},
    {0x2a7b, "Dew Point"},
    {0x2a7c, "Trend"},
    {0x2a7d, "Descriptor Value Changed"},
    {0x2a7e, "Aerobic Heart Rate Lower Limit"},
    {0x2a7f, "Aerobic Threshold"},
    {0x2a80, "Age"},
    {0x2a81, "Anaerobic Heart Rate Lower Limit"},
    {0x2a82, "Anaerobic Heart Rate Upper Limit"},
    {0x2a83, "Anaerobic Threshold"},
    {0x2a84, "Aerobic Heart Rate Upper Limit"},
    {0x2a85, "Date of Birth"},
    {0x2a86, "Date of Threshold Assessment"},
    {0x2a87, "Email Address"},
    {0x2a88, "Fat Burn Heart Rate Lower Limit"},
    {0x2a89, "Fat Burn Heart Rate Upper Limit"},
    {0x2a8a, "First Name"},
    {0x2a8b, "Five Zone Heart Rate Limits"},
    {0x2a8c, "Gender"},
    {0x2a8d, "Heart Rate Max"},
    {0x2a8e, "Height"},
    {0x2a8f, "Hip Circumference"},
    {0x2a90, "Last Name"},
    {0x2a91, "Maximum Recommended Heart Rate"},
    {0x2a92, "Resting Heart Rate"},
    {0x2a93, "Sport Type for Aerobic/Anaerobic Thresholds"},
    {0x2a94, "Three Zone Heart Rate Limits"},
    {0x2a95, "Two Zone Heart Rate Limit"},
    {0x2a96, "VO2 Max"},
    {0x2a97, "Waist Circumference"},
    {0x2a98, "Weight"},
    {0x2a99, "Database Change Increment"},
    {0x2a9a, "User Index"},
    {0x2a9b, "Body Composition Feature"},
    {0x2a9c, "Body Composition Measurement"},
    {0x2a9d, "Weight Measurement"},
    {0x2a9e, "Weight Scale Feature"},
    {0x2a9f, "User Control Point"},
    {0x2aa0, "Magnetic Flux Density - 2D"},
    {0x2aa1, "Magnetic Flux Density - 3D"},
    {0x2aa2, "Language"},
    {0x2aa3, "Barometric Pressure Trend"},
    {0x2aa4, "Bond Management Control Point"},
    {0x2aa5, "Bond Management Feature"},
    {0x2aa6, "Central Address Resolution"},
    {0x2aa7, "CGM Measurement"},
    {0x2aa8, "CGM Feature"},
    {0x2aa9, "CGM Status"},
    {0x2aaa, "CGM Session Start Time"},
    {0x2aab, "CGM Session Run Time"},
    {0x2aac, "CGM Specific Ops Control Point"},
    {0x2aad, "Indoor Positioning Configuration"},
    {0x2aae, "Latitude"},
    {0x2aaf, "Longitude"},
    {0x2ab0, "Local North Coordinate"},
    {0x2ab1, "Local East Coordinate"},
    {0x2ab2, "Floor Number"},
    {0x2ab3, "Altitude"},
    {0x2ab4, "Uncertainty"},
    {0x2ab5, "Location Name"},
    {0x2ab6, "URI"},
    {0x2ab7, "HTTP Headers"},
    {0x2ab8, "HTTP Status Code"},
    {0x2ab9, "HTTP Entity Body"},
    {0x2aba, "HTTP Control Point"},
    {0x2abb, "HTTPS Security"},
    {0x2abc, "TDS Control Point"},
    {0x2abd, "OTS Feature"},
    {0x2abe, "Object Name"},
    {0x2abf, "Object Type"},
    {0x2ac0, "Object Size"},
    {0x2ac1, "Object First-Created"},
    {0x2ac2, "Object Last-Modified"},
    {0x2ac3, "Object ID"},
    {0x2ac4, "Object Properties"},
    {0x2ac5, "Object Action Control Point"},
    {0x2ac6, "Object List Control Point"},
    {0x2ac7, "Object List Filter"},
    {0x2ac8, "Object Changed"},
    {0x2ac9, "Resolvable Private Address Only"},
    /* 0x2aca and 0x2acb undefined */
    {0x2acc, "Fitness Machine Feature"},
    {0x2acd, "Treadmill Data"},
    {0x2ace, "Cross Trainer Data"},
    {0x2acf, "Step Climber Data"},
    {0x2ad0, "Stair Climber Data"},
    {0x2ad1, "Rower Data"},
    {0x2ad2, "Indoor Bike Data"},
    {0x2ad3, "Training Status"},
    {0x2ad4, "Supported Speed Range"},
    {0x2ad5, "Supported Inclination Range"},
    {0x2ad6, "Supported Resistance Level Range"},
    {0x2ad7, "Supported Heart Rate Range"},
    {0x2ad8, "Supported Power Range"},
    {0x2ad9, "Fitness Machine Control Point"},
    {0x2ada, "Fitness Machine Status"},
    {0x2adb, "Mesh Provisioning Data In"},
    {0x2adc, "Mesh Provisioning Data Out"},
    {0x2add, "Mesh Proxy Data In"},
    {0x2ade, "Mesh Proxy Data Out"},
    /* vendor defined */
    {0xfeff, "GN Netcom"},
    {0xfefe, "GN ReSound A/S"},
    {0xfefd, "Gimbal, Inc."},
    {0xfefc, "Gimbal, Inc."},
    {0xfefb, "Stollmann E+V GmbH"},
    {0xfefa, "PayPal, Inc."},
    {0xfef9, "PayPal, Inc."},
    {0xfef8, "Aplix Corporation"},
    {0xfef7, "Aplix Corporation"},
    {0xfef6, "Wicentric, Inc."},
    {0xfef5, "Dialog Semiconductor GmbH"},
    {0xfef4, "Google"},
    {0xfef3, "Google"},
    {0xfef2, "CSR"},
    {0xfef1, "CSR"},
    {0xfef0, "Intel"},
    {0xfeef, "Polar Electro Oy"},
    {0xfeee, "Polar Electro Oy"},
    {0xfeed, "Tile, Inc."},
    {0xfeec, "Tile, Inc."},
    {0xfeeb, "Swirl Networks, Inc."},
    {0xfeea, "Swirl Networks, Inc."},
    {0xfee9, "Quintic Corp."},
    {0xfee8, "Quintic Corp."},
    {0xfee7, "Tencent Holdings Limited"},
    {0xfee6, "Seed Labs, Inc."},
    {0xfee5, "Nordic Semiconductor ASA"},
    {0xfee4, "Nordic Semiconductor ASA"},
    {0xfee3, "Anki, Inc."},
    {0xfee2, "Anki, Inc."},
    {0xfee1, "Anhui Huami Information Technology Co."},
    {0xfee0, "Anhui Huami Information Technology Co."},
    {0xfedf, "Design SHIFT"},
    {0xfede, "Coin, Inc."},
    {0xfedd, "Jawbone"},
    {0xfedc, "Jawbone"},
    {0xfedb, "Perka, Inc."},
    {0xfeda, "ISSC Technologies Corporation"},
    {0xfed9, "Pebble Technology Corporation"},
    {0xfed8, "Google"},
    {0xfed7, "Broadcom Corporation"},
    {0xfed6, "Broadcom Corporation"},
    {0xfed5, "Plantronics Inc."},
    {0xfed4, "Apple, Inc."},
    {0xfed3, "Apple, Inc."},
    {0xfed2, "Apple, Inc."},
    {0xfed1, "Apple, Inc."},
    {0xfed0, "Apple, Inc."},
    {0xfecf, "Apple, Inc."},
    {0xfece, "Apple, Inc."},
    {0xfecd, "Apple, Inc."},
    {0xfecc, "Apple, Inc."},
    {0xfecb, "Apple, Inc."},
    {0xfeca, "Apple, Inc."},
    {0xfec9, "Apple, Inc."},
    {0xfec8, "Apple, Inc."},
    {0xfec7, "Apple, Inc."},
    {0xfec6, "Kocomojo, LLC"},
    {0xfec5, "Realtek Semiconductor Corp."},
    {0xfec4, "PLUS Location Systems"},
    {0xfec3, "360fly, Inc."},
    {0xfec2, "Blue Spark Technologies, Inc."},
    {0xfec1, "KDDI Corporation"},
    {0xfec0, "KDDI Corporation"},
    {0xfebf, "Nod, Inc."},
    {0xfebe, "Bose Corporation"},
    {0xfebd, "Clover Network, Inc."},
    {0xfebc, "Dexcom, Inc."},
    {0xfebb, "adafruit industries"},
    {0xfeba, "Tencent Holdings Limited"},
    {0xfeb9, "LG Electronics"},
    {0xfeb8, "Facebook, Inc."},
    {0xfeb7, "Facebook, Inc."},
    {0xfeb6, "Vencer Co, Ltd"},
    {0xfeb5, "WiSilica Inc."},
    {0xfeb4, "WiSilica Inc."},
    {0xfeb3, "Taobao"},
    {0xfeb2, "Microsoft Corporation"},
    {0xfeb1, "Electronics Tomorrow Limited"},
    {0xfeb0, "Nest Labs Inc."},
    {0xfeaf, "Nest Labs Inc."},
    {0xfeae, "Nokia Corporation"},
    {0xfead, "Nokia Corporation"},
    {0xfeac, "Nokia Corporation"},
    {0xfeab, "Nokia Corporation"},
    {0xfeaa, "Google"},
    {0xfea9, "Savant Systems LLC"},
    {0xfea8, "Savant Systems LLC"},
    {0xfea7, "UTC Fire and Security"},
    {0xfea6, "GoPro, Inc."},
    {0xfea5, "GoPro, Inc."},
    {0xfea4, "Paxton Access Ltd"},
    {0xfea3, "ITT Industries"},
    {0xfea2, "Intrepid Control Systems, Inc."},
    {0xfea1, "Intrepid Control Systems, Inc."},
    {0xfea0, "Google"},
    {0xfe9f, "Google"},
    {0xfe9e, "Dialog Semiconductor B.V."},
    {0xfe9d, "Mobiquity Networks Inc"},
    {0xfe9c, "GSI Laboratories, Inc."},
    {0xfe9b, "Samsara Networks, Inc"},
    {0xfe9a, "Estimote"},
    {0xfe99, "Currant, Inc."},
    {0xfe98, "Currant, Inc."},
    {0xfe97, "Tesla Motor Inc."},
    {0xfe96, "Tesla Motor Inc."},
    {0xfe95, "Xiaomi Inc."},
    {0xfe94, "OttoQ Inc."},
    {0xfe93, "OttoQ Inc."},
    {0xfe92, "Jarden Safety & Security"},
    {0xfe91, "Shanghai Imilab Technology Co.,Ltd"},
    {0xfe90, "JUMA"},
    {0xfe8f, "CSR"},
    {0xfe8e, "ARM Ltd"},
    {0xfe8d, "Interaxon Inc."},
    {0xfe8c, "TRON Forum"},
    {0xfe8b, "Apple, Inc."},
    {0xfe8a, "Apple, Inc."},
    {0xfe89, "B&O Play A/S"},
    {0xfe88, "SALTO SYSTEMS S.L."},
    {0xfe87, "Qingdao Yeelink Information Technology Co., Ltd. ( 青岛亿联客信息技术有限公司 )"},
    {0xfe86, "HUAWEI Technologies Co., Ltd. ( 华为技术有限公司 )"},
    {0xfe85, "RF Digital Corp"},
    {0xfe84, "RF Digital Corp"},
    {0xfe83, "Blue Bite"},
    {0xfe82, "Medtronic Inc."},
    {0xfe81, "Medtronic Inc."},
    {0xfe80, "Doppler Lab"},
    {0xfe7f, "Doppler Lab"},
    {0xfe7e, "Awear Solutions Ltd"},
    {0xfe7d, "Aterica Health Inc."},
    {0xfe7c, "Stollmann E+V GmbH"},
    {0xfe7b, "Orion Labs, Inc."},
    {0xfe7a, "Bragi GmbH"},
    {0xfe79, "Zebra Technologies"},
    {0xfe78, "Hewlett-Packard Company"},
    {0xfe77, "Hewlett-Packard Company"},
    {0xfe76, "TangoMe"},
    {0xfe75, "TangoMe"},
    {0xfe74, "unwire"},
    {0xfe73, "St. Jude Medical, Inc."},
    {0xfe72, "St. Jude Medical, Inc."},
    {0xfe71, "Plume Design Inc"},
    {0xfe70, "Beijing Jingdong Century Trading Co., Ltd."},
    {0xfe6f, "LINE Corporation"},
    {0xfe6e, "The University of Tokyo"},
    {0xfe6d, "The University of Tokyo"},
    {0xfe6c, "TASER International, Inc."},
    {0xfe6b, "TASER International, Inc."},
    {0xfe6a, "Kontakt Micro-Location Sp. z o.o."},
    {0xfe69, "Qualcomm Life Inc"},
    {0xfe68, "Qualcomm Life Inc"},
    {0xfe67, "Lab Sensor Solutions"},
    {0xfe66, "Intel Corporation"},
    {0xfe65, "CHIPOLO d.o.o."},
    {0xfe64, "Siemens AG"},
    {0xfe63, "Connected Yard, Inc."},
    {0xfe62, "Indagem Tech LLC"},
    {0xfe61, "Logitech International SA"},
    {0xfe60, "Lierda Science & Technology Group Co., Ltd."},
    {0xfe5F, "Eyefi, Inc."},
    {0xfe5E, "Plastc Corporation"},
    {0xfe5D, "Grundfos A/S"},
    {0xfe5C, "million hunters GmbH"},
    {0xfe5B, "GT-tronics HK Ltd"},
    {0xfe5A, "Chronologics Corporation"},
    {0xfe59, "Nordic Semiconductor ASA"},
    {0xfe58, "Nordic Semiconductor ASA"},
    {0xfe57, "Dotted Labs"},
    {0xfe56, "Google Inc."},
    {0xfe55, "Google Inc."},
    {0xfe54, "Motiv, Inc."},
    {0xfe53, "3M"},
    {0xfe52, "SetPoint Medical"},
    {0xfe51, "SRAM"},
    {0xfe50, "Google Inc."},
    {0xfe4F, "Molekule, Inc."},
    {0xfe4E, "NTT docomo"},
    {0xfe4D, "Casambi Technologies Oy"},
    {0xfe4C, "Volkswagen AG"},
    {0xfe4B, "Koninklijke Philips N.V."},
    {0xfe4A, "OMRON HEALTHCARE Co., Ltd."},
    {0xfe49, "SenionLab AB"},
    {0xfe48, "General Motors"},
    {0xfe47, "General Motors"},
    {0xfe46, "B&O Play A/S"},
    {0xfe45, "Snapchat Inc"},
    {0xfe44, "SK Telecom"},
    {0xfe43, "Andreas Stihl AG & Co. KG"},
    {0xfe42, "Nets A/S"},
    {0xfe41, "Inugo Systems Limited"},
    {0xfe40, "Inugo Systems Limited"},
    {0xfe3F, "Friday Labs Limited"},
    {0xfe3E, "BD Medical"},
    {0xfe3D, "BD Medical"},
    {0xfe3C, "Alibaba"},
    {0xfe3B, "Dolby Laboratories"},
    {0xfe3A, "TTS Tooltechnic Systems AG & Co. KG"},
    {0xfe39, "TTS Tooltechnic Systems AG & Co. KG"},
    {0xfe38, "Spaceek LTD"},
    {0xfe37, "Spaceek LTD"},
    {0xfe36, "HUAWEI Technologies Co., Ltd"},
    {0xfe35, "HUAWEI Technologies Co., Ltd"},
    {0xfe34, "SmallLoop LLC"},
    {0xfe33, "CHIPOLO d.o.o."},
    {0xfe32, "Pro-Mark, Inc."},
    {0xfe31, "Volkswagen AG"},
    {0xfe30, "Volkswagen AG"},
    {0xfe2F, "CRESCO Wireless, Inc"},
    {0xfe2E, "ERi,Inc."},
    {0xfe2D, "SMART INNOVATION Co.,Ltd"},
    {0xfe2C, "Google Inc."},
    {0xfe2B, "ITT Industries"},
    {0xfe2A, "DaisyWorks, Inc."},
    {0xfe29, "Gibson Innovations"},
    {0xfe28, "Ayla Network"},
    {0xfe27, "Google Inc."},
    {0xfe26, "Google Inc."},
    {0xfe25, "Apple, Inc."},
    {0xfe24, "August Home Inc"},
    {0xfe23, "Zoll Medical Corporation"},
    {0xfe22, "Zoll Medical Corporation"},
    {0xfe21, "Bose Corporation"},
    {0xfe20, "Emerson"},
    {0xfe1F, "Garmin International, Inc."},
    {0xfe1E, "Smart Innovations Co., Ltd"},
    {0xfe1D, "Illuminati Instrument Corporation"},
    {0xfe1C, "NetMedia, Inc."},
    /* SDO defined */
    {0xfffc, "AirFuel Alliance"},
    {0xfffe, "Alliance for Wireless Power (A4WP)"},
    {0xfffd, "Fast IDentity Online Alliance (FIDO)"},
    {}};

GDBusClientAppData btClient;

static const struct {
    const char *uuid;
    const char *str;
} uuid128_table[] = {
    {"a3c87500-8ed3-4bdf-8a39-a01bebede295",
     "Eddystone Configuration Service"},
    {"a3c87501-8ed3-4bdf-8a39-a01bebede295", "Capabilities"},
    {"a3c87502-8ed3-4bdf-8a39-a01bebede295", "Active Slot"},
    {"a3c87503-8ed3-4bdf-8a39-a01bebede295",
     "Advertising Interval"},
    {"a3c87504-8ed3-4bdf-8a39-a01bebede295", "Radio Tx Power"},
    {"a3c87505-8ed3-4bdf-8a39-a01bebede295",
     "(Advanced) Advertised Tx Power"},
    {"a3c87506-8ed3-4bdf-8a39-a01bebede295", "Lock State"},
    {"a3c87507-8ed3-4bdf-8a39-a01bebede295", "Unlock"},
    {"a3c87508-8ed3-4bdf-8a39-a01bebede295", "Public ECDH Key"},
    {"a3c87509-8ed3-4bdf-8a39-a01bebede295", "EID Identity Key"},
    {"a3c8750a-8ed3-4bdf-8a39-a01bebede295", "ADV Slot Data"},
    {"a3c8750b-8ed3-4bdf-8a39-a01bebede295",
     "(Advanced) Factory reset"},
    {"a3c8750c-8ed3-4bdf-8a39-a01bebede295",
     "(Advanced) Remain Connectable"},
    /* BBC micro:bit Bluetooth Profiles */
    {"e95d0753-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Accelerometer Service"},
    {"e95dca4b-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Accelerometer Data"},
    {"e95dfb24-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Accelerometer Period"},
    {"e95df2d8-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Magnetometer Service"},
    {"e95dfb11-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Magnetometer Data"},
    {"e95d386c-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Magnetometer Period"},
    {"e95d9715-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Magnetometer Bearing"},
    {"e95d9882-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Button Service"},
    {"e95dda90-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Button A State"},
    {"e95dda91-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Button B State"},
    {"e95d127b-251d-470a-a062-fa1922dfa9a8",
     "MicroBit IO PIN Service"},
    {"e95d8d00-251d-470a-a062-fa1922dfa9a8", "MicroBit PIN Data"},
    {"e95d5899-251d-470a-a062-fa1922dfa9a8",
     "MicroBit PIN AD Configuration"},
    {"e95dd822-251d-470a-a062-fa1922dfa9a8", "MicroBit PWM Control"},
    {"e95dd91d-251d-470a-a062-fa1922dfa9a8", "MicroBit LED Service"},
    {"e95d7b77-251d-470a-a062-fa1922dfa9a8", "MicroBit LED Matrix state"},
    {"e95d93ee-251d-470a-a062-fa1922dfa9a8", "MicroBit LED Text"},
    {"e95d0d2d-251d-470a-a062-fa1922dfa9a8", "MicroBit Scrolling Delay"},
    {"e95d93af-251d-470a-a062-fa1922dfa9a8", "MicroBit Event Service"},
    {"e95db84c-251d-470a-a062-fa1922dfa9a8", "MicroBit Requirements"},
    {"e95d9775-251d-470a-a062-fa1922dfa9a8", "MicroBit Event Data"},
    {"e95d23c4-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Client Requirements"},
    {"e95d5404-251d-470a-a062-fa1922dfa9a8", "MicroBit Client Events"},
    {"e95d93b0-251d-470a-a062-fa1922dfa9a8",
     "MicroBit DFU Control Service"},
    {"e95d93b1-251d-470a-a062-fa1922dfa9a8", "MicroBit DFU Control"},
    {"e95d6100-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Temperature Service"},
    {"e95d1b25-251d-470a-a062-fa1922dfa9a8",
     "MicroBit Temperature Period"},
    /* Nordic UART Port Emulation */
    {"6e400001-b5a3-f393-e0a9-e50e24dcca9e", "Nordic UART Service"},
    {"6e400002-b5a3-f393-e0a9-e50e24dcca9e", "Nordic UART TX"},
    {"6e400003-b5a3-f393-e0a9-e50e24dcca9e", "Nordic UART RX"},
    {}};

struct service_data {
    char *uuid;
    struct ad_data data;
};

struct manufacturer_data {
    uint16_t id;
    struct ad_data data;
};

struct data {
    uint8_t type;
    struct ad_data data;
};

static struct ad {
    bool registered;
    char *type;
    char *local_name;
    uint16_t local_appearance;
    uint16_t duration;
    uint16_t timeout;
    uint16_t discoverable_to;
    char **uuids;
    size_t uuids_len;
    struct service_data service;
    struct manufacturer_data manufacturer;
    struct data data;
    bool discoverable;
    bool tx_power;
    bool name;
    bool appearance;
} ad = {
    .local_appearance = UINT16_MAX,
};

// 以下为新增参数:
#define bt_shell_printf printf

static const char *agent_option;

#define COLOR_OFF "\x1B[0m"
#define COLOR_RED "\x1B[0;91m"
#define COLOR_GREEN "\x1B[0;92m"
#define COLOR_YELLOW "\x1B[0;93m"
#define COLOR_BLUE "\x1B[0;94m"
#define COLOR_BOLDGRAY "\x1B[1;30m"
#define COLOR_BOLDWHITE "\x1B[1;37m"
#define COLOR_HIGHLIGHT "\x1B[1;39m"

/* String display constants */
#define COLORED_NEW COLOR_GREEN "NEW" COLOR_OFF
#define COLORED_CHG COLOR_YELLOW "CHG" COLOR_OFF
#define COLORED_DEL COLOR_RED "DEL" COLOR_OFF

#define PROMPT_ON COLOR_BLUE "[bluetooth]" COLOR_OFF "# "
#define PROMPT_OFF "Waiting to connect to bluetoothd..."

static GDBusProxy *agent_manager;
static char *auto_register_agent = NULL;

struct adapter {
    GDBusProxy *proxy;
    GDBusProxy *ad_proxy;
    GList *devices;
};

static struct adapter *default_ctrl;
static GDBusProxy *default_dev;
static GDBusProxy *default_attr;
static GList *ctrl_list;

// 以下为新增参数：来源于agent.c
#define AGENT_PATH "/org/bluez/agent"
#define AGENT_INTERFACE "org.bluez.Agent1"

#define AGENT_PROMPT COLOR_RED "[agent]" COLOR_OFF " "

static gboolean agent_registered = FALSE;
static const char *agent_capability = NULL;
static DBusMessage *agent_pending_message = NULL;

#ifndef DBUS_INTERFACE_OBJECT_MANAGER
#define DBUS_INTERFACE_OBJECT_MANAGER DBUS_INTERFACE_DBUS ".ObjectManager"
#endif

// 以下参数来源于gatt.c

#define APP_PATH "/org/bluez/app"
#define PROFILE_INTERFACE "org.bluez.GattProfile1"
#define SERVICE_INTERFACE "org.bluez.GattService1"
#define CHRC_INTERFACE "org.bluez.GattCharacteristic1"
#define DESC_INTERFACE "org.bluez.GattDescriptor1"

// struct pipe_io {
// 	GDBusProxy *proxy;
// 	struct io *io;
// 	uint16_t mtu;
// };

// static struct pipe_io write_io;
// static struct pipe_io notify_io;

#define MAX_ATTR_VAL_LEN 512

struct desc {
    struct chrc *chrc;
    char *path;
    char *uuid;
    char **flags;
    int value_len;
    unsigned int max_val_len;
    uint8_t *value;
};

struct chrc {
    struct service *service;
    char *path;
    char *uuid;
    char **flags;
    bool notifying;
    GList *descs;
    int value_len;
    unsigned int max_val_len;
    uint8_t *value;
    uint16_t mtu;
    struct io *write_io;
    struct io *notify_io;
    bool authorization_req;
};

struct service {
    DBusConnection *conn;
    char *path;
    char *uuid;
    bool primary;
    GList *chrcs;
    GList *inc;
};

// static GList *local_services;
static GList *gatt_services;
static GList *characteristics;
static GList *descriptors;
static GList *managers;
// static GList *uuids;
// static DBusMessage *gatt_pending_message = NULL;

// 以下来源于io-glib.c
typedef bool (*io_callback_func_t)(struct io *io, void *user_data);
typedef void (*io_destroy_func_t)(void *data);

struct io_watch {
    struct io *io;
    guint id;
    io_callback_func_t callback;
    io_destroy_func_t destroy;
    void *user_data;
};

struct io {
    int ref_count;
    GIOChannel *channel;
    struct io_watch *read_watch;
    struct io_watch *write_watch;
    struct io_watch *disconnect_watch;
};

int io_get_fd(struct io *io) {
    if (!io)
        return -ENOTCONN;

    return g_io_channel_unix_get_fd(io->channel);
}

ssize_t io_send(struct io *io, const struct iovec *iov, int iovcnt) {
    int fd;
    ssize_t ret;

    if (!io || !io->channel)
        return -ENOTCONN;

    fd = io_get_fd(io);

    do {
        ret = writev(fd, iov, iovcnt);
    } while (ret < 0 && errno == EINTR);

    if (ret < 0)
        return -errno;

    return ret;
}

void bt_shell_noninteractive_quit(int status) {
    return;
}

static void agent_release(DBusConnection *conn) {
    agent_registered = FALSE;
    agent_capability = NULL;

    if (agent_pending_message) {
        dbus_message_unref(agent_pending_message);
        agent_pending_message = NULL;
    }

    // agent_release_prompt();

    g_dbus_unregister_interface(conn, AGENT_PATH, AGENT_INTERFACE);
}

static DBusMessage *release_agent(DBusConnection *conn,
                                  DBusMessage *msg, void *user_data) {
    bt_shell_printf("Agent released\n");

    agent_release(conn);

    return dbus_message_new_method_return(msg);
}

static DBusMessage *request_pincode(DBusConnection *conn,
                                    DBusMessage *msg, void *user_data) {
    const char *device;

    bt_shell_printf("Request PIN code\n");

    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device,
                          DBUS_TYPE_INVALID);

    // bt_shell_prompt_input("agent", "Enter PIN code:", pincode_response, conn);

    agent_pending_message = dbus_message_ref(msg);

    return NULL;
}

static DBusMessage *display_pincode(DBusConnection *conn,
                                    DBusMessage *msg, void *user_data) {
    const char *device;
    const char *pincode;

    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device,
                          DBUS_TYPE_STRING, &pincode, DBUS_TYPE_INVALID);

    bt_shell_printf(AGENT_PROMPT "PIN code: %s\n", pincode);

    return dbus_message_new_method_return(msg);
}

static DBusMessage *request_passkey(DBusConnection *conn,
                                    DBusMessage *msg, void *user_data) {
    const char *device;

    bt_shell_printf("Request passkey\n");

    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device,
                          DBUS_TYPE_INVALID);

    // bt_shell_prompt_input("agent", "Enter passkey (number in 0-999999):", passkey_response, conn);

    agent_pending_message = dbus_message_ref(msg);

    return NULL;
}

static DBusMessage *display_passkey(DBusConnection *conn,
                                    DBusMessage *msg, void *user_data) {
    const char *device;
    dbus_uint32_t passkey;
    dbus_uint16_t entered;
    char passkey_full[7];

    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device,
                          DBUS_TYPE_UINT32, &passkey, DBUS_TYPE_UINT16, &entered,
                          DBUS_TYPE_INVALID);

    snprintf(passkey_full, sizeof(passkey_full), "%.6u", passkey);
    passkey_full[6] = '\0';

    if (entered > strlen(passkey_full))
        entered = strlen(passkey_full);

    bt_shell_printf(AGENT_PROMPT "Passkey: " COLOR_BOLDGRAY "%.*s" COLOR_BOLDWHITE "%s\n" COLOR_OFF,
                    entered, passkey_full, passkey_full + entered);

    return dbus_message_new_method_return(msg);
}

static DBusMessage *request_confirmation(DBusConnection *conn,
                                         DBusMessage *msg, void *user_data) {
    const char *device;
    dbus_uint32_t passkey;
    char *str;

    bt_shell_printf("Request confirmation\n");

    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device,
                          DBUS_TYPE_UINT32, &passkey, DBUS_TYPE_INVALID);

    str = g_strdup_printf("Confirm passkey %06u (yes/no):", passkey);
    // bt_shell_prompt_input("agent", str, confirm_response, conn);
    g_free(str);

    agent_pending_message = dbus_message_ref(msg);

    return NULL;
}

static DBusMessage *request_authorization(DBusConnection *conn,
                                          DBusMessage *msg, void *user_data) {
    const char *device;

    bt_shell_printf("Request authorization\n");

    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device,
                          DBUS_TYPE_INVALID);

    // bt_shell_prompt_input("agent", "Accept pairing (yes/no):", confirm_response, conn);

    agent_pending_message = dbus_message_ref(msg);

    return NULL;
}

static DBusMessage *authorize_service(DBusConnection *conn,
                                      DBusMessage *msg, void *user_data) {
    const char *device, *uuid;
    char *str;

    bt_shell_printf("Authorize service\n");

    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device,
                          DBUS_TYPE_STRING, &uuid, DBUS_TYPE_INVALID);

    str = g_strdup_printf("Authorize service %s (yes/no):", uuid);
    // bt_shell_prompt_input("agent", str, confirm_response, conn);
    g_free(str);

    agent_pending_message = dbus_message_ref(msg);

    return NULL;
}

static DBusMessage *cancel_request(DBusConnection *conn,
                                   DBusMessage *msg, void *user_data) {
    bt_shell_printf("Request canceled\n");

    // agent_release_prompt();
    dbus_message_unref(agent_pending_message);
    agent_pending_message = NULL;

    return dbus_message_new_method_return(msg);
}

static const GDBusMethodTable methods[] = {
    {GDBUS_METHOD("Release", NULL, NULL, release_agent)},
    {GDBUS_ASYNC_METHOD("RequestPinCode",
                        GDBUS_ARGS({"device", "o"}),
                        GDBUS_ARGS({"pincode", "s"}), request_pincode)},
    {GDBUS_METHOD("DisplayPinCode",
                  GDBUS_ARGS({"device", "o"}, {"pincode", "s"}),
                  NULL, display_pincode)},
    {GDBUS_ASYNC_METHOD("RequestPasskey",
                        GDBUS_ARGS({"device", "o"}),
                        GDBUS_ARGS({"passkey", "u"}), request_passkey)},
    {GDBUS_METHOD("DisplayPasskey",
                  GDBUS_ARGS({"device", "o"}, {"passkey", "u"},
                             {"entered", "q"}),
                  NULL, display_passkey)},
    {GDBUS_ASYNC_METHOD("RequestConfirmation",
                        GDBUS_ARGS({"device", "o"}, {"passkey", "u"}),
                        NULL, request_confirmation)},
    {GDBUS_ASYNC_METHOD("RequestAuthorization",
                        GDBUS_ARGS({"device", "o"}),
                        NULL, request_authorization)},
    {GDBUS_ASYNC_METHOD("AuthorizeService",
                        GDBUS_ARGS({"device", "o"}, {"uuid", "s"}),
                        NULL, authorize_service)},
    {GDBUS_METHOD("Cancel", NULL, NULL, cancel_request)},
    {}};

static GMainLoop *main_loop;
static GSList *main_services;
static DBusConnection *dbus_conn;
static DBusConnection *session = NULL;

struct characteristic {
    char *service;
    char *uuid;
    char *path;
    uint8_t *value;
    int vlen;
    const char **props;
};

struct descriptor {
    struct characteristic *chr;
    char *uuid;
    char *path;
    uint8_t *value;
    int vlen;
    const char **props;
};

/*
 * Alert Level support Write Without Response only. Supported
 * properties are defined at doc/gatt-api.txt. See "Flags"
 * property of the GattCharacteristic1.
 */
// static const char *ias_alert_level_props[] = { "read","write","write-without-response","notify", NULL };
// static const char *desc_props[] = { "read", "write", NULL };

static gboolean desc_get_uuid(const GDBusPropertyTable *property,
                              DBusMessageIter *iter, void *user_data) {
    struct descriptor *desc = user_data;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_STRING, &desc->uuid);

    return TRUE;
}

static gboolean desc_get_characteristic(const GDBusPropertyTable *property,
                                        DBusMessageIter *iter, void *user_data) {
    struct descriptor *desc = user_data;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_OBJECT_PATH,
                                   &desc->chr->path);

    return TRUE;
}

static bool desc_read(struct descriptor *desc, DBusMessageIter *iter) {
    DBusMessageIter array;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_TYPE_BYTE_AS_STRING, &array);

    if (desc->vlen && desc->value)
        dbus_message_iter_append_fixed_array(&array, DBUS_TYPE_BYTE,
                                             &desc->value, desc->vlen);

    dbus_message_iter_close_container(iter, &array);

    return true;
}

static gboolean desc_get_value(const GDBusPropertyTable *property,
                               DBusMessageIter *iter, void *user_data) {
    struct descriptor *desc = user_data;

    printf("Descriptor(%s): Get(\"Value\")\n", desc->uuid);

    return desc_read(desc, iter);
}

static void desc_write(struct descriptor *desc, const uint8_t *value, int len) {
    g_free(desc->value);
    desc->value = g_memdup(value, len);
    desc->vlen = len;

    g_dbus_emit_property_changed(dbus_conn, desc->path,
                                 GATT_DESCRIPTOR_IFACE, "Value");
}

static int parse_value(DBusMessageIter *iter, const uint8_t **value, int *len) {
    DBusMessageIter array;

    if (dbus_message_iter_get_arg_type(iter) != DBUS_TYPE_ARRAY)
        return -EINVAL;

    dbus_message_iter_recurse(iter, &array);
    dbus_message_iter_get_fixed_array(&array, value, len);

    return 0;
}

static void desc_set_value(const GDBusPropertyTable *property,
                           DBusMessageIter *iter,
                           GDBusPendingPropertySet id, void *user_data) {
    struct descriptor *desc = user_data;
    const uint8_t *value;
    int len;

    printf("Descriptor(%s): Set(\"Value\", ...)\n", desc->uuid);

    if (parse_value(iter, &value, &len)) {
        printf("Invalid value for Set('Value'...)\n");
        g_dbus_pending_property_error(id,
                                      ERROR_INTERFACE ".InvalidArguments",
                                      "Invalid arguments in method call");
        return;
    }

    desc_write(desc, value, len);

    g_dbus_pending_property_success(id);
}

static gboolean desc_get_props(const GDBusPropertyTable *property,
                               DBusMessageIter *iter, void *data) {
    struct descriptor *desc = data;
    DBusMessageIter array;
    int i;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_TYPE_STRING_AS_STRING, &array);

    for (i = 0; desc->props[i]; i++)
        dbus_message_iter_append_basic(&array,
                                       DBUS_TYPE_STRING, &desc->props[i]);

    dbus_message_iter_close_container(iter, &array);

    return TRUE;
}

static const GDBusPropertyTable desc_properties[] = {
    {"UUID", "s", desc_get_uuid},
    {"Characteristic", "o", desc_get_characteristic},
    {"Value", "ay", desc_get_value, desc_set_value, NULL},
    {"Flags", "as", desc_get_props, NULL, NULL},
    {}};

static gboolean chr_get_uuid(const GDBusPropertyTable *property,
                             DBusMessageIter *iter, void *user_data) {
    struct characteristic *chr = user_data;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_STRING, &chr->uuid);

    return TRUE;
}

static gboolean chr_get_service(const GDBusPropertyTable *property,
                                DBusMessageIter *iter, void *user_data) {
    struct characteristic *chr = user_data;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_OBJECT_PATH,
                                   &chr->service);

    return TRUE;
}

static bool chr_read(struct characteristic *chr, DBusMessageIter *iter) {
    DBusMessageIter array;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_TYPE_BYTE_AS_STRING, &array);

    dbus_message_iter_append_fixed_array(&array, DBUS_TYPE_BYTE,
                                         &chr->value, chr->vlen);

    dbus_message_iter_close_container(iter, &array);

    return true;
}

static gboolean chr_get_value(const GDBusPropertyTable *property,
                              DBusMessageIter *iter, void *user_data) {
    struct characteristic *chr = user_data;

    // printf("\n---> %s:%d, Characteristic(%s): receive data:%s\n\n", __FUNCTION__, __LINE__, chr->uuid, chr->value);

    return chr_read(chr, iter);
}

static gboolean chr_get_props(const GDBusPropertyTable *property,
                              DBusMessageIter *iter, void *data) {
    struct characteristic *chr = data;
    DBusMessageIter array;
    int i;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_TYPE_STRING_AS_STRING, &array);

    for (i = 0; chr->props[i]; i++)
        dbus_message_iter_append_basic(&array,
                                       DBUS_TYPE_STRING, &chr->props[i]);

    dbus_message_iter_close_container(iter, &array);

    return TRUE;
}

static void chr_write(struct characteristic *chr, const uint8_t *value, int len) {
    g_free(chr->value);
    chr->value = g_memdup(value, len);
    chr->vlen = len;

    g_dbus_emit_property_changed(dbus_conn, chr->path, GATT_CHR_IFACE,
                                 "Value");
}

static void chr_set_value(const GDBusPropertyTable *property,
                          DBusMessageIter *iter,
                          GDBusPendingPropertySet id, void *user_data) {
    struct characteristic *chr = user_data;
    const uint8_t *value;
    int len;

    printf("---> %s:%d, Characteristic(%s): Set('Value', ...), %s\n", __FUNCTION__, __LINE__, chr->uuid, chr->value);

    if (!parse_value(iter, &value, &len)) {
        printf("Invalid value for Set('Value'...)\n");
        g_dbus_pending_property_error(id,
                                      ERROR_INTERFACE ".InvalidArguments",
                                      "Invalid arguments in method call");
        return;
    }

    chr_write(chr, value, len);

    g_dbus_pending_property_success(id);
}

static const GDBusPropertyTable chr_properties[] = {
    {"UUID", "s", chr_get_uuid},
    {"Service", "o", chr_get_service},
    {"Value", "ay", chr_get_value, chr_set_value, NULL},
    {"Flags", "as", chr_get_props, NULL, NULL},
    {}};

static gboolean service_get_primary(const GDBusPropertyTable *property,
                                    DBusMessageIter *iter, void *user_data) {
    dbus_bool_t primary = TRUE;

    printf("Get Primary: %s\n", primary ? "True" : "False");

    dbus_message_iter_append_basic(iter, DBUS_TYPE_BOOLEAN, &primary);

    return TRUE;
}

static gboolean service_get_uuid(const GDBusPropertyTable *property,
                                 DBusMessageIter *iter, void *user_data) {
    const char *uuid = user_data;

    printf("Get UUID: %s\n", uuid);

    dbus_message_iter_append_basic(iter, DBUS_TYPE_STRING, &uuid);

    return TRUE;
}

static gboolean service_get_includes(const GDBusPropertyTable *property,
                                     DBusMessageIter *iter, void *user_data) {
    const char *uuid = user_data;
    char service_path[100] = {
        0,
    };
    DBusMessageIter array;
    char *p = NULL;

    snprintf(service_path, 100, "/service3");
    printf("Get Includes: %s\n", uuid);

    p = service_path;

    printf("Includes path: %s\n", p);

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_TYPE_OBJECT_PATH_AS_STRING, &array);

    dbus_message_iter_append_basic(&array, DBUS_TYPE_OBJECT_PATH,
                                   &p);

    snprintf(service_path, 100, "/service2");
    p = service_path;
    printf("Get Includes: %s\n", p);

    dbus_message_iter_append_basic(&array, DBUS_TYPE_OBJECT_PATH,
                                   &p);
    dbus_message_iter_close_container(iter, &array);

    return TRUE;
}

static gboolean service_exist_includes(const GDBusPropertyTable *property,
                                       void *user_data) {
    const char *uuid = user_data;

    printf("Exist Includes: %s\n", uuid);
    if (strncmp(uuid, "00001802", 8) == 0)
        return TRUE;

    return FALSE;
}

static const GDBusPropertyTable service_properties[] = {
    {"Primary", "b", service_get_primary},
    {"UUID", "s", service_get_uuid},
    {"Includes", "ao", service_get_includes, NULL,
     service_exist_includes},
    {}};

static void chr_iface_destroy(gpointer user_data) {
    struct characteristic *chr = user_data;

    g_free(chr->uuid);
    g_free(chr->service);
    g_free(chr->value);
    g_free(chr->path);
    g_free(chr);
}

static void desc_iface_destroy(gpointer user_data) {
    struct descriptor *desc = user_data;

    g_free(desc->uuid);
    g_free(desc->value);
    g_free(desc->path);
    g_free(desc);
}

static int parse_options(DBusMessageIter *iter, const char **device) {
    DBusMessageIter dict;

    if (dbus_message_iter_get_arg_type(iter) != DBUS_TYPE_ARRAY)
        return -EINVAL;

    dbus_message_iter_recurse(iter, &dict);

    while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
        const char *key;
        DBusMessageIter value, entry;
        int var;

        dbus_message_iter_recurse(&dict, &entry);
        dbus_message_iter_get_basic(&entry, &key);

        dbus_message_iter_next(&entry);
        dbus_message_iter_recurse(&entry, &value);

        var = dbus_message_iter_get_arg_type(&value);
        if (strcasecmp(key, "device") == 0) {
            if (var != DBUS_TYPE_OBJECT_PATH)
                return -EINVAL;
            dbus_message_iter_get_basic(&value, device);
            printf("Device: %s\n", *device);
        }

        dbus_message_iter_next(&dict);
    }

    return 0;
}

static DBusMessage *chr_start_notify(DBusConnection *conn, DBusMessage *msg,
                                     void *user_data) {
    struct chrc *chrc = user_data;

    // if (!chrc->notifying)
    // 	return g_dbus_create_reply(msg, DBUS_TYPE_INVALID);

    chrc->notifying = true;
    printf("---> %s:%d, [" COLORED_CHG "] Attribute %s notifications enabled\n",
           __FUNCTION__, __LINE__, chrc->path);
    g_dbus_emit_property_changed(conn, chrc->path, CHRC_INTERFACE,
                                 "Notifying");

    // 应用层回调
    if (btClient.notifyPropertyCb) {
        btClient.notifyPropertyCb(NULL, (void *)&chrc->notifying);
    }

    return g_dbus_create_reply(msg, DBUS_TYPE_INVALID);
}

static DBusMessage *chr_stop_notify(DBusConnection *conn, DBusMessage *msg,
                                    void *user_data) {
    struct chrc *chrc = user_data;

    // if (chrc->notifying)
    // 	return g_dbus_create_reply(msg, DBUS_TYPE_INVALID);

    chrc->notifying = false;
    printf("---> %s:%d, [" COLORED_CHG "] Attribute %s notifications disabled\n",
           __FUNCTION__, __LINE__, chrc->path);
    g_dbus_emit_property_changed(conn, chrc->path, CHRC_INTERFACE,
                                 "Notifying");

    // 应用层回调
    if (btClient.notifyPropertyCb) {
        btClient.notifyPropertyCb(NULL, (void *)&chrc->notifying);
    }

    return g_dbus_create_reply(msg, DBUS_TYPE_INVALID);
}

typedef void (*util_debug_func_t)(const char *str, void *user_data);

void util_hexdump(const char dir, const unsigned char *buf, size_t len,
                  util_debug_func_t function, void *user_data) {
    static const char hexdigits[] = "0123456789abcdef";
    char str[68];
    size_t i;

    if (!function || !len)
        return;

    str[0] = dir;

    for (i = 0; i < len; i++) {
        str[((i % 16) * 3) + 1] = ' ';
        str[((i % 16) * 3) + 2] = hexdigits[buf[i] >> 4];
        str[((i % 16) * 3) + 3] = hexdigits[buf[i] & 0xf];
        str[(i % 16) + 51] = isprint(buf[i]) ? buf[i] : '.';

        if ((i + 1) % 16 == 0) {
            str[49] = ' ';
            str[50] = ' ';
            str[67] = '\0';
            function(str, user_data);
            str[0] = ' ';
        }
    }

    if (i % 16 > 0) {
        size_t j;
        for (j = (i % 16); j < 16; j++) {
            str[(j * 3) + 1] = ' ';
            str[(j * 3) + 2] = ' ';
            str[(j * 3) + 3] = ' ';
            str[j + 51] = ' ';
        }
        str[49] = ' ';
        str[50] = ' ';
        str[67] = '\0';
        function(str, user_data);
    }
}

static void print_string(const char *str, void *user_data) {
    bt_shell_printf("---> %s：%d, %s\n", __FUNCTION__, __LINE__, str);
}

void bt_shell_hexdump(const unsigned char *buf, size_t len) {
    util_hexdump(' ', buf, len, print_string, NULL);
}

static void read_reply(DBusMessage *message, void *user_data) {
    DBusError error;
    DBusMessageIter iter, array;
    uint8_t *value;
    int len;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        bt_shell_printf("Failed to read: %s\n", error.name);
        dbus_error_free(&error);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    dbus_message_iter_init(message, &iter);

    printf("%s:%d, type = %d, DBUS_TYPE_ARRAY = %d\n", __FUNCTION__, __LINE__, dbus_message_iter_get_arg_type(&iter), DBUS_TYPE_ARRAY);
    if (dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_ARRAY) {
        bt_shell_printf("Invalid response to read\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    dbus_message_iter_recurse(&iter, &array);
    dbus_message_iter_get_fixed_array(&array, &value, &len);

    if (len < 0) {
        bt_shell_printf("Unable to parse value\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_hexdump(value, len);

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static DBusMessage *chr_read_value(DBusConnection *conn, DBusMessage *msg,
                                   void *user_data) {
    struct characteristic *chr = user_data;
    DBusMessage *reply;
    DBusMessageIter iter;
    const char *device;

    if (!dbus_message_iter_init(msg, &iter))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    if (parse_options(&iter, &device))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    reply = dbus_message_new_method_return(msg);
    if (!reply)
        return g_dbus_create_error(msg, DBUS_ERROR_NO_MEMORY,
                                   "No Memory");

    dbus_message_iter_init_append(reply, &iter);

    chr_read(chr, &iter);

    // bt_shell_hexdump(chr->value, chr->vlen);

    printf("---> %s:%d, %s\n", __FUNCTION__, __LINE__, chr->value);

    return reply;
}

struct characteristic *g_chr = NULL;

void bluez_slave_send_data(const uint8_t *buf, int len) {
    if (g_chr == NULL) {
        printf("---> %s:%d: chr is NULL, it should call write method first of all in order to trigger!\n", __FUNCTION__, __LINE__);
        return;
    }

    if (len > MAX_ATTR_VAL_LEN) {
        printf("---> %s:%d: error: send data len: %d is larger than max_value: %d\n", __FUNCTION__, __LINE__, len, MAX_ATTR_VAL_LEN);
        return;
    }

    //printf("%s:%d, uuid: %s, value: %s\n", __FUNCTION__, __LINE__, g_chr->uuid, buf);
    // printf("send ----------------------\n");
    // for (int i = 0; i < len; i++) {
    //     printf("%02x ", buf[i]);
    // }
    // printf("\n ------------------------end\n");
    chr_write(g_chr, buf, len);
}

static DBusMessage *chr_write_value(DBusConnection *conn, DBusMessage *msg,
                                    void *user_data) {
    struct characteristic *chr = user_data;
    DBusMessageIter iter;
    const uint8_t *value;
    int len;
    const char *device;

    dbus_message_iter_init(msg, &iter);

    if (parse_value(&iter, &value, &len))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    if (parse_options(&iter, &device))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    //printf("---> %s:%d, uuid: %s, value: %s, len: %d\n", __FUNCTION__, __LINE__, chr->uuid, value, len);

    // 接收到远端数据：调用应用层回调函数
    if (btClient.recvCb) {
        // printf("recv-----------------------------\n");
        // for (int i = 0; i < len; i++) {
        //     printf("%02x ", value[i]);
        // }
        // printf("\n ---------------------------end\n");
        btClient.recvCb(value, len);
    }

    // 不需要在此处赋值了
    // if (strcmp(chr->uuid, LD_NET_CFG_NOTIFY_UUID) == 0)
    // {
    //     printf("---> match notify UUID, g_chr: %p\n", chr);
    //     g_chr = chr;
    // }

    return dbus_message_new_method_return(msg);
}

static const GDBusMethodTable chr_methods[] = {
    {GDBUS_ASYNC_METHOD("ReadValue", GDBUS_ARGS({"options", "a{sv}"}),
                        GDBUS_ARGS({"value", "ay"}),
                        chr_read_value)},
    {GDBUS_ASYNC_METHOD("WriteValue", GDBUS_ARGS({"value", "ay"}, {"options", "a{sv}"}),
                        NULL, chr_write_value)},
    {GDBUS_ASYNC_METHOD("StartNotify", NULL, NULL, chr_start_notify)},
    {GDBUS_METHOD("StopNotify", NULL, NULL, chr_stop_notify)},
    {}};

static DBusMessage *desc_read_value(DBusConnection *conn, DBusMessage *msg,
                                    void *user_data) {
    struct descriptor *desc = user_data;
    DBusMessage *reply;
    DBusMessageIter iter;
    const char *device;

    if (!dbus_message_iter_init(msg, &iter))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    if (parse_options(&iter, &device))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    reply = dbus_message_new_method_return(msg);
    if (!reply)
        return g_dbus_create_error(msg, DBUS_ERROR_NO_MEMORY,
                                   "No Memory");

    dbus_message_iter_init_append(reply, &iter);

    desc_read(desc, &iter);

    return reply;
}

static DBusMessage *desc_write_value(DBusConnection *conn, DBusMessage *msg,
                                     void *user_data) {
    struct descriptor *desc = user_data;
    DBusMessageIter iter;
    const char *device;
    const uint8_t *value;
    int len;

    if (!dbus_message_iter_init(msg, &iter))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    if (parse_value(&iter, &value, &len))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    if (parse_options(&iter, &device))
        return g_dbus_create_error(msg, DBUS_ERROR_INVALID_ARGS,
                                   "Invalid arguments");

    desc_write(desc, value, len);

    return dbus_message_new_method_return(msg);
}

static const GDBusMethodTable desc_methods[] = {
    {GDBUS_ASYNC_METHOD("ReadValue", GDBUS_ARGS({"options", "a{sv}"}),
                        GDBUS_ARGS({"value", "ay"}),
                        desc_read_value)},
    {GDBUS_ASYNC_METHOD("WriteValue", GDBUS_ARGS({"value", "ay"}, {"options", "a{sv}"}),
                        NULL, desc_write_value)},
    {}};

static gboolean register_characteristic(const char *chr_uuid,
                                        const uint8_t *value, int vlen,
                                        const char **props,
                                        const char *desc_uuid,
                                        const char **desc_props,
                                        const char *service_path) {
    struct characteristic *chr;
    struct descriptor *desc;
    static int id = 1;

    chr = g_new0(struct characteristic, 1);
    chr->uuid = g_strdup(chr_uuid);
    chr->value = g_memdup(value, vlen);
    chr->vlen = vlen;
    chr->props = props;
    chr->service = g_strdup(service_path);
    chr->path = g_strdup_printf("%s/characteristic%d", service_path, id++);

    if (!g_dbus_register_interface(dbus_conn, chr->path, GATT_CHR_IFACE,
                                   chr_methods, NULL, chr_properties,
                                   chr, chr_iface_destroy)) {
        printf("Couldn't register characteristic interface\n");
        chr_iface_destroy(chr);
        return FALSE;
    }

    // 在此处将通知（写）UUID的结构体赋值，方便后面从设备写数据的时候用到
    if (strcmp(chr->uuid, notify_uuid) == 0) {
        printf("---> %s:%d, copy LD_NET_CFG_NOTIFY_UUID chr to g_chr: %p\n", __FUNCTION__, __LINE__, chr);
        g_chr = chr;
    }

    if (!desc_uuid)
        return TRUE;

    desc = g_new0(struct descriptor, 1);
    desc->uuid = g_strdup(desc_uuid);
    desc->chr = chr;
    desc->props = desc_props;
    desc->path = g_strdup_printf("%s/descriptor%d", chr->path, id++);

    if (!g_dbus_register_interface(dbus_conn, desc->path,
                                   GATT_DESCRIPTOR_IFACE,
                                   desc_methods, NULL, desc_properties,
                                   desc, desc_iface_destroy)) {
        printf("Couldn't register descriptor interface\n");
        g_dbus_unregister_interface(dbus_conn, chr->path,
                                    GATT_CHR_IFACE);

        desc_iface_destroy(desc);
        return FALSE;
    }

    return TRUE;
}

static char *register_service(const char *uuid) {
    static int id = 1;
    char *path;

    path = g_strdup_printf("/service%d", id++);
    if (!g_dbus_register_interface(dbus_conn, path, GATT_SERVICE_IFACE,
                                   NULL, NULL, service_properties,
                                   g_strdup(uuid), g_free)) {
        printf("Couldn't register service interface\n");
        g_free(path);
        return NULL;
    }

    return path;
}

// static struct service *service_find(const char *pattern)
// {
// 	GList *l;

// 	printf("---> %s:%d\n", __FUNCTION__, __LINE__);
// 	for (l = local_services; l; l = g_list_next(l)) {
// 		struct service *service = l->data;
// 		/* match object path */
// 		if (!strcmp(service->path, pattern))
// 			return service;
// 		/* match UUID */
// 		if (!strcmp(service->uuid, pattern))
// 			return service;
// 	}
// 	return NULL;
// }

// static void create_services_one(void)
// {
// 	char *service_path;
// 	uint8_t level = 0;

// 	service_path = register_service(LD_NET_CFG_BLUEZ_SERVICE_UUID);
// 	if (!service_path)
// 		return;

// 	/* Add Alert Level Characteristic to Immediate Alert Service */
// 	if (!register_characteristic(LD_NET_CFG_NOTIFY_UUID,
// 						&level, sizeof(level),
// 						ld_chr_props,
// 						LD_NET_CFG_NOTIFY_RW_DESC_UUID,
// 						ld_desc_props,
// 						service_path)) {
// 		printf("Couldn't register Alert Level characteristic (IAS)\n");
// 		g_dbus_unregister_interface(dbus_conn, service_path,
// 							GATT_SERVICE_IFACE);
// 		g_free(service_path);
// 		return;
// 	}

// 	/* Add Alert Level Characteristic to Immediate Alert Service */
// 	if (!register_characteristic(LD_NET_CFG_WRITE_UUID,
// 						&level, sizeof(level),
// 						ld_chr_props,
// 						LD_NET_CFG_WRITE_RW_DESC_UUID,
// 						ld_desc_props,
// 						service_path)) {
// 		printf("Couldn't register Alert Level characteristic (IAS)\n");
// 		g_dbus_unregister_interface(dbus_conn, service_path,
// 							GATT_SERVICE_IFACE);
// 		g_free(service_path);
// 		return;
// 	}

// 	main_services = g_slist_prepend(main_services, service_path);
// 	printf("---> %s:%d, Registered service: %s\n",  __FUNCTION__, __LINE__, service_path);
// }

// static void create_services_two(void)
// {
// 	char *service_path;
// 	uint8_t level = 0;

// 	service_path = register_service(LD_UUID1);
// 	if (!service_path)
// 		return;

// 	if (!register_characteristic(LD_NET_CFG_WRITE_UUID,
// 						&level, sizeof(level),
// 						ias_alert_level_props,
// 						LD_NET_CFG_WRITE_RW_DESC_UUID,
// 						desc_props,
// 						service_path)) {
// 		printf("Couldn't register Alert Level characteristic (IAS)\n");
// 		g_dbus_unregister_interface(dbus_conn, service_path,
// 							GATT_SERVICE_IFACE);
// 		g_free(service_path);
// 		return;
// 	}
// 	main_services = g_slist_prepend(main_services, service_path);
// 	printf("Registered service: %s\n", service_path);
// }

// static void create_services_three(void)
// {
// 	char *service_path;
// 	uint8_t level = 0;

// 	service_path = register_service(IAS_UUID3);
// 	if (!service_path)
// 		return;

// 	if (!register_characteristic(ALERT_LEVEL_CHR_UUID1,
// 						&level, sizeof(level),
// 						ias_alert_level_props,
// 						READ_WRITE_DESCRIPTOR_UUID1,
// 						desc_props,
// 						service_path)) {
// 		printf("Couldn't register Alert Level characteristic (IAS)\n");
// 		g_dbus_unregister_interface(dbus_conn, service_path,
// 							GATT_SERVICE_IFACE);
// 		g_free(service_path);
// 		return;
// 	}

// 	services = g_slist_prepend(services, service_path);
// 	printf("Registered service: %s\n", service_path);
// }

void cmd_create_gatt_service(char *uuid, char *chr_uuid, char *desc_uuid, char *chr_uuid1, char *desc_uuid1) {
    char *service_path;
    uint8_t level = 0;

    service_path = register_service(uuid);
    if (!service_path)
        return;

    if (!register_characteristic(chr_uuid,
                                 &level, sizeof(level),
                                 ld_chr_notify_props,
                                 desc_uuid,
                                 ld_desc_notify_props,
                                 service_path)) {
        printf("---> Couldn't register characteristic: %s\n", chr_uuid);
        g_dbus_unregister_interface(dbus_conn, service_path,
                                    GATT_SERVICE_IFACE);
        g_free(service_path);
        return;
    }

    if (!register_characteristic(chr_uuid1,
                                 &level, sizeof(level),
                                 ld_chr_write_props,
                                 desc_uuid1,
                                 ld_desc_write_props,
                                 service_path)) {
        printf("---> Couldn't register characteristic: %s\n", chr_uuid1);
        g_dbus_unregister_interface(dbus_conn, service_path,
                                    GATT_SERVICE_IFACE);
        g_free(service_path);
        return;
    }

    main_services = g_slist_prepend(main_services, service_path);
    printf("---> %s:%d, Registered service: %s\n", __FUNCTION__, __LINE__, service_path);
}

static void register_app_reply(DBusMessage *reply, void *user_data) {
    DBusError derr;

    dbus_error_init(&derr);
    dbus_set_error_from_message(&derr, reply);

    if (dbus_error_is_set(&derr))
        printf("RegisterApplication: %s\n", derr.message);
    else
        printf("RegisterApplication: OK\n");

    dbus_error_free(&derr);
}

static void register_app_setup(DBusMessageIter *iter, void *user_data) {
    const char *path = "/";
    DBusMessageIter dict;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_OBJECT_PATH, &path);

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "{sv}", &dict);

    /* TODO: Add options dictionary */

    dbus_message_iter_close_container(iter, &dict);
}

static void register_app(GDBusProxy *proxy) {
    if (!g_dbus_proxy_method_call(proxy, "RegisterApplication",
                                  register_app_setup, register_app_reply,
                                  NULL, NULL)) {
        printf("Unable to call RegisterApplication\n");
        return;
    }
}

static gboolean signal_handler(GIOChannel *channel, GIOCondition cond,
                               gpointer user_data) {
    static bool __terminated = false;
    struct signalfd_siginfo si;
    ssize_t result;
    int fd;

    if (cond & (G_IO_NVAL | G_IO_ERR | G_IO_HUP))
        return FALSE;

    fd = g_io_channel_unix_get_fd(channel);

    result = read(fd, &si, sizeof(si));
    if (result != sizeof(si))
        return FALSE;

    switch (si.ssi_signo) {
    case SIGINT:
    case SIGTERM:
        if (!__terminated) {
            printf("Terminating\n");
            g_main_loop_quit(main_loop);
        }

        __terminated = true;
        break;
    }

    return TRUE;
}

static guint setup_signalfd(void) {
    GIOChannel *channel;
    guint source;
    sigset_t mask;
    int fd;

    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);

    if (sigprocmask(SIG_BLOCK, &mask, NULL) < 0) {
        perror("Failed to set signal mask");
        return 0;
    }

    fd = signalfd(-1, &mask, 0);
    if (fd < 0) {
        perror("Failed to create signal descriptor");
        return 0;
    }

    channel = g_io_channel_unix_new(fd);

    g_io_channel_set_close_on_unref(channel, TRUE);
    g_io_channel_set_encoding(channel, NULL, NULL);
    g_io_channel_set_buffered(channel, FALSE);

    source = g_io_add_watch(channel,
                            G_IO_IN | G_IO_HUP | G_IO_ERR | G_IO_NVAL,
                            signal_handler, NULL);

    g_io_channel_unref(channel);

    return source;
}

static void start_discovery_reply(DBusMessage *message, void *user_data) {
    return;
    dbus_bool_t enable = GPOINTER_TO_UINT(user_data);
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        printf("---> Failed to %s discovery: %s\n",
               enable == TRUE ? "start" : "stop", error.name);
        dbus_error_free(&error);
        // return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    printf("---> Discovery %s successfully\n",
           enable == TRUE ? "started" : "stopped");

    // return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static void print_device(GDBusProxy *proxy, const char *description) {
    DBusMessageIter iter;
    const char *address, *name;

    if (g_dbus_proxy_get_property(proxy, "Address", &iter) == FALSE)
        return;

    dbus_message_iter_get_basic(&iter, &address);

    if (g_dbus_proxy_get_property(proxy, "Alias", &iter) == TRUE)
        dbus_message_iter_get_basic(&iter, &name);
    else
        name = "<unknown>";

    // 此处考虑将扫描到的蓝牙设备以JSON数据格式写到文件里：
    // name：MAC地址
    printf("---> %s:%d, %s%s%sDevice %s %s\n",
           __FUNCTION__, __LINE__,
           description ? "[" : "",
           description ?: "",
           description ? "] " : "",
           address, name);
}

static void set_default_device(GDBusProxy *proxy, const char *attribute) {
    char *desc = NULL;
    DBusMessageIter iter;
    const char *path;

    default_dev = proxy;

    if (proxy == NULL) {
        default_attr = NULL;
        goto done;
    }

    if (!g_dbus_proxy_get_property(proxy, "Alias", &iter)) {
        if (!g_dbus_proxy_get_property(proxy, "Address", &iter))
            goto done;
    }

    path = g_dbus_proxy_get_path(proxy);

    dbus_message_iter_get_basic(&iter, &desc);
    desc = g_strdup_printf(COLOR_BLUE "[%s%s%s]" COLOR_OFF "# ", desc,
                           attribute ? ":" : "",
                           attribute ? attribute + strlen(path) : "");

done:
    printf(desc ? desc : PROMPT_ON);

    g_free(desc);
}

static gboolean device_is_child(GDBusProxy *device, GDBusProxy *master) {
    DBusMessageIter iter;
    const char *adapter, *path;

    if (!master)
        return FALSE;

    if (g_dbus_proxy_get_property(device, "Adapter", &iter) == FALSE)
        return FALSE;

    dbus_message_iter_get_basic(&iter, &adapter);
    path = g_dbus_proxy_get_path(master);

    if (!strcmp(path, adapter))
        return TRUE;

    return FALSE;
}

static struct adapter *find_parent(GDBusProxy *device) {
    GList *list;

    for (list = g_list_first(ctrl_list); list; list = g_list_next(list)) {
        struct adapter *adapter = list->data;

        if (device_is_child(device, adapter->proxy) == TRUE)
            return adapter;
    }
    return NULL;
}

static void device_added(GDBusProxy *proxy) {
    DBusMessageIter iter;
    struct adapter *adapter = find_parent(proxy);

    if (!adapter) {
        /* TODO: Error */
        return;
    }

    adapter->devices = g_list_append(adapter->devices, proxy);
    print_device(proxy, COLORED_NEW);
    // bt_shell_set_env(g_dbus_proxy_get_path(proxy), proxy);

    if (default_dev)
        return;

    if (g_dbus_proxy_get_property(proxy, "Connected", &iter)) {
        dbus_bool_t connected = FALSE;

        dbus_message_iter_get_basic(&iter, &connected);

        if (connected) {
            set_default_device(proxy, NULL);
            // 应用层回调
            if (btClient.connectCb) {
                btClient.connectCb(NULL, (void *)&connected);
            }
        }
    }
}

static struct adapter *find_ctrl(GList *source, const char *path) {
    GList *list;

    for (list = g_list_first(source); list; list = g_list_next(list)) {
        struct adapter *adapter = list->data;

        if (!strcasecmp(g_dbus_proxy_get_path(adapter->proxy), path))
            return adapter;
    }

    return NULL;
}

static void print_adapter(GDBusProxy *proxy, const char *description) {
    DBusMessageIter iter;
    const char *address, *name;

    if (g_dbus_proxy_get_property(proxy, "Address", &iter) == FALSE)
        return;

    dbus_message_iter_get_basic(&iter, &address);

    if (g_dbus_proxy_get_property(proxy, "Alias", &iter) == TRUE)
        dbus_message_iter_get_basic(&iter, &name);
    else
        name = "<unknown>";

    printf("%s%s%sController %s %s %s\n",
           description ? "[" : "",
           description ?: "",
           description ? "] " : "",
           address, name,
           default_ctrl &&
                   default_ctrl->proxy == proxy
               ? "[default]"
               : "");
}

static struct adapter *adapter_new(GDBusProxy *proxy) {
    struct adapter *adapter = g_malloc0(sizeof(struct adapter));

    ctrl_list = g_list_append(ctrl_list, adapter);

    if (!default_ctrl)
        default_ctrl = adapter;

    return adapter;
}

static void adapter_added(GDBusProxy *proxy) {
    struct adapter *adapter;
    adapter = find_ctrl(ctrl_list, g_dbus_proxy_get_path(proxy));
    if (!adapter)
        adapter = adapter_new(proxy);

    adapter->proxy = proxy;

    print_adapter(proxy, COLORED_NEW);
    // bt_shell_set_env(g_dbus_proxy_get_path(proxy), proxy);
}

static void register_agent_setup(DBusMessageIter *iter, void *user_data) {
    const char *path = AGENT_PATH;
    const char *capability = agent_capability;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_OBJECT_PATH, &path);
    dbus_message_iter_append_basic(iter, DBUS_TYPE_STRING, &capability);
}

static void register_agent_reply(DBusMessage *message, void *user_data) {
    DBusConnection *conn = user_data;
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == FALSE) {
        agent_registered = TRUE;
        bt_shell_printf("Agent registered\n");
    } else {
        bt_shell_printf("Failed to register agent: %s\n", error.name);
        dbus_error_free(&error);

        if (g_dbus_unregister_interface(conn, AGENT_PATH,
                                        AGENT_INTERFACE) == FALSE)
            bt_shell_printf("Failed to unregister agent object\n");
    }
}

void agent_register(DBusConnection *conn, GDBusProxy *manager,
                    const char *capability)

{
    if (agent_registered == TRUE) {
        bt_shell_printf("Agent is already registered\n");
        return;
    }

    agent_capability = capability;

    if (g_dbus_register_interface(conn, AGENT_PATH,
                                  AGENT_INTERFACE, methods,
                                  NULL, NULL, NULL, NULL) == FALSE) {
        bt_shell_printf("Failed to register agent object\n");
        return;
    }

    if (g_dbus_proxy_method_call(manager, "RegisterAgent",
                                 register_agent_setup,
                                 register_agent_reply,
                                 conn, NULL) == FALSE) {
        bt_shell_printf("Failed to call register agent method\n");
        return;
    }

    agent_capability = NULL;
}

const char *bt_uuid16_to_str(uint16_t uuid) {
    int i;

    for (i = 0; uuid16_table[i].str; i++) {
        if (uuid16_table[i].uuid == uuid)
            return uuid16_table[i].str;
    }

    return "Unknown";
}

const char *bt_uuid32_to_str(uint32_t uuid) {
    if ((uuid & 0xffff0000) == 0x0000)
        return bt_uuid16_to_str(uuid & 0x0000ffff);

    return "Unknown";
}

const char *bt_uuidstr_to_str(const char *uuid) {
    uint32_t val;
    size_t len;
    int i;

    if (!uuid)
        return NULL;

    len = strlen(uuid);

    if (len < 36) {
        char *endptr = NULL;

        val = strtol(uuid, &endptr, 0);
        if (!endptr || *endptr != '\0')
            return NULL;

        if (val > UINT16_MAX)
            return bt_uuid32_to_str(val);

        return bt_uuid16_to_str(val);
    }

    if (len != 36)
        return NULL;

    for (i = 0; uuid128_table[i].str; i++) {
        if (strcasecmp(uuid128_table[i].uuid, uuid) == 0)
            return uuid128_table[i].str;
    }

    if (strncasecmp(uuid + 8, "-0000-1000-8000-00805f9b34fb", 28))
        return "Vendor specific";

    if (sscanf(uuid, "%08x-0000-1000-8000-00805f9b34fb", &val) != 1)
        return NULL;

    return bt_uuid32_to_str(val);
}

static void print_service(struct service *service, const char *description) {
    const char *text;

    text = bt_uuidstr_to_str(service->uuid);
    if (!text)
        bt_shell_printf("%s%s%s%s Service\n\t%s\n\t%s\n",
                        description ? "[" : "",
                        description ?: "",
                        description ? "] " : "",
                        service->primary ? "Primary" : "Secondary",
                        service->path, service->uuid);
    else
        bt_shell_printf("%s%s%s%s Service\n\t%s\n\t%s\n\t%s\n",
                        description ? "[" : "",
                        description ?: "",
                        description ? "] " : "",
                        service->primary ? "Primary" : "Secondary",
                        service->path, service->uuid, text);
}

static void print_service_proxy(GDBusProxy *proxy, const char *description) {
    struct service service;
    DBusMessageIter iter;
    const char *uuid;
    dbus_bool_t primary;

    if (g_dbus_proxy_get_property(proxy, "UUID", &iter) == FALSE)
        return;

    dbus_message_iter_get_basic(&iter, &uuid);

    if (g_dbus_proxy_get_property(proxy, "Primary", &iter) == FALSE)
        return;

    dbus_message_iter_get_basic(&iter, &primary);

    service.path = (char *)g_dbus_proxy_get_path(proxy);
    service.uuid = (char *)uuid;
    service.primary = primary;

    print_service(&service, description);
}

void gatt_add_service(GDBusProxy *proxy) {
    gatt_services = g_list_append(gatt_services, proxy);

    print_service_proxy(proxy, COLORED_NEW);
}

static gboolean service_is_child(GDBusProxy *service) {
    DBusMessageIter iter;
    const char *device;

    if (g_dbus_proxy_get_property(service, "Device", &iter) == FALSE)
        return FALSE;

    dbus_message_iter_get_basic(&iter, &device);

    if (!default_ctrl)
        return FALSE;

    return g_dbus_proxy_lookup(default_ctrl->devices, NULL, device,
                               "org.bluez.Device1") != NULL;
}

static void print_chrc(struct chrc *chrc, const char *description) {
    const char *text;

    text = bt_uuidstr_to_str(chrc->uuid);
    if (!text)
        bt_shell_printf("%s%s%sCharacteristic\n\t%s\n\t%s\n",
                        description ? "[" : "",
                        description ?: "",
                        description ? "] " : "",
                        chrc->path, chrc->uuid);
    else
        bt_shell_printf("%s%s%sCharacteristic\n\t%s\n\t%s\n\t%s\n",
                        description ? "[" : "",
                        description ?: "",
                        description ? "] " : "",
                        chrc->path, chrc->uuid, text);
}

static void print_characteristic(GDBusProxy *proxy, const char *description) {
    struct chrc chrc;
    DBusMessageIter iter;
    const char *uuid;

    if (g_dbus_proxy_get_property(proxy, "UUID", &iter) == FALSE)
        return;

    dbus_message_iter_get_basic(&iter, &uuid);

    chrc.path = (char *)g_dbus_proxy_get_path(proxy);
    chrc.uuid = (char *)uuid;

    print_chrc(&chrc, description);
}

static gboolean chrc_is_child(GDBusProxy *characteristic) {
    DBusMessageIter iter;
    const char *service;

    if (!g_dbus_proxy_get_property(characteristic, "Service", &iter))
        return FALSE;

    dbus_message_iter_get_basic(&iter, &service);

    return g_dbus_proxy_lookup(gatt_services, NULL, service,
                               "org.bluez.GattService1") != NULL;
}

gboolean bluez_dbus_msg_recurse(DBusMessageIter *iter, DBusMessageIter *sub, int type, void *value) {
    dbus_message_iter_recurse(iter, sub);

    if (dbus_message_iter_get_arg_type(sub) != type)
        return FALSE;

    dbus_message_iter_get_basic(sub, value);
    dbus_message_iter_next(sub);

    return TRUE;
}
// Dive down into a property (dictionary type) looking for the UUID.
// If the UUID matches one we want, return TRUE.
static gboolean bluez_screen_uuid(DBusMessageIter *iter, const char *uuidWanted) {
    DBusMessageIter entry;

    if (dbus_message_iter_get_arg_type(iter) != DBUS_TYPE_ARRAY)
        return FALSE;

    dbus_message_iter_recurse(iter, &entry);

    // Dictionary is an array of entry/key/value structures.  Iterate
    // through the entries with 'entry'
    while (dbus_message_iter_get_arg_type(&entry) == DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter key, value;
        const char *name, *uuid;

        // Spelunk into this dictionary entry...
        if (bluez_dbus_msg_recurse(&entry, &key, DBUS_TYPE_STRING, &name) == FALSE)
            break;

        //        fprintf(stderr, "Key: %s\n", name);
        if (!strcmp("UUID", name) || !strcmp("UUIDs", name)) {
            // Value is variant type, recurse into it to extract the UUID string.
            if (dbus_message_iter_get_arg_type(&key) == DBUS_TYPE_VARIANT) {
                if (bluez_dbus_msg_recurse(&key, &value, DBUS_TYPE_STRING, &uuid) == TRUE) {
                    if (uuid != NULL) {
                        //                        fprintf(stderr, "String: %s\n", uuid);
                        if (!strcmp(uuid, uuidWanted))
                            return TRUE;
                    }
                } else if (dbus_message_iter_get_arg_type(&value) == DBUS_TYPE_ARRAY) {
                    DBusMessageIter child;
                    if (bluez_dbus_msg_recurse(&value, &child, DBUS_TYPE_STRING, &uuid) == FALSE)
                        break;

                    for (;;) {
                        //                        fprintf(stderr, "String: %s\n", uuid);
                        if (!strcmp(uuid, uuidWanted))
                            return TRUE;

                        dbus_message_iter_next(&child);
                        if (dbus_message_iter_get_arg_type(&child) != DBUS_TYPE_STRING)
                            break;
                        dbus_message_iter_get_basic(&child, &uuid);
                    }
                }
            }
            break;
        }
        dbus_message_iter_next(&entry);
    }
    return FALSE;
}

void gatt_add_characteristic(GDBusProxy *proxy) {
    DBusMessageIter iter;

    if (!chrc_is_child(proxy))
        return;

    characteristics = g_list_append(characteristics, proxy);

    print_characteristic(proxy, COLORED_NEW);

    if (g_dbus_proxy_get_property(proxy, "UUID", &iter) == FALSE)
        return;

    printf("-------------------------------------------------------");
    DBusMessageIter *copy = &iter;
    if (TRUE == bluez_screen_uuid(&iter, LD_NET_CFG_NOTIFY_UUID)) {
        printf("---> %s:%d, find read uuid\n", __FUNCTION__, __LINE__);
        characteristicRd = proxy;
    } else if (TRUE == bluez_screen_uuid(copy, LD_NET_CFG_WRITE_UUID)) {
        printf("---> %s:%d, find write uuid\n", __FUNCTION__, __LINE__);
        characteristicWr = proxy;
    }
}

static void print_desc(struct desc *desc, const char *description) {
    const char *text;

    text = bt_uuidstr_to_str(desc->uuid);
    if (!text)
        bt_shell_printf("%s%s%sDescriptor\n\t%s\n\t%s\n",
                        description ? "[" : "",
                        description ?: "",
                        description ? "] " : "",
                        desc->path, desc->uuid);
    else
        bt_shell_printf("%s%s%sDescriptor\n\t%s\n\t%s\n\t%s\n",
                        description ? "[" : "",
                        description ?: "",
                        description ? "] " : "",
                        desc->path, desc->uuid, text);
}

static void print_descriptor(GDBusProxy *proxy, const char *description) {
    struct desc desc;
    DBusMessageIter iter;
    const char *uuid;

    if (g_dbus_proxy_get_property(proxy, "UUID", &iter) == FALSE)
        return;

    dbus_message_iter_get_basic(&iter, &uuid);

    desc.path = (char *)g_dbus_proxy_get_path(proxy);
    desc.uuid = (char *)uuid;

    print_desc(&desc, description);
}

static gboolean descriptor_is_child(GDBusProxy *characteristic) {
    GList *l;
    DBusMessageIter iter;
    const char *service, *path;

    if (!g_dbus_proxy_get_property(characteristic, "Characteristic", &iter))
        return FALSE;

    dbus_message_iter_get_basic(&iter, &service);

    for (l = characteristics; l; l = g_list_next(l)) {
        GDBusProxy *proxy = l->data;

        path = g_dbus_proxy_get_path(proxy);

        if (!strcmp(path, service))
            return TRUE;
    }

    return FALSE;
}

void gatt_add_descriptor(GDBusProxy *proxy) {
    if (!descriptor_is_child(proxy))
        return;

    descriptors = g_list_append(descriptors, proxy);

    print_descriptor(proxy, COLORED_NEW);
}

void gatt_add_manager(GDBusProxy *proxy) {
    managers = g_list_append(managers, proxy);
}

static void ad_manager_added(GDBusProxy *proxy) {
    struct adapter *adapter;
    adapter = find_ctrl(ctrl_list, g_dbus_proxy_get_path(proxy));
    if (!adapter)
        adapter = adapter_new(proxy);

    adapter->ad_proxy = proxy;
}

static void unregister_agent_setup(DBusMessageIter *iter, void *user_data) {
    const char *path = AGENT_PATH;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_OBJECT_PATH, &path);
}

static void unregister_agent_reply(DBusMessage *message, void *user_data) {
    DBusConnection *conn = user_data;
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == FALSE) {
        bt_shell_printf("Agent unregistered\n");
        agent_release(conn);
    } else {
        bt_shell_printf("Failed to unregister agent: %s\n", error.name);
        dbus_error_free(&error);
    }
}

void agent_unregister(DBusConnection *conn, GDBusProxy *manager) {
    if (agent_registered == FALSE) {
        bt_shell_printf("No agent is registered\n");
        return;
    }

    if (!manager) {
        bt_shell_printf("Agent unregistered\n");
        agent_release(conn);
        return;
    }

    if (g_dbus_proxy_method_call(manager, "UnregisterAgent",
                                 unregister_agent_setup,
                                 unregister_agent_reply,
                                 conn, NULL) == FALSE) {
        bt_shell_printf("Failed to call unregister agent method\n");
        return;
    }
}

static void device_removed(GDBusProxy *proxy) {
    struct adapter *adapter = find_parent(proxy);
    if (!adapter) {
        /* TODO: Error */
        return;
    }

    adapter->devices = g_list_remove(adapter->devices, proxy);

    print_device(proxy, COLORED_DEL);
    // bt_shell_set_env(g_dbus_proxy_get_path(proxy), NULL);

    if (default_dev == proxy)
        set_default_device(NULL, NULL);
}

static void adapter_removed(GDBusProxy *proxy) {
    GList *ll;

    for (ll = g_list_first(ctrl_list); ll; ll = g_list_next(ll)) {
        struct adapter *adapter = ll->data;

        if (adapter->proxy == proxy) {
            print_adapter(proxy, COLORED_DEL);
            // bt_shell_set_env(g_dbus_proxy_get_path(proxy), NULL);

            if (default_ctrl && default_ctrl->proxy == proxy) {
                default_ctrl = NULL;
                set_default_device(NULL, NULL);
            }

            ctrl_list = g_list_remove_link(ctrl_list, ll);
            g_list_free(adapter->devices);
            g_free(adapter);
            g_list_free(ll);
            return;
        }
    }
}

void gatt_remove_service(GDBusProxy *proxy) {
    GList *l;

    l = g_list_find(gatt_services, proxy);
    if (!l)
        return;

    gatt_services = g_list_delete_link(gatt_services, l);

    print_service_proxy(proxy, COLORED_DEL);
}

static void io_unref(struct io *io) {
    if (!io)
        return;

    if (__sync_sub_and_fetch(&io->ref_count, 1))
        return;

    g_free(io);
}

void io_destroy(struct io *io) {
    if (!io)
        return;

    if (io->read_watch) {
        g_source_remove(io->read_watch->id);
        io->read_watch = NULL;
    }

    if (io->write_watch) {
        g_source_remove(io->write_watch->id);
        io->write_watch = NULL;
    }

    if (io->disconnect_watch) {
        g_source_remove(io->disconnect_watch->id);
        io->disconnect_watch = NULL;
    }

    g_io_channel_unref(io->channel);
    io->channel = NULL;

    io_unref(io);
}

static void notify_io_destroy(void) {
    io_destroy(notify_io.io);
    memset(&notify_io, 0, sizeof(notify_io));
}

static void write_io_destroy(void) {
    io_destroy(write_io.io);
    memset(&write_io, 0, sizeof(write_io));
}

void gatt_remove_characteristic(GDBusProxy *proxy) {
    GList *l;

    l = g_list_find(characteristics, proxy);
    if (!l)
        return;

    characteristics = g_list_delete_link(characteristics, l);

    print_characteristic(proxy, COLORED_DEL);

    if (write_io.proxy == proxy)
        write_io_destroy();
    else if (notify_io.proxy == proxy)
        notify_io_destroy();
}

void gatt_remove_descriptor(GDBusProxy *proxy) {
    GList *l;

    l = g_list_find(descriptors, proxy);
    if (!l)
        return;

    descriptors = g_list_delete_link(descriptors, l);

    print_descriptor(proxy, COLORED_DEL);
}

void gatt_remove_manager(GDBusProxy *proxy) {
    managers = g_list_remove(managers, proxy);
}

static void ad_release(DBusConnection *conn) {
    ad.registered = false;

    g_dbus_unregister_interface(conn, AD_PATH, AD_IFACE);
}

static DBusMessage *release_advertising(DBusConnection *conn,
                                        DBusMessage *msg, void *user_data) {
    bt_shell_printf("Advertising released\n");

    ad_release(conn);

    return dbus_message_new_method_return(msg);
}

static const GDBusMethodTable ad_methods[] = {
    {GDBUS_METHOD("Release", NULL, NULL, release_advertising)},
    {}};

static gboolean get_type(const GDBusPropertyTable *property,
                         DBusMessageIter *iter, void *user_data) {
    const char *type = "peripheral";

    if (ad.type && strlen(ad.type) > 0)
        type = ad.type;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_STRING, &type);

    return TRUE;
}

static gboolean get_uuids(const GDBusPropertyTable *property,
                          DBusMessageIter *iter, void *user_data) {
    DBusMessageIter array;
    size_t i;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "as", &array);

    for (i = 0; i < ad.uuids_len; i++)
        dbus_message_iter_append_basic(&array, DBUS_TYPE_STRING,
                                       &ad.uuids[i]);

    dbus_message_iter_close_container(iter, &array);

    return TRUE;
}

static gboolean uuids_exists(const GDBusPropertyTable *property, void *data) {
    return ad.uuids_len != 0;
}

static gboolean get_service_data(const GDBusPropertyTable *property,
                                 DBusMessageIter *iter, void *user_data) {
    DBusMessageIter dict;
    struct ad_data *data = &ad.service.data;
    uint8_t *val = data->data;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "{sv}", &dict);

    g_dbus_dict_append_array(&dict, ad.service.uuid, DBUS_TYPE_BYTE, &val,
                             data->len);

    dbus_message_iter_close_container(iter, &dict);

    return TRUE;
}

static gboolean service_data_exists(const GDBusPropertyTable *property,
                                    void *data) {
    return ad.service.uuid != NULL;
}

static gboolean get_manufacturer_data(const GDBusPropertyTable *property,
                                      DBusMessageIter *iter, void *user_data) {
    DBusMessageIter dict;
    struct ad_data *data = &ad.manufacturer.data;
    uint8_t *val = data->data;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "{qv}", &dict);

    g_dbus_dict_append_basic_array(&dict, DBUS_TYPE_UINT16,
                                   &ad.manufacturer.id,
                                   DBUS_TYPE_BYTE, &val, data->len);

    dbus_message_iter_close_container(iter, &dict);

    return TRUE;
}

static gboolean manufacturer_data_exists(const GDBusPropertyTable *property,
                                         void *data) {
    return ad.manufacturer.id != 0;
}

static gboolean get_data(const GDBusPropertyTable *property,
                         DBusMessageIter *iter, void *user_data) {
    DBusMessageIter dict;
    struct ad_data *data = &ad.data.data;
    uint8_t *val = data->data;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "{yv}", &dict);

    g_dbus_dict_append_basic_array(&dict, DBUS_TYPE_BYTE, &ad.data.type,
                                   DBUS_TYPE_BYTE, &val, data->len);

    dbus_message_iter_close_container(iter, &dict);

    return TRUE;
}

static gboolean data_exists(const GDBusPropertyTable *property, void *data) {
    return ad.data.type != 0;
}

static gboolean get_discoverable(const GDBusPropertyTable *property,
                                 DBusMessageIter *iter, void *user_data) {
    dbus_message_iter_append_basic(iter, DBUS_TYPE_BOOLEAN,
                                   &ad.discoverable);

    return TRUE;
}

static gboolean discoverable_exists(const GDBusPropertyTable *property,
                                    void *data) {
    return ad.discoverable;
}

static gboolean get_discoverable_timeout(const GDBusPropertyTable *property,
                                         DBusMessageIter *iter, void *user_data) {
    dbus_message_iter_append_basic(iter, DBUS_TYPE_UINT16,
                                   &ad.discoverable_to);

    return TRUE;
}

static gboolean discoverable_timeout_exits(const GDBusPropertyTable *property,
                                           void *data) {
    return ad.discoverable_to;
}

static gboolean get_includes(const GDBusPropertyTable *property,
                             DBusMessageIter *iter, void *user_data) {
    DBusMessageIter array;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "as", &array);

    if (ad.tx_power) {
        const char *str = "tx-power";

        dbus_message_iter_append_basic(&array, DBUS_TYPE_STRING, &str);
    }

    if (ad.name) {
        const char *str = "local-name";

        dbus_message_iter_append_basic(&array, DBUS_TYPE_STRING, &str);
    }

    if (ad.appearance) {
        const char *str = "appearance";

        dbus_message_iter_append_basic(&array, DBUS_TYPE_STRING, &str);
    }

    dbus_message_iter_close_container(iter, &array);

    return TRUE;
}

static gboolean includes_exists(const GDBusPropertyTable *property, void *data) {
    return ad.tx_power || ad.name || ad.appearance;
}

static gboolean get_local_name(const GDBusPropertyTable *property,
                               DBusMessageIter *iter, void *user_data) {
    dbus_message_iter_append_basic(iter, DBUS_TYPE_STRING, &ad.local_name);

    return TRUE;
}

static gboolean local_name_exits(const GDBusPropertyTable *property, void *data) {
    return ad.local_name ? TRUE : FALSE;
}

static gboolean get_appearance(const GDBusPropertyTable *property,
                               DBusMessageIter *iter, void *user_data) {
    dbus_message_iter_append_basic(iter, DBUS_TYPE_UINT16,
                                   &ad.local_appearance);

    return TRUE;
}

static gboolean appearance_exits(const GDBusPropertyTable *property, void *data) {
    return ad.local_appearance != UINT16_MAX ? TRUE : FALSE;
}

static gboolean get_duration(const GDBusPropertyTable *property,
                             DBusMessageIter *iter, void *user_data) {
    dbus_message_iter_append_basic(iter, DBUS_TYPE_UINT16, &ad.duration);

    return TRUE;
}

static gboolean duration_exits(const GDBusPropertyTable *property, void *data) {
    return ad.duration;
}

static gboolean get_timeout(const GDBusPropertyTable *property,
                            DBusMessageIter *iter, void *user_data) {
    dbus_message_iter_append_basic(iter, DBUS_TYPE_UINT16, &ad.timeout);

    return TRUE;
}

static gboolean timeout_exits(const GDBusPropertyTable *property, void *data) {
    return ad.timeout;
}

static const GDBusPropertyTable ad_props[] = {
    {"Type", "s", get_type},
    {"ServiceUUIDs", "as", get_uuids, NULL, uuids_exists},
    {"ServiceData", "a{sv}", get_service_data, NULL, service_data_exists},
    {"ManufacturerData", "a{qv}", get_manufacturer_data, NULL,
     manufacturer_data_exists},
    {"Data", "a{yv}", get_data, NULL, data_exists},
    {"Discoverable", "b", get_discoverable, NULL, discoverable_exists},
    {"DiscoverableTimeout", "q", get_discoverable_timeout, NULL,
     discoverable_timeout_exits},
    {"Includes", "as", get_includes, NULL, includes_exists},
    {"LocalName", "s", get_local_name, NULL, local_name_exits},
    {"Appearance", "q", get_appearance, NULL, appearance_exits},
    {"Duration", "q", get_duration, NULL, duration_exits},
    {"Timeout", "q", get_timeout, NULL, timeout_exits},
    {}};

static const struct {
    uint16_t val;
    bool generic;
    const char *str;
} appearance_table[] = {
    {0, true, "Unknown"},
    {64, true, "Phone"},
    {128, true, "Computer"},
    {192, true, "Watch"},
    {193, false, "Sports Watch"},
    {256, true, "Clock"},
    {320, true, "Display"},
    {384, true, "Remote Control"},
    {448, true, "Eye-glasses"},
    {512, true, "Tag"},
    {576, true, "Keyring"},
    {640, true, "Media Player"},
    {704, true, "Barcode Scanner"},
    {768, true, "Thermometer"},
    {769, false, "Thermometer: Ear"},
    {832, true, "Heart Rate Sensor"},
    {833, false, "Heart Rate Belt"},
    {896, true, "Blood Pressure"},
    {897, false, "Blood Pressure: Arm"},
    {898, false, "Blood Pressure: Wrist"},
    {960, true, "Human Interface Device"},
    {961, false, "Keyboard"},
    {962, false, "Mouse"},
    {963, false, "Joystick"},
    {964, false, "Gamepad"},
    {965, false, "Digitizer Tablet"},
    {966, false, "Card Reader"},
    {967, false, "Digital Pen"},
    {968, false, "Barcode Scanner"},
    {1024, true, "Glucose Meter"},
    {1088, true, "Running Walking Sensor"},
    {1089, false, "Running Walking Sensor: In-Shoe"},
    {1090, false, "Running Walking Sensor: On-Shoe"},
    {1091, false, "Running Walking Sensor: On-Hip"},
    {1152, true, "Cycling"},
    {1153, false, "Cycling: Cycling Computer"},
    {1154, false, "Cycling: Speed Sensor"},
    {1155, false, "Cycling: Cadence Sensor"},
    {1156, false, "Cycling: Power Sensor"},
    {1157, false, "Cycling: Speed and Cadence Sensor"},
    {1216, true, "Undefined"},

    {3136, true, "Pulse Oximeter"},
    {3137, false, "Pulse Oximeter: Fingertip"},
    {3138, false, "Pulse Oximeter: Wrist Worn"},
    {3200, true, "Weight Scale"},
    {3264, true, "Undefined"},

    {5184, true, "Outdoor Sports Activity"},
    {5185, false, "Location Display Device"},
    {5186, false, "Location and Navigation Display Device"},
    {5187, false, "Location Pod"},
    {5188, false, "Location and Navigation Pod"},
    {5248, true, "Undefined"},
    {}};

const char *bt_appear_to_str(uint16_t appearance) {
    const char *str = NULL;
    int i, type = 0;

    for (i = 0; appearance_table[i].str; i++) {
        if (appearance_table[i].generic) {
            if (appearance < appearance_table[i].val)
                break;
            type = i;
        }

        if (appearance_table[i].val == appearance) {
            str = appearance_table[i].str;
            break;
        }
    }

    if (!str)
        str = appearance_table[type].str;

    return str;
}

static void print_uuid(const char *uuid) {
    const char *text;

    text = bt_uuidstr_to_str(uuid);
    if (text) {
        char str[26];
        unsigned int n;

        str[sizeof(str) - 1] = '\0';

        n = snprintf(str, sizeof(str), "%s", text);
        if (n > sizeof(str) - 1) {
            str[sizeof(str) - 2] = '.';
            str[sizeof(str) - 3] = '.';
            if (str[sizeof(str) - 4] == ' ')
                str[sizeof(str) - 4] = '.';

            n = sizeof(str) - 1;
        }

        bt_shell_printf("UUID: %s(%s)\n", str, uuid);
    } else
        bt_shell_printf("UUID: (%s)\n", uuid ? uuid : "");
}

static void print_ad_uuids(void) {
    char **uuid;

    for (uuid = ad.uuids; uuid && *uuid; uuid++)
        print_uuid(*uuid);
}

static void print_ad(void) {
    print_ad_uuids();

    if (ad.service.uuid) {
        print_uuid(ad.service.uuid);
        bt_shell_hexdump(ad.service.data.data, ad.service.data.len);
    }

    if (ad.manufacturer.data.len) {
        bt_shell_printf("Manufacturer: %u\n", ad.manufacturer.id);
        bt_shell_hexdump(ad.manufacturer.data.data,
                         ad.manufacturer.data.len);
    }

    if (ad.data.data.len) {
        bt_shell_printf("Data Type: 0x%02x\n", ad.data.type);
        bt_shell_hexdump(ad.data.data.data, ad.data.data.len);
    }

    bt_shell_printf("Tx Power: %s\n", ad.tx_power ? "on" : "off");

    if (ad.local_name)
        bt_shell_printf("LocalName: %s\n", ad.local_name);
    else
        bt_shell_printf("Name: %s\n", ad.name ? "on" : "off");

    if (ad.local_appearance != UINT16_MAX)
        bt_shell_printf("Appearance: %s (0x%04x)\n",
                        bt_appear_to_str(ad.local_appearance),
                        ad.local_appearance);
    else
        bt_shell_printf("Apperance: %s\n",
                        ad.appearance ? "on" : "off");

    bt_shell_printf("Discoverable: %s\n", ad.discoverable ? "on" : "off");

    if (ad.duration)
        bt_shell_printf("Duration: %u sec\n", ad.duration);

    if (ad.timeout)
        bt_shell_printf("Timeout: %u sec\n", ad.timeout);
}

static void unregister_setup(DBusMessageIter *iter, void *user_data) {
    const char *path = AD_PATH;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_OBJECT_PATH, &path);
}

static void unregister_reply(DBusMessage *message, void *user_data) {
    DBusConnection *conn = user_data;
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == FALSE) {
        ad.registered = false;
        bt_shell_printf("Advertising object unregistered\n");
        if (g_dbus_unregister_interface(conn, AD_PATH,
                                        AD_IFACE) == FALSE)
            bt_shell_printf("Failed to unregister advertising"
                            " object\n");
        return bt_shell_noninteractive_quit(EXIT_SUCCESS);
    } else {
        bt_shell_printf("Failed to unregister advertisement: %s\n",
                        error.name);
        dbus_error_free(&error);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }
}

static void register_setup(DBusMessageIter *iter, void *user_data) {
    DBusMessageIter dict;
    const char *path = AD_PATH;

    dbus_message_iter_append_basic(iter, DBUS_TYPE_OBJECT_PATH, &path);
    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_DICT_ENTRY_BEGIN_CHAR_AS_STRING
                                         DBUS_TYPE_STRING_AS_STRING
                                             DBUS_TYPE_VARIANT_AS_STRING
                                                 DBUS_DICT_ENTRY_END_CHAR_AS_STRING,
                                     &dict);
    dbus_message_iter_close_container(iter, &dict);
}

static void register_reply(DBusMessage *message, void *user_data) {
    DBusConnection *conn = user_data;
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == FALSE) {
        ad.registered = true;
        bt_shell_printf("Advertising object registered\n");
        print_ad();
        /* Leave advertise running even on noninteractive mode */
    } else {
        bt_shell_printf("Failed to register advertisement: %s\n", error.name);
        dbus_error_free(&error);

        if (g_dbus_unregister_interface(conn, AD_PATH,
                                        AD_IFACE) == FALSE)
            bt_shell_printf("Failed to unregister advertising object\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }
}

void ad_register(DBusConnection *conn, GDBusProxy *manager, const char *type) {
    if (ad.registered) {
        bt_shell_printf("Advertisement is already registered\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    g_free(ad.type);
    ad.type = g_strdup(type);

    if (g_dbus_register_interface(conn, AD_PATH, AD_IFACE, ad_methods,
                                  NULL, ad_props, NULL, NULL) == FALSE) {
        bt_shell_printf("Failed to register advertising object\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    if (g_dbus_proxy_method_call(manager, "RegisterAdvertisement",
                                 register_setup, register_reply,
                                 conn, NULL) == FALSE) {
        bt_shell_printf("Failed to register advertising\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }
}

void ad_unregister(DBusConnection *conn, GDBusProxy *manager) {
    if (!manager)
        ad_release(conn);

    if (!ad.registered)
        return bt_shell_noninteractive_quit(EXIT_SUCCESS);

    g_free(ad.type);
    ad.type = NULL;

    if (g_dbus_proxy_method_call(manager, "UnregisterAdvertisement",
                                 unregister_setup, unregister_reply,
                                 conn, NULL) == FALSE) {
        bt_shell_printf("Failed to unregister advertisement method\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }
}

static void set_default_attribute(GDBusProxy *proxy) {
    const char *path;

    default_attr = proxy;

    path = g_dbus_proxy_get_path(proxy);

    set_default_device(default_dev, path);
}

static void proxy_removed(GDBusProxy *proxy, void *user_data) {
    const char *interface;

    interface = g_dbus_proxy_get_interface(proxy);

    if (!strcmp(interface, "org.bluez.Device1")) {
        device_removed(proxy);
    } else if (!strcmp(interface, "org.bluez.Adapter1")) {
        adapter_removed(proxy);
    } else if (!strcmp(interface, "org.bluez.AgentManager1")) {
        if (agent_manager == proxy) {
            agent_manager = NULL;
            if (auto_register_agent)
                agent_unregister(dbus_conn, NULL);
        }
    } else if (!strcmp(interface, "org.bluez.GattService1")) {
        gatt_remove_service(proxy);

        if (default_attr == proxy)
            set_default_attribute(NULL);
    } else if (!strcmp(interface, "org.bluez.GattCharacteristic1")) {
        gatt_remove_characteristic(proxy);

        if (default_attr == proxy)
            set_default_attribute(NULL);
    } else if (!strcmp(interface, "org.bluez.GattDescriptor1")) {
        gatt_remove_descriptor(proxy);

        if (default_attr == proxy)
            set_default_attribute(NULL);
    } else if (!strcmp(interface, "org.bluez.GattManager1")) {
        gatt_remove_manager(proxy);
    } else if (!strcmp(interface, "org.bluez.LEAdvertisingManager1")) {
        ad_unregister(dbus_conn, NULL);
    }
}

static void proxy_added(GDBusProxy *proxy, void *user_data) {
    const char *interface;

    interface = g_dbus_proxy_get_interface(proxy);

    printf("---> %s:%d, interface = %s\n", __FUNCTION__, __LINE__, interface);

    if (!strcmp(interface, "org.bluez.Device1")) {
        device_added(proxy);
    } else if (!strcmp(interface, "org.bluez.Adapter1")) {
        adapter_added(proxy);
    } else if (!strcmp(interface, "org.bluez.AgentManager1")) {
        if (!agent_manager) {
            agent_manager = proxy;

            if (auto_register_agent /* &&
                     !bt_shell_get_env("NON_INTERACTIVE")*/
            )
                agent_register(dbus_conn, agent_manager,
                               auto_register_agent);
        }
    } else if (!strcmp(interface, "org.bluez.GattService1")) {
        if (service_is_child(proxy))
            gatt_add_service(proxy);
    } else if (!strcmp(interface, "org.bluez.GattCharacteristic1")) {
        gatt_add_characteristic(proxy);
    } else if (!strcmp(interface, "org.bluez.GattDescriptor1")) {
        gatt_add_descriptor(proxy);
    } else if (!strcmp(interface, "org.bluez.GattManager1")) {
        gatt_add_manager(proxy);
    } else if (!strcmp(interface, "org.bluez.LEAdvertisingManager1")) {
        ad_manager_added(proxy);
    }
}

static void proxy_leak(gpointer data) {
    printf("Leaking proxy %p\n", data);
}

void mainloop_quit(void) {
    if (!main_loop)
        return;

    g_main_loop_quit(main_loop);
}

static gboolean check_default_ctrl(void) {
    if (!default_ctrl) {
        bt_shell_printf("Failed: No default controller available\n");
        return FALSE;
    }

    return TRUE;
}

static void connect_handler(DBusConnection *connection, void *user_data) {
    printf("---> %s:%d\n", __FUNCTION__, __LINE__);
}

static void disconnect_handler(DBusConnection *connection, void *user_data) {
    printf("%s:%d\n", __FUNCTION__, __LINE__);

    g_list_free_full(ctrl_list, proxy_leak);
    ctrl_list = NULL;

    default_ctrl = NULL;
}

static void message_handler(DBusConnection *connection,
                            DBusMessage *message, void *user_data) {
    bt_shell_printf("---> %s:%d, [SIGNAL] %s.%s\n", __FUNCTION__, __LINE__, dbus_message_get_interface(message),
                    dbus_message_get_member(message));
}

void cmd_scan(dbus_bool_t enable) {
    const char *method;

    if (check_default_ctrl() == FALSE)
        return mainloop_quit();

    printf("---> %s:%d, %s discovery...\n", __FUNCTION__, __LINE__, enable ? "Start" : "Stop");

    // 开启扫描
    if (enable == TRUE) {
        // set_discovery_filter();
        method = "StartDiscovery";
    } else
        method = "StopDiscovery";

    if (g_dbus_proxy_method_call(default_ctrl->proxy, method,
                                 NULL, start_discovery_reply,
                                 GUINT_TO_POINTER(enable), NULL) == FALSE) {

        printf("---> Failed to %s discovery\n", enable == TRUE ? "start" : "stop");
        // return EXIT_FAILURE;
    }

    printf("---> Succeed to %s discovery\n", enable == TRUE ? "start" : "stop");
}

static GDBusProxy *find_proxy_by_address(GList *source, const char *address) {
    GList *list;

    for (list = g_list_first(source); list; list = g_list_next(list)) {
        GDBusProxy *proxy = list->data;
        DBusMessageIter iter;
        const char *str;

        if (g_dbus_proxy_get_property(proxy, "Address", &iter) == FALSE)
            continue;

        dbus_message_iter_get_basic(&iter, &str);

        if (!strcasecmp(str, address))
            return proxy;
    }

    return NULL;
}

static void connect_reply(DBusMessage *message, void *user_data) {
    GDBusProxy *proxy = user_data;
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        bt_shell_printf("Failed to connect: %s\n", error.name);
        dbus_error_free(&error);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_printf("Connection successful\n");

    set_default_device(proxy, NULL);
    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void cmd_connect(char *mac) {
    GDBusProxy *proxy;

    if (check_default_ctrl() == FALSE) {
        return;
    }

    proxy = find_proxy_by_address(default_ctrl->devices, mac);
    if (!proxy) {
        bt_shell_printf("Device %s not available\n", mac);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    if (g_dbus_proxy_method_call(proxy, "Connect", NULL, connect_reply,
                                 proxy, NULL) == FALSE) {
        bt_shell_printf("Failed to connect\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_printf("---> %s:%d, Attempting to connect to %s\n", __FUNCTION__, __LINE__, mac);
}

struct write_attribute_data {
    struct iovec *iov;
    uint16_t offset;
};

static void write_setup(DBusMessageIter *iter, void *user_data) {
    struct write_attribute_data *wd = user_data;
    DBusMessageIter array, dict;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY, "y", &array);
    dbus_message_iter_append_fixed_array(&array, DBUS_TYPE_BYTE,
                                         &wd->iov->iov_base,
                                         wd->iov->iov_len);
    dbus_message_iter_close_container(iter, &array);

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_DICT_ENTRY_BEGIN_CHAR_AS_STRING
                                         DBUS_TYPE_STRING_AS_STRING
                                             DBUS_TYPE_VARIANT_AS_STRING
                                                 DBUS_DICT_ENTRY_END_CHAR_AS_STRING,
                                     &dict);

    g_dbus_dict_append_entry(&dict, "offset", DBUS_TYPE_UINT16,
                             &wd->offset);

    dbus_message_iter_close_container(iter, &dict);
}

static void write_reply(DBusMessage *message, void *user_data) {
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        bt_shell_printf("Failed to write: %s\n", error.name);
        dbus_error_free(&error);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static void write_attribute(GDBusProxy *proxy, char *val_str, uint16_t offset) {
    struct iovec iov;
    struct write_attribute_data wd;
    uint8_t value[MAX_ATTR_VAL_LEN];
    char *entry;
    unsigned int i;

    printf("---> %s:%d, val_str = %s, offset = %d\n", __FUNCTION__, __LINE__, val_str, offset);

    for (i = 0; (entry = strsep(&val_str, " \t")) != NULL; i++) {
        long int val;
        char *endptr = NULL;

        if (*entry == '\0')
            continue;

        if (i >= G_N_ELEMENTS(value)) {
            bt_shell_printf("Too much data\n");
            return bt_shell_noninteractive_quit(EXIT_FAILURE);
        }

        val = strtol(entry, &endptr, 0);
        if (!endptr || *endptr != '\0' || val > UINT8_MAX) {
            bt_shell_printf("Invalid value at index %d\n", i);
            return bt_shell_noninteractive_quit(EXIT_FAILURE);
        }

        value[i] = val;
    }

    iov.iov_base = value;
    iov.iov_len = i;

    /* Write using the fd if it has been acquired and fit the MTU */
    if (proxy == write_io.proxy && (write_io.io && write_io.mtu >= i)) {
        bt_shell_printf("Attempting to write fd %d\n",
                        io_get_fd(write_io.io));
        if (io_send(write_io.io, &iov, 1) < 0) {
            bt_shell_printf("Failed to write: %s", strerror(errno));
            return bt_shell_noninteractive_quit(EXIT_FAILURE);
        }
        return;
    }

    wd.iov = &iov;
    wd.offset = offset;

    if (g_dbus_proxy_method_call(proxy, "WriteValue", write_setup,
                                 write_reply, &wd, NULL) == FALSE) {
        bt_shell_printf("Failed to write\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_printf("Attempting to write %s\n",
                    g_dbus_proxy_get_path(proxy));
}

void gatt_write_attribute(GDBusProxy *proxy, char *argv) {
    const char *iface;
    uint16_t offset = 0;

    iface = g_dbus_proxy_get_interface(proxy);
    if (!strcmp(iface, "org.bluez.GattCharacteristic1") ||
        !strcmp(iface, "org.bluez.GattDescriptor1")) {

        write_attribute(proxy, argv, offset);
        return;
    }

    bt_shell_printf("Unable to write attribute %s\n",
                    g_dbus_proxy_get_path(proxy));

    return bt_shell_noninteractive_quit(EXIT_FAILURE);
}

// 传来的字符串是以空格分开的字符的ASCII
void cmd_write(char *str) {
    if (!default_attr) {
        bt_shell_printf("No attribute selected\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    gatt_write_attribute(default_attr, str);
}

static void read_setup(DBusMessageIter *iter, void *user_data) {
    DBusMessageIter dict;
    uint16_t *offset = user_data;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_DICT_ENTRY_BEGIN_CHAR_AS_STRING
                                         DBUS_TYPE_STRING_AS_STRING
                                             DBUS_TYPE_VARIANT_AS_STRING
                                                 DBUS_DICT_ENTRY_END_CHAR_AS_STRING,
                                     &dict);

    g_dbus_dict_append_entry(&dict, "offset", DBUS_TYPE_UINT16, offset);

    dbus_message_iter_close_container(iter, &dict);
}

static void read_attribute(GDBusProxy *proxy, uint16_t offset) {
    if (g_dbus_proxy_method_call(proxy, "ReadValue", read_setup, read_reply,
                                 &offset, NULL) == FALSE) {
        bt_shell_printf("Failed to read\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_printf("Attempting to read %s\n", g_dbus_proxy_get_path(proxy));
}

void gatt_read_attribute(GDBusProxy *proxy, char *argv) {
    const char *iface;
    uint16_t offset = atoi(argv);

    iface = g_dbus_proxy_get_interface(proxy);
    if (!strcmp(iface, "org.bluez.GattCharacteristic1") ||
        !strcmp(iface, "org.bluez.GattDescriptor1")) {

        read_attribute(proxy, offset);
        return;
    }

    bt_shell_printf("Unable to read attribute %s\n",
                    g_dbus_proxy_get_path(proxy));
    return bt_shell_noninteractive_quit(EXIT_FAILURE);
}

void cmd_read(char *uuid) {
    if (!default_attr) {
        bt_shell_printf("No attribute selected\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    gatt_read_attribute(default_attr, uuid);
}

static void notify_reply(DBusMessage *message, void *user_data) {
    bool enable = GPOINTER_TO_UINT(user_data);
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        bt_shell_printf("Failed to %s notify: %s\n",
                        enable ? "start" : "stop", error.name);
        dbus_error_free(&error);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_printf("Notify %s\n", enable == TRUE ? "started" : "stopped");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static void notify_attribute(GDBusProxy *proxy, bool enable) {
    const char *method;

    if (enable == TRUE)
        method = "StartNotify";
    else
        method = "StopNotify";

    if (g_dbus_proxy_method_call(proxy, method, NULL, notify_reply,
                                 GUINT_TO_POINTER(enable), NULL) == FALSE) {
        bt_shell_printf("Failed to %s notify\n",
                        enable ? "start" : "stop");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void gatt_notify_attribute(GDBusProxy *proxy, bool enable) {
    const char *iface;

    iface = g_dbus_proxy_get_interface(proxy);
    if (!strcmp(iface, "org.bluez.GattCharacteristic1")) {
        notify_attribute(proxy, enable);
        return;
    }

    bt_shell_printf("Unable to notify attribute %s\n",
                    g_dbus_proxy_get_path(proxy));

    return bt_shell_noninteractive_quit(EXIT_FAILURE);
}

void cmd_notify(dbus_bool_t enable) {
    // dbus_bool_t enable;

    if (!default_attr) {
        bt_shell_printf("No attribute selected\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    gatt_notify_attribute(default_attr, enable ? true : false);
}
static GDBusProxy *select_attribute(const char *path) {
    GDBusProxy *proxy;

    proxy = g_dbus_proxy_lookup(gatt_services, NULL, path,
                                "org.bluez.GattService1");
    if (proxy)
        return proxy;

    proxy = g_dbus_proxy_lookup(characteristics, NULL, path,
                                "org.bluez.GattCharacteristic1");
    if (proxy)
        return proxy;

    return g_dbus_proxy_lookup(descriptors, NULL, path,
                               "org.bluez.GattDescriptor1");
}

static GDBusProxy *select_proxy_by_uuid(GDBusProxy *parent, const char *uuid,
                                        GList *source) {
    GList *l;
    const char *value;
    DBusMessageIter iter;

    for (l = source; l; l = g_list_next(l)) {
        GDBusProxy *proxy = l->data;

        if (parent && !g_str_has_prefix(g_dbus_proxy_get_path(proxy),
                                        g_dbus_proxy_get_path(parent)))
            continue;

        if (g_dbus_proxy_get_property(proxy, "UUID", &iter) == FALSE)
            continue;

        dbus_message_iter_get_basic(&iter, &value);

        if (strcasecmp(uuid, value) == 0)
            return proxy;
    }

    return NULL;
}

static GDBusProxy *select_attribute_by_uuid(GDBusProxy *parent,
                                            const char *uuid) {
    GDBusProxy *proxy;

    proxy = select_proxy_by_uuid(parent, uuid, gatt_services);
    if (proxy)
        return proxy;

    proxy = select_proxy_by_uuid(parent, uuid, characteristics);
    if (proxy)
        return proxy;

    return select_proxy_by_uuid(parent, uuid, descriptors);
}

GDBusProxy *gatt_select_attribute(GDBusProxy *parent, const char *arg) {
    if (arg[0] == '/')
        return select_attribute(arg);

    if (parent) {
        GDBusProxy *proxy = select_attribute_by_uuid(parent, arg);
        if (proxy)
            return proxy;
    }

    return select_attribute_by_uuid(parent, arg);
}

void cmd_select_attribute(char *arg) {
    GDBusProxy *proxy;

    if (!default_dev) {
        bt_shell_printf("No device connected\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    proxy = gatt_select_attribute(default_attr, arg);
    if (proxy) {
        set_default_attribute(proxy);
        printf("---> %s:%d, select attribute success!\n", __FUNCTION__, __LINE__);
        return bt_shell_noninteractive_quit(EXIT_SUCCESS);
    }

    printf("---> %s:%d, select attribute failure!\n", __FUNCTION__, __LINE__);
    return bt_shell_noninteractive_quit(EXIT_FAILURE);
}

static gboolean properties_changed(DBusConnection *conn, DBusMessage *msg,
                                   void *user_data) {
    // read_reply(msg, user_data);

    // const char *arg = NULL;
    printf("---> %s:%d, dbus_message_get_type(message) = %d\n", __FUNCTION__, __LINE__, dbus_message_get_type(msg));
    // // dbus_message_unref(msg);
    // dbus_message_get_args(msg, NULL, DBUS_TYPE_STRING, &arg, DBUS_TYPE_INVALID);
    // printf("%s:%d, arg = %s\n", __FUNCTION__, __LINE__, arg);

    // //while (1)
    // {
    // 	// 读取值
    // 	char *argv[] = {"read","0000fff1-0000-1000-8000-00805f9b34fb"};
    // 	cmd_read(2, argv);
    // 	//sleep(5);
    // }

    return TRUE;

    // 	DBusMessage *signal;
    // 	DBusMessageIter iter, args;
    // 	char *path, *owner;

    // 	dbus_message_iter_init(msg, &iter);

    // 	path = sender2path(dbus_message_get_sender(msg));
    // 	dbus_connection_get_object_path_data(sys, path, (void **) &owner);

    // 	if (owner == NULL)
    // 		goto done;

    // 	signal = dbus_message_new_signal(path, dbus_message_get_interface(msg),
    // 						dbus_message_get_member(msg));
    // 	if (signal == NULL) {
    // 		fprintf(stderr, "Unable to allocate new %s.%s signal",
    // 						dbus_message_get_interface(msg),
    // 						dbus_message_get_member(msg));
    // 		goto done;
    // 	}

    // 	dbus_message_iter_init_append(signal, &args);

    // 	append_iter(&args, &iter);

    // 	dbus_connection_send(sys, signal, NULL);
    // 	dbus_message_unref(signal);

    // done:
    // 	g_free(path);

    // 	return TRUE;
}

static gboolean player_signal1(DBusConnection *conn, DBusMessage *msg,
                               void *user_data) {
    printf("---> %s:%d, dbus_message_get_type(message) = %d\n", __FUNCTION__, __LINE__, dbus_message_get_type(msg));
    // dbus_message_unref(msg);

    return TRUE;

    //	DBusMessage *signal;
    //	DBusMessageIter iter, args;
    //	char *path, *owner;

    //	dbus_message_iter_init(msg, &iter);

    //	path = sender2path(dbus_message_get_sender(msg));
    //	dbus_connection_get_object_path_data(sys, path, (void **) &owner);

    //	if (owner == NULL)
    //		goto done;

    //	signal = dbus_message_new_signal(path, dbus_message_get_interface(msg),
    //						dbus_message_get_member(msg));
    //	if (signal == NULL) {
    //		fprintf(stderr, "Unable to allocate new %s.%s signal",
    //						dbus_message_get_interface(msg),
    //						dbus_message_get_member(msg));
    //		goto done;
    //	}

    //	dbus_message_iter_init_append(signal, &args);

    //	append_iter(&args, &iter);

    //	dbus_connection_send(sys, signal, NULL);
    //	dbus_message_unref(signal);

    // done:
    //	g_free(path);

    // return TRUE;
}

// void *thread(void *arg)
// {
// 	// GDBusProxy *proxy;

//     // while(1)
//     // {
// 	// 	// bluez初始化完成后
// 	// 	if (client_ready_flag)
// 	// 	{
// 	// 		// 1 扫描设备：开启扫描
// 	// 		cmd_scan(TRUE);

// 	// 		// 2 连接设备
// 	// 		cmd_connect("20:21:11:28:03:97");

// 	// 		// // 3 写数据
// 	// 		// {
// 	// 		// 	// 后续考虑集成到一个函数里
// 	// 		// 	// 3.1 选择属性
// 	// 		// 	char *arg = "/org/bluez/hci0/dev_20_21_11_28_03_97/service0001/char0002";
// 	// 		// 	cmd_select_attribute(arg);

// 	// 		// 	// 3.2 写数据
// 	// 		// 	char *argv[] = {"write", "0x34"};
// 	// 		// 	cmd_write(2, argv);

// 	// 		// 	// 延时
// 	// 		// 	sleep(5);
// 	// 		// }

// 	// 		// 4 读数据
// 	// 		// {

//     //         // 4.1 选择属性
//     //         char *arg = BASE_STATION_READ_UUID;
//     //         cmd_select_attribute(arg);

//     //         // 4.2 开启通知
//     //         cmd_notify(TRUE);

//     //         // // 4.3 读数据
//     //         // char *argv[] = {"read","/org/bluez/hci0/dev_20_21_11_28_03_97/service0001/char0004"};
//     //         // cmd_read(2, argv);

//     //         // 延时
//     //         sleep(5);

//     //         break;
// 	// 		// }
// 	// 	}

// 	// 	sleep(5);
//     // }
// }

void *thread_read(void *arg) {
    // GDBusProxy *proxy;

    // 等待蓝牙设备初始化完成
    printf("---> %s:%d, waiting for bluez initializing...\n", __FUNCTION__, __LINE__);
    while (!client_ready_flag) {
        sleep(2);
    }

    printf("---> %s:%d, bluez initializing done!\n", __FUNCTION__, __LINE__);

    // 1 连接设备
    cmd_connect("20:21:11:28:03:97");

    // 2 选择读属性UUID
    cmd_select_attribute(BASE_STATION_READ_UUID);

    // 3 开启通知：此处感觉有个bug，按理说，不需要开启通知也能读取参数。但是，现在不有开启才能读到数据，待后续进一步验证
    cmd_notify(TRUE);

    while (1) {
        // 3.2 读数据
        cmd_read(BASE_STATION_READ_UUID);

        sleep(2);
    }
}

void *thread_write(void *arg) {
    // GDBusProxy *proxy;

    // 等待蓝牙设备初始化完成
    printf("---> %s:%d, waiting for bluez initializing...\n", __FUNCTION__, __LINE__);
    while (!client_ready_flag) {
        sleep(2);
    }

    printf("---> %s:%d, bluez initializing done!\n", __FUNCTION__, __LINE__);

    // 1 连接设备
    cmd_connect("20:21:11:28:03:97");

    while (1) {
        // 2 选择写属性UUID
        cmd_select_attribute(BASE_STATION_WRITE_UUID);

        // 3 写数据
        char argv[] = {"0x31 0x32 0x33"};
        cmd_write(argv);

        sleep(2);
    }
}

static gboolean name_owner_changed(DBusConnection *conn,
                                   DBusMessage *msg, void *data) {
    const char *name, *old, *new;

    printf("---> %s:%d\n", __FUNCTION__, __LINE__);

    if (!dbus_message_get_args(msg, NULL,
                               DBUS_TYPE_STRING, &name,
                               DBUS_TYPE_STRING, &old,
                               DBUS_TYPE_STRING, &new,
                               DBUS_TYPE_INVALID)) {
        fprintf(stderr, "Invalid arguments for NameOwnerChanged signal");
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    }

    return TRUE;
}

static void print_fixed_iter(const char *label, const char *name,
                             DBusMessageIter *iter) {
    dbus_bool_t *valbool;
    dbus_uint32_t *valu32;
    dbus_uint16_t *valu16;
    dbus_int16_t *vals16;
    unsigned char *byte;
    int len;

    printf("---> %s:%d, label = %s, name = %s, type = %d\n", __FUNCTION__, __LINE__, label, name, dbus_message_iter_get_arg_type(iter));

    switch (dbus_message_iter_get_arg_type(iter)) {
    case DBUS_TYPE_BOOLEAN:
        dbus_message_iter_get_fixed_array(iter, &valbool, &len);

        if (len <= 0)
            return;

        bt_shell_printf("%s%s:\n", label, name);
        bt_shell_hexdump((void *)valbool, len * sizeof(*valbool));

        break;
    case DBUS_TYPE_UINT32:
        dbus_message_iter_get_fixed_array(iter, &valu32, &len);

        if (len <= 0)
            return;

        bt_shell_printf("%s%s:\n", label, name);
        bt_shell_hexdump((void *)valu32, len * sizeof(*valu32));

        break;
    case DBUS_TYPE_UINT16:
        dbus_message_iter_get_fixed_array(iter, &valu16, &len);

        if (len <= 0)
            return;

        bt_shell_printf("%s%s:\n", label, name);
        bt_shell_hexdump((void *)valu16, len * sizeof(*valu16));

        break;
    case DBUS_TYPE_INT16:
        dbus_message_iter_get_fixed_array(iter, &vals16, &len);

        if (len <= 0)
            return;

        bt_shell_printf("%s%s:\n", label, name);
        bt_shell_hexdump((void *)vals16, len * sizeof(*vals16));

        break;
    case DBUS_TYPE_BYTE:
        dbus_message_iter_get_fixed_array(iter, &byte, &len);

        if (len <= 0)
            return;

        bt_shell_printf("%s%s:\n", label, name);
        bt_shell_hexdump((void *)byte, len * sizeof(*byte));

        break;
    default:
        return;
    };
}

static void print_iter(const char *label, const char *name,
                       DBusMessageIter *iter) {
    dbus_bool_t valbool;
    dbus_uint32_t valu32;
    dbus_uint16_t valu16;
    dbus_int16_t vals16;
    unsigned char byte;
    const char *valstr;
    DBusMessageIter subiter;
    char *entry;

    if (iter == NULL) {
        bt_shell_printf("%s%s is nil\n", label, name);
        return;
    }

    switch (dbus_message_iter_get_arg_type(iter)) {
    case DBUS_TYPE_INVALID:
        bt_shell_printf("%s%s is invalid\n", label, name);
        break;
    case DBUS_TYPE_STRING:
    case DBUS_TYPE_OBJECT_PATH:
        dbus_message_iter_get_basic(iter, &valstr);
        bt_shell_printf("%s%s: %s\n", label, name, valstr);
        break;
    case DBUS_TYPE_BOOLEAN:
        dbus_message_iter_get_basic(iter, &valbool);
        bt_shell_printf("%s%s: %s\n", label, name,
                        valbool == TRUE ? "yes" : "no");
        break;
    case DBUS_TYPE_UINT32:
        dbus_message_iter_get_basic(iter, &valu32);
        bt_shell_printf("%s%s: 0x%08x\n", label, name, valu32);
        break;
    case DBUS_TYPE_UINT16:
        dbus_message_iter_get_basic(iter, &valu16);
        bt_shell_printf("%s%s: 0x%04x\n", label, name, valu16);
        break;
    case DBUS_TYPE_INT16:
        dbus_message_iter_get_basic(iter, &vals16);
        bt_shell_printf("%s%s: %d\n", label, name, vals16);
        break;
    case DBUS_TYPE_BYTE:
        dbus_message_iter_get_basic(iter, &byte);
        bt_shell_printf("%s%s: 0x%02x\n", label, name, byte);
        break;
    case DBUS_TYPE_VARIANT:
        dbus_message_iter_recurse(iter, &subiter);
        print_iter(label, name, &subiter);
        break;
    case DBUS_TYPE_ARRAY:
        dbus_message_iter_recurse(iter, &subiter);

        if (dbus_type_is_fixed(
                dbus_message_iter_get_arg_type(&subiter))) {
            print_fixed_iter(label, name, &subiter);
            break;
        }

        while (dbus_message_iter_get_arg_type(&subiter) !=
               DBUS_TYPE_INVALID) {
            print_iter(label, name, &subiter);
            dbus_message_iter_next(&subiter);
        }
        break;
    case DBUS_TYPE_DICT_ENTRY:
        dbus_message_iter_recurse(iter, &subiter);
        entry = g_strconcat(name, " Key", NULL);
        print_iter(label, entry, &subiter);
        g_free(entry);

        entry = g_strconcat(name, " Value", NULL);
        dbus_message_iter_next(&subiter);
        print_iter(label, entry, &subiter);
        g_free(entry);
        break;
    default:
        bt_shell_printf("%s%s has unsupported type\n", label, name);
        break;
    }
}

static void property_changed(GDBusProxy *proxy, const char *name,
                             DBusMessageIter *iter, void *user_data) {
    const char *interface;
    struct adapter *ctrl;

    interface = g_dbus_proxy_get_interface(proxy);

    printf("---> %s:%d, interface = %s\n", __FUNCTION__, __LINE__, interface);

    if (!strcmp(interface, "org.bluez.Device1")) {
        if (default_ctrl && device_is_child(proxy,
                                            default_ctrl->proxy) == TRUE) {
            DBusMessageIter addr_iter;
            char *str;

            if (g_dbus_proxy_get_property(proxy, "Address",
                                          &addr_iter) == TRUE) {
                const char *address;

                dbus_message_iter_get_basic(&addr_iter,
                                            &address);
                str = g_strdup_printf("[" COLORED_CHG
                                      "] Device %s ",
                                      address);
            } else
                str = g_strdup("");

            if (strcmp(name, "Connected") == 0) {
                dbus_bool_t connected;

                dbus_message_iter_get_basic(iter, &connected);

                if (connected && default_dev == NULL)
                    set_default_device(proxy, NULL);
                else if (!connected && default_dev == proxy)
                    set_default_device(NULL, NULL);
            }

            print_iter(str, name, iter);
            g_free(str);
        }
    } else if (!strcmp(interface, "org.bluez.Adapter1")) {
        DBusMessageIter addr_iter;
        char *str;

        if (g_dbus_proxy_get_property(proxy, "Address",
                                      &addr_iter) == TRUE) {
            const char *address;

            dbus_message_iter_get_basic(&addr_iter, &address);
            str = g_strdup_printf("[" COLORED_CHG
                                  "] Controller %s ",
                                  address);
        } else
            str = g_strdup("");

        print_iter(str, name, iter);
        g_free(str);
    } else if (!strcmp(interface, "org.bluez.LEAdvertisingManager1")) {
        DBusMessageIter addr_iter;
        char *str;

        ctrl = find_ctrl(ctrl_list, g_dbus_proxy_get_path(proxy));
        if (!ctrl)
            return;

        if (g_dbus_proxy_get_property(ctrl->proxy, "Address",
                                      &addr_iter) == TRUE) {
            const char *address;

            dbus_message_iter_get_basic(&addr_iter, &address);
            str = g_strdup_printf("[" COLORED_CHG
                                  "] Controller %s ",
                                  address);
        } else
            str = g_strdup("");

        print_iter(str, name, iter);
        g_free(str);
    } else if (proxy == default_attr) {
        char *str;

        str = g_strdup_printf("[" COLORED_CHG "] Attribute %s ",
                              g_dbus_proxy_get_path(proxy));

        print_iter(str, name, iter);
        g_free(str);
    }

    // 应用层回调：设备属性变化、断开连接
    if (btClient.propertyCb || btClient.disconnectCb) {
        int i = FALSE;
        if (DBUS_TYPE_BOOLEAN == dbus_message_iter_get_arg_type(iter)) {
            dbus_bool_t b;
            dbus_message_iter_get_basic(iter, &b);
            if (b) i = TRUE;
        } else if (DBUS_TYPE_INT16 == dbus_message_iter_get_arg_type(iter)) {
            int16_t tmpValue = 0;
            dbus_message_iter_get_basic(iter, &tmpValue);
            i = tmpValue;
        } else {
            i = -1;
        }

        if (btClient.propertyCb) {
            btClient.propertyCb(interface, name, i);
        }

        if (btClient.disconnectCb) {
            gboolean yes = (TRUE == i);
            if (!strcmp(name, "Connected") && !yes) {
                btClient.disconnectCb();
            }
        }
    }
}

static void generic_callback(const DBusError *error, void *user_data) {
    char *str = user_data;

    if (dbus_error_is_set(error)) {
        bt_shell_printf("Failed to set %s: %s\n", str, error->name);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    } else {
        bt_shell_printf("Changing %s succeeded\n", str);
        return bt_shell_noninteractive_quit(EXIT_SUCCESS);
    }
}

void cmd_power(dbus_bool_t powered) {
    char *str;

    if (check_default_ctrl() == FALSE)
        return bt_shell_noninteractive_quit(EXIT_FAILURE);

    printf("---> %s:%d, power %s\n", __FUNCTION__, __LINE__, (powered == TRUE ? "on" : "off"));
    str = g_strdup_printf("power %s", powered == TRUE ? "on" : "off");

    if (g_dbus_proxy_set_property_basic(default_ctrl->proxy, "Powered",
                                        DBUS_TYPE_BOOLEAN, &powered,
                                        generic_callback, str, g_free) == TRUE)
        return;

    g_free(str);
}

static void client_ready(GDBusClient *client, void *user_data) {
    client_ready_flag = TRUE;
}

static void slave_client_ready(GDBusClient *client, void *user_data) {
    slave_client_ready_flag = TRUE;
    // 调用回调
    if (btClient.readyCb) {
        btClient.readyCb(NULL, NULL);
    }
}

static void slave_proxy_added(GDBusProxy *proxy, void *user_data) {
    const char *interface;

    interface = g_dbus_proxy_get_interface(proxy);

    printf("---> %s:%d, interface = %s\n", __FUNCTION__, __LINE__, interface);

    if (!strcmp(interface, "org.bluez.Device1")) {
        device_added(proxy);
    } else if (!strcmp(interface, "org.bluez.Adapter1")) {
        adapter_added(proxy);
    } else if (!strcmp(interface, "org.bluez.AgentManager1")) {
        if (!agent_manager) {
            agent_manager = proxy;

            if (auto_register_agent /* &&
                     !bt_shell_get_env("NON_INTERACTIVE")*/
            )
                agent_register(dbus_conn, agent_manager,
                               auto_register_agent);
        }
    } else if (!strcmp(interface, "org.bluez.GattService1")) {
        if (service_is_child(proxy))
            gatt_add_service(proxy);
    } else if (!strcmp(interface, "org.bluez.GattCharacteristic1")) {
        gatt_add_characteristic(proxy);
    } else if (!strcmp(interface, "org.bluez.GattDescriptor1")) {
        gatt_add_descriptor(proxy);
    } else if (!strcmp(interface, "org.bluez.GattManager1")) {
        gatt_add_manager(proxy);
        // 注册服务
        register_app(proxy);
    } else if (!strcmp(interface, "org.bluez.LEAdvertisingManager1")) {
        ad_manager_added(proxy);
    }
}

void ad_advertise_local_name(DBusConnection *conn, const char *name) {
    if (!name) {
        if (ad.local_name)
            bt_shell_printf("LocalName: %s\n", ad.local_name);
        else
            bt_shell_printf("Name: %s\n", ad.name ? "on" : "off");

        return bt_shell_noninteractive_quit(EXIT_SUCCESS);
    }

    if (ad.local_name && !strcmp(name, ad.local_name))
        return;

    g_free(ad.local_name);
    ad.local_name = strdup(name);

    g_dbus_emit_property_changed(conn, AD_PATH, AD_IFACE, "LocalName");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void ad_advertise_name(DBusConnection *conn, bool value) {
    if (ad.name == value)
        return bt_shell_noninteractive_quit(EXIT_SUCCESS);

    ad.name = value;

    if (!value) {
        free(ad.local_name);
        ad.local_name = NULL;
    }

    g_dbus_emit_property_changed(conn, AD_PATH, AD_IFACE, "Includes");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void cmd_advertise_name(char *name) {
    ad_advertise_local_name(dbus_conn, name);
}

void cmd_advertise_discoverable(dbus_bool_t enable) {
    printf("---> %s:%d, flag: %d\n", __FUNCTION__, __LINE__, enable);

    ad.discoverable = enable;

    g_dbus_emit_property_changed(dbus_conn, AD_PATH, AD_IFACE, "Discoverable");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

// static gboolean parse_argument(int argc, char *argv[], const char **arg_table,
// 					const char *msg, dbus_bool_t *value,
// 					const char **option)
// {
// 	const char **opt;

// 	if (!strcmp(argv[1], "on") || !strcmp(argv[1], "yes")) {
// 		*value = TRUE;
// 		if (option)
// 			*option = "";
// 		return TRUE;
// 	}

// 	if (!strcmp(argv[1], "off") || !strcmp(argv[1], "no")) {
// 		*value = FALSE;
// 		return TRUE;
// 	}

// 	for (opt = arg_table; opt && *opt; opt++) {
// 		if (strcmp(argv[1], *opt) == 0) {
// 			*value = TRUE;
// 			*option = *opt;
// 			return TRUE;
// 		}
// 	}

// 	bt_shell_printf("Invalid argument %s\n", argv[1]);
// 	return FALSE;
// }

void cmd_advertise(dbus_bool_t enable) {
    if (!default_ctrl || !default_ctrl->ad_proxy) {
        bt_shell_printf("LEAdvertisingManager not found\n");
        bt_shell_noninteractive_quit(EXIT_FAILURE);
        return;
    }

    if (enable == TRUE)
        ad_register(dbus_conn, default_ctrl->ad_proxy, NULL);
    else
        ad_unregister(dbus_conn, default_ctrl->ad_proxy);
}

static void ad_clear_uuids(void) {
    g_strfreev(ad.uuids);
    ad.uuids = NULL;
    ad.uuids_len = 0;
}

void cmd_advertise_uuids(const char *argv[]) {
    ad_clear_uuids();

    ad.uuids = g_strdupv((char **)argv);
    if (!ad.uuids) {
        bt_shell_printf("Failed to parse input\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    ad.uuids_len = g_strv_length(ad.uuids);

    g_dbus_emit_property_changed(dbus_conn, AD_PATH, AD_IFACE, "ServiceUUIDs");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static void ad_clear_service(void) {
    g_free(ad.service.uuid);
    memset(&ad.service, 0, sizeof(ad.service));

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static bool ad_add_data(struct ad_data *data, int argc, char *argv[]) {
    unsigned int i;

    memset(data, 0, sizeof(*data));

    for (i = 0; i < (unsigned int)argc; i++) {
        long int val;
        char *endptr = NULL;

        if (i >= G_N_ELEMENTS(data->data)) {
            bt_shell_printf("Too much data\n");
            return false;
        }

        val = strtol(argv[i], &endptr, 0);
        if (!endptr || *endptr != '\0' || val > UINT8_MAX) {
            bt_shell_printf("Invalid value at index %d\n", i);
            return false;
        }

        data->data[data->len] = val;
        data->len++;
    }

    return true;
}

void cmd_advertise_service(int argc, char *argv[]) {
    struct ad_data data;

    if (argc < 2 || !strlen(argv[1])) {
        if (ad.service.uuid) {
            print_uuid(ad.service.uuid);
            bt_shell_hexdump(ad.service.data.data,
                             ad.service.data.len);
        }
        return bt_shell_noninteractive_quit(EXIT_SUCCESS);
    }

    if (!ad_add_data(&data, argc - 2, argv + 2))
        return bt_shell_noninteractive_quit(EXIT_FAILURE);

    ad_clear_service();

    ad.service.uuid = g_strdup(argv[1]);
    ad.service.data = data;

    g_dbus_emit_property_changed(dbus_conn, AD_PATH, AD_IFACE, "ServiceData");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static void ad_clear_manufacturer(void) {
    memset(&ad.manufacturer, 0, sizeof(ad.manufacturer));

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void cmd_advertise_manufacturer(uint16_t id, char *data, uint8_t len) {
    struct ad_data tmp_data;

    if (id > UINT16_MAX) {
        bt_shell_printf("Invalid manufacture id\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    for (int i = 0; i < strlen(data); i++) {
        printf("%x ", data[i]);
    }
    printf("-------------end\n");
    char tmp[1][64] = {"abc"};
    printf("------------------------>what 1 %s\n", tmp[0]);
    memset(tmp[0], 0, 64);
    memcpy(tmp[0], data, 20);
    printf("------------------------>what %s\n", tmp[0]);
    // if (!ad_add_data(&tmp_data, len, (char **)tmp)) {
    //     return bt_shell_noninteractive_quit(EXIT_FAILURE);
    // }
    printf("strlen(data):%d,len:%d,sizeof(tmp_data.data):%d\n", strlen(data),len,sizeof(tmp_data.data));
    if (strlen(data) - 2 < sizeof(tmp_data.data)) {
        memcpy(tmp_data.data, data + 2, strlen(data) - 2);
    }
    tmp_data.len = strlen(data) - 2;
    ad_clear_manufacturer();
    ad.manufacturer.id = data[1];
    ad.manufacturer.id = (ad.manufacturer.id << 8) | data[0];
    printf("---------------->mmmmm%x, data[1]:%d\n", ad.manufacturer.id, data[0]);
    ad.manufacturer.data = tmp_data;

    g_dbus_emit_property_changed(dbus_conn, AD_PATH, AD_IFACE,
                                 "ManufacturerData");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void cmd_advertise_manufactur_data(uint8_t *data, int len) {
    struct ad_data tmp_data;

    memcpy(tmp_data.data, data + 2, len - 2);
    tmp_data.len = len - 2;
    ad_clear_manufacturer();
    ad.manufacturer.id = data[1];
    ad.manufacturer.id = (ad.manufacturer.id << 8) | data[0];
    ad.manufacturer.data = tmp_data;

    g_dbus_emit_property_changed(dbus_conn, AD_PATH, AD_IFACE,
                                 "ManufacturerData");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

static void ad_clear_data(void) {
    memset(&ad.manufacturer, 0, sizeof(ad.manufacturer));

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void cmd_advertise_data(uint8_t type, char **data, uint8_t len) {
    struct ad_data tmp_data;

    if (type > UINT8_MAX) {
        bt_shell_printf("Invalid type\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    if (!ad_add_data(&tmp_data, len, (char **)data))
        return bt_shell_noninteractive_quit(EXIT_FAILURE);

    ad_clear_data();
    ad.data.type = type;
    ad.data.data = tmp_data;

    g_dbus_emit_property_changed(dbus_conn, AD_PATH, AD_IFACE, "Data");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void new_cmd_advertise_data(uint8_t type, struct ad_data tmp_data) {
    if (type > UINT8_MAX) {
        bt_shell_printf("Invalid type\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }
    ad_clear_data();
    ad.data.type = type;
    ad.data.data = tmp_data;

    g_dbus_emit_property_changed(dbus_conn, AD_PATH, AD_IFACE, "Data");

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void *thread_advertise(void *arg) {
    // GDBusProxy *proxy;

    // 等待蓝牙设备初始化完成
    printf("---> %s:%d, waiting for bluez initializing...\n", __FUNCTION__, __LINE__);
    while (!slave_client_ready_flag) {
        sleep(2);
    }

    printf("---> %s:%d, bluez initializing done!\n", __FUNCTION__, __LINE__);

    // 在开启广播的时候，需要先关闭电源再打开才能使用，初步猜测是蓝牙模组的问题
    // 1 先关闭电源
    cmd_power(FALSE);
    sleep(2);

    // 2 再打开电源
    cmd_power(TRUE);
    sleep(2);

    // 3 设置广播名字
    cmd_advertise_name("jason_slave");

    // 4 开启广播
    cmd_advertise(TRUE);

    return 0;
}

int master_pattern() {
    GDBusClient *client;
    guint signal;
    guint owner_watch, properties_watch, signal_watch;

    printf("---> %s:%d, bluez acted as: master pattern\n", __FUNCTION__, __LINE__);

    signal = setup_signalfd();
    if (signal == 0)
        return -errno;

    if (agent_option)
        auto_register_agent = g_strdup(agent_option);
    else
        auto_register_agent = g_strdup("");

    dbus_conn = g_dbus_setup_bus(DBUS_BUS_SYSTEM, NULL, NULL);

    main_loop = g_main_loop_new(NULL, FALSE);

    g_dbus_attach_object_manager(dbus_conn);

    owner_watch = g_dbus_add_signal_watch(dbus_conn, NULL, NULL,
                                          DBUS_INTERFACE_DBUS,
                                          "NameOwnerChanged",
                                          name_owner_changed,
                                          NULL, NULL);

    signal_watch = g_dbus_add_signal_watch(dbus_conn, NULL, NULL,
                                           DBUS_INTERFACE_OBJECT_MANAGER,
                                           NULL, player_signal1,
                                           NULL, NULL);

    properties_watch = g_dbus_add_properties_watch(dbus_conn, NULL, BASE_STATION_READ_UUID,
                                                   CHRC_INTERFACE,
                                                   properties_changed,
                                                   NULL, NULL);

    client = g_dbus_client_new(dbus_conn, "org.bluez", "/");

    g_dbus_client_set_connect_watch(client, connect_handler, NULL);
    g_dbus_client_set_disconnect_watch(client, disconnect_handler, NULL);
    g_dbus_client_set_signal_watch(client, message_handler, NULL);

    g_dbus_client_set_proxy_handlers(client, proxy_added, proxy_removed, property_changed, NULL);
    g_dbus_client_set_ready_watch(client, client_ready, NULL);

    // 创建线程函数
    pthread_t tid;
    // pthread_t tid2;
    int ret = 0;

    // ret = pthread_create(&tid, NULL, thread_read, NULL);
    // if (ret != 0)
    // {
    // 	printf("pthread_create failed!\n");
    // 	exit(EXIT_SUCCESS);
    // }

    ret = pthread_create(&tid, NULL, thread_write, NULL);
    if (ret != 0) {
        printf("pthread_create failed!\n");
        exit(EXIT_SUCCESS);
    }

    g_main_loop_run(main_loop);

    g_dbus_remove_watch(session, owner_watch);
    g_dbus_remove_watch(session, properties_watch);
    g_dbus_remove_watch(session, signal_watch);

    g_dbus_client_unref(client);

    g_source_remove(signal);

    g_slist_free_full(main_services, g_free);
    dbus_connection_unref(dbus_conn);

    g_list_free_full(ctrl_list, proxy_leak);

    g_free(auto_register_agent);

    return 0;
}

int slave_pattern() {
    printf("---> %s:%d, bluez acted as: salve pattern\n", __FUNCTION__, __LINE__);

    GDBusClient *client;
    guint signal;

    signal = setup_signalfd();
    if (signal == 0)
        return -errno;

    dbus_conn = g_dbus_setup_bus(DBUS_BUS_SYSTEM, NULL, NULL);

    main_loop = g_main_loop_new(NULL, FALSE);

    g_dbus_attach_object_manager(dbus_conn);

    // create_services_one();
    cmd_create_gatt_service(LD_NET_CFG_BLUEZ_SERVICE_UUID, LD_NET_CFG_NOTIFY_UUID, LD_NET_CFG_NOTIFY_RW_DESC_UUID, LD_NET_CFG_WRITE_UUID, LD_NET_CFG_WRITE_RW_DESC_UUID);

    client = g_dbus_client_new(dbus_conn, "org.bluez", "/");

    g_dbus_client_set_proxy_handlers(client, slave_proxy_added, proxy_removed, property_changed, NULL);
    g_dbus_client_set_ready_watch(client, slave_client_ready, NULL);

    // 创建线程函数
    pthread_t tid;
    int ret = 0;

    ret = pthread_create(&tid, NULL, thread_advertise, NULL);
    if (ret != 0) {
        printf("pthread_create failed!\n");
        exit(EXIT_SUCCESS);
    }

    g_main_loop_run(main_loop);

    g_dbus_client_unref(client);

    g_source_remove(signal);

    g_slist_free_full(main_services, g_free);
    dbus_connection_unref(dbus_conn);

    return 0;
}

int bluez_slave_pattern_init(GDBusClientFunction readyCb,
                             GDBusClientFunction connectCb,
                             GDBusClientFunction notifyPropertyCb,
                             PropertyCallback propertyCb,
                             SendCallback sendCb,
                             RecvCallback recvCb) {
    printf("---> %s:%d, bluez init acted as: salve pattern\n", __FUNCTION__, __LINE__);

    GDBusClient *client;
    guint signal;

    signal = setup_signalfd();
    if (signal == 0)
        return -errno;

    dbus_conn = g_dbus_setup_bus(DBUS_BUS_SYSTEM, NULL, NULL);

    main_loop = g_main_loop_new(NULL, FALSE);

    g_dbus_attach_object_manager(dbus_conn);

    cmd_create_gatt_service(LD_NET_CFG_BLUEZ_SERVICE_UUID, LD_NET_CFG_NOTIFY_UUID, LD_NET_CFG_NOTIFY_RW_DESC_UUID, LD_NET_CFG_WRITE_UUID, LD_NET_CFG_WRITE_RW_DESC_UUID);

    client = g_dbus_client_new(dbus_conn, "org.bluez", "/");

    // 设置回调函数，后面考虑放到一个函数里面处理
    btClient.readyCb = readyCb;
    btClient.connectCb = connectCb;
    btClient.notifyPropertyCb = notifyPropertyCb;
    btClient.propertyCb = propertyCb;
    btClient.sendCb = sendCb;
    btClient.recvCb = recvCb;

    g_dbus_client_set_proxy_handlers(client, slave_proxy_added, proxy_removed, property_changed, NULL);
    g_dbus_client_set_ready_watch(client, slave_client_ready, NULL);

    g_main_loop_run(main_loop);

    g_dbus_client_unref(client);

    g_source_remove(signal);

    g_slist_free_full(main_services, g_free);
    dbus_connection_unref(dbus_conn);

    return 0;
}

static struct io *io_ref(struct io *io) {
    if (!io)
        return NULL;

    __sync_fetch_and_add(&io->ref_count, 1);

    return io;
}

struct io *io_new(int fd) {
    struct io *io;

    if (fd < 0)
        return NULL;

    io = g_try_new0(struct io, 1);
    if (!io)
        return NULL;

    io->channel = g_io_channel_unix_new(fd);

    g_io_channel_set_encoding(io->channel, NULL, NULL);
    g_io_channel_set_buffered(io->channel, FALSE);

    g_io_channel_set_close_on_unref(io->channel, FALSE);

    return io_ref(io);
}

static void watch_destroy(void *user_data) {
    struct io_watch *watch = user_data;
    struct io *io = watch->io;

    if (watch == io->read_watch)
        io->read_watch = NULL;
    else if (watch == io->write_watch)
        io->write_watch = NULL;
    else if (watch == io->disconnect_watch)
        io->disconnect_watch = NULL;

    if (watch->destroy)
        watch->destroy(watch->user_data);

    io_unref(watch->io);
    g_free(watch);
}

bool io_set_close_on_destroy(struct io *io, bool do_close) {
    if (!io)
        return false;

    if (do_close)
        g_io_channel_set_close_on_unref(io->channel, TRUE);
    else
        g_io_channel_set_close_on_unref(io->channel, FALSE);

    return true;
}

static gboolean watch_callback(GIOChannel *channel, GIOCondition cond,
                               gpointer user_data) {
    struct io_watch *watch = user_data;
    bool result, destroy;

    destroy = watch == watch->io->disconnect_watch;

    if (!destroy && (cond & (G_IO_ERR | G_IO_NVAL)))
        return FALSE;

    if (watch->callback)
        result = watch->callback(watch->io, watch->user_data);
    else
        result = false;

    return result ? TRUE : FALSE;
}

static struct io_watch *watch_new(struct io *io, GIOCondition cond,
                                  io_callback_func_t callback, void *user_data,
                                  io_destroy_func_t destroy) {
    struct io_watch *watch;
    int prio;

    watch = g_try_new0(struct io_watch, 1);
    if (!watch)
        return NULL;

    watch->io = io_ref(io);
    watch->callback = callback;
    watch->destroy = destroy;
    watch->user_data = user_data;

    prio = cond == G_IO_HUP ? G_PRIORITY_DEFAULT_IDLE : G_PRIORITY_DEFAULT;

    watch->id = g_io_add_watch_full(io->channel, prio,
                                    cond | G_IO_ERR | G_IO_NVAL,
                                    watch_callback, watch,
                                    watch_destroy);
    if (watch->id == 0) {
        watch_destroy(watch);
        return NULL;
    }

    return watch;
}

static bool io_set_handler(struct io *io, GIOCondition cond,
                           io_callback_func_t callback, void *user_data,
                           io_destroy_func_t destroy) {
    struct io_watch **watch;

    if (!io)
        return false;

    switch (cond) {
    case G_IO_IN:
        watch = &io->read_watch;
        break;
    case G_IO_OUT:
        watch = &io->write_watch;
        break;
    case G_IO_HUP:
        watch = &io->disconnect_watch;
        break;
    case G_IO_PRI:
    case G_IO_ERR:
    case G_IO_NVAL:
    default:
        return false;
    }

    if (*watch) {
        g_source_remove((*watch)->id);
        *watch = NULL;
    }

    if (!callback)
        return true;

    *watch = watch_new(io, cond, callback, user_data, destroy);
    if (!*watch)
        return false;

    return true;
}

bool io_set_read_handler(struct io *io, io_callback_func_t callback,
                         void *user_data, io_destroy_func_t destroy) {
    return io_set_handler(io, G_IO_IN, callback, user_data, destroy);
}

bool io_set_write_handler(struct io *io, io_callback_func_t callback,
                          void *user_data, io_destroy_func_t destroy) {
    return io_set_handler(io, G_IO_OUT, callback, user_data, destroy);
}

bool io_set_disconnect_handler(struct io *io, io_callback_func_t callback,
                               void *user_data, io_destroy_func_t destroy) {
    return io_set_handler(io, G_IO_HUP, callback, user_data, destroy);
}

bool io_shutdown(struct io *io) {
    if (!io || !io->channel)
        return false;

    return g_io_channel_shutdown(io->channel, TRUE, NULL) == G_IO_STATUS_NORMAL;
}

static bool pipe_read(struct io *io, void *user_data) {
    struct chrc *chrc = user_data;
    uint8_t buf[512];
    int fd = io_get_fd(io);
    ssize_t bytes_read;

    if (io != notify_io.io && !chrc)
        return true;

    bytes_read = read(fd, buf, sizeof(buf));
    if (bytes_read < 0)
        return false;
    if (notify_cb != NULL) {
        (notify_cb)(buf, bytes_read);
    }
    return true;
}

static bool pipe_hup(struct io *io, void *user_data) {
    // struct chrc *chrc = user_data;
    if (io) {
        io_destroy(io);
        memset(io, 0, sizeof(struct io));
    }

    return true;
}
static struct io *pipe_io_new(int fd, void *user_data) {
    struct io *io;

    io = io_new(fd);

    io_set_close_on_destroy(io, true);

    io_set_read_handler(io, pipe_read, user_data, NULL);

    io_set_disconnect_handler(io, pipe_hup, user_data, NULL);

    return io;
}

static void acquire_setup(DBusMessageIter *iter, void *user_data) {
    DBusMessageIter dict;

    dbus_message_iter_open_container(iter, DBUS_TYPE_ARRAY,
                                     DBUS_DICT_ENTRY_BEGIN_CHAR_AS_STRING
                                         DBUS_TYPE_STRING_AS_STRING
                                             DBUS_TYPE_VARIANT_AS_STRING
                                                 DBUS_DICT_ENTRY_END_CHAR_AS_STRING,
                                     &dict);

    dbus_message_iter_close_container(iter, &dict);
}

static void acquire_notify_reply(DBusMessage *message, void *user_data) {
    DBusError error;
    int fd = -1;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        fprintf(stderr, "Failed to acquire notify: %s\n", error.name);
        dbus_error_free(&error);
        return;
    }

    if (notify_io.io) {
        io_destroy(notify_io.io);
        notify_io.io = NULL;
    }

    notify_io.mtu = 500;

    if ((dbus_message_get_args(message, NULL, DBUS_TYPE_UNIX_FD, &fd,
                               DBUS_TYPE_UINT16, &notify_io.mtu,
                               DBUS_TYPE_INVALID) == false)) {
        fprintf(stderr, "Invalid AcquireNotify response\n");
        return;
    }

    fprintf(stderr, "AcquireNotify success: fd %d MTU %u\n", fd, notify_io.mtu);

    notify_io.io = pipe_io_new(fd, NULL);

    if (notify_io.cb != NULL) {
        (notify_io.cb)(fd);
    }
}

void bluez_acquire_notify(GattClientCallback cb) {
    const char *iface;
    GDBusProxy *proxy = characteristicRd;

    iface = g_dbus_proxy_get_interface(proxy);
    printf("%s:%d, proxy = %p\n", __FUNCTION__, __LINE__, proxy);

    if (strcmp(iface, "org.bluez.GattCharacteristic1")) {
        fprintf(stderr, "Unable to acquire notify: %s not a"
                        " characteristic\n",
                g_dbus_proxy_get_path(proxy));
        return;
    }

    if (g_dbus_proxy_method_call(proxy, "AcquireNotify", acquire_setup,
                                 acquire_notify_reply, NULL, NULL) == FALSE) {
        fprintf(stderr, "Failed to AcquireNotify\n");
        return;
    }
    notify_io.proxy = proxy;
    notify_io.cb = cb;
}

static void acquire_write_reply(DBusMessage *message, void *user_data) {
    DBusError error;
    int fd = -1;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        fprintf(stderr, "Failed to acquire write: %s\n", error.name);
        dbus_error_free(&error);
        return;
    }

    if (write_io.io) {
        io_destroy(write_io.io);
        write_io.io = NULL;
    }

    write_io.mtu = 500;

    if ((dbus_message_get_args(message, NULL, DBUS_TYPE_UNIX_FD, &fd,
                               DBUS_TYPE_UINT16, &write_io.mtu,
                               DBUS_TYPE_INVALID) == false)) {
        fprintf(stderr, "Invalid AcquireNotify response\n");
        return;
    }

    fprintf(stderr, "AcquireNotify success: fd %d MTU %u\n", fd, notify_io.mtu);

    write_io.io = pipe_io_new(fd, NULL);

    if (write_io.cb != NULL) {
        (write_io.cb)(fd);
    }
}

void bluez_acquire_write(GattClientCallback cb) {
    const char *iface;
    GDBusProxy *proxy = characteristicWr;

    iface = g_dbus_proxy_get_interface(proxy);

    if (strcmp(iface, "org.bluez.GattCharacteristic1")) {
        fprintf(stderr, "Unable to acquire write: %s not a"
                        " characteristic\n",
                g_dbus_proxy_get_path(proxy));
        return;
    }

    if (g_dbus_proxy_method_call(proxy, "AcquireWrite", acquire_setup,
                                 acquire_write_reply, NULL, NULL) == FALSE) {
        fprintf(stderr, "Failed to AcquireWrite\n");
        return;
    }

    write_io.proxy = proxy;
    write_io.cb = cb;
}

void bluez_set_read_cb(ReadCallback cb) {
    notify_cb = cb;
}

static const char *proxy_address(GDBusProxy *proxy) {
    DBusMessageIter iter;
    const char *addr;

    if (!g_dbus_proxy_get_property(proxy, "Address", &iter))
        return NULL;

    dbus_message_iter_get_basic(&iter, &addr);

    return addr;
}

static void disconn_reply(DBusMessage *message, void *user_data) {
    GDBusProxy *proxy = user_data;
    DBusError error;

    dbus_error_init(&error);

    if (dbus_set_error_from_message(&error, message) == TRUE) {
        bt_shell_printf("Failed to disconnect: %s\n", error.name);
        dbus_error_free(&error);
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_printf("Successful disconnected\n");

    if (proxy == default_dev)
        set_default_device(NULL, NULL);

    return bt_shell_noninteractive_quit(EXIT_SUCCESS);
}

void cmd_disconn() {
    GDBusProxy *proxy;

    proxy = default_dev;
    if (!proxy)
        return bt_shell_noninteractive_quit(EXIT_FAILURE);

    if (g_dbus_proxy_method_call(proxy, "Disconnect", NULL, disconn_reply,
                                 proxy, NULL) == FALSE) {
        bt_shell_printf("Failed to disconnect\n");
        return bt_shell_noninteractive_quit(EXIT_FAILURE);
    }

    bt_shell_printf("Attempting to disconnect from %s\n",
                    proxy_address(proxy));
}

int bluez_slave_init(GDBusClientAppData data) {
    printf("---> %s:%d, bluez init acted as: salve pattern\n", __FUNCTION__, __LINE__);

    GDBusClient *client;
    guint signal;

    signal = setup_signalfd();
    if (signal == 0)
        return -errno;

    dbus_conn = g_dbus_setup_bus(DBUS_BUS_SYSTEM, NULL, NULL);

    main_loop = g_main_loop_new(NULL, FALSE);

    g_dbus_attach_object_manager(dbus_conn);
    memcpy(service_uuid, data.service_uuid, strlen(data.service_uuid));
    memcpy(notify_uuid, data.notify_uuid, strlen(data.notify_uuid));
    memcpy(write_uuid, data.notify_uuid, strlen(data.notify_uuid));
    cmd_create_gatt_service(data.service_uuid, data.notify_uuid, LD_NET_CFG_NOTIFY_RW_DESC_UUID, data.write_uuid, LD_NET_CFG_WRITE_RW_DESC_UUID);

    client = g_dbus_client_new(dbus_conn, "org.bluez", "/");

    // 设置回调函数
    btClient = data;

    g_dbus_client_set_proxy_handlers(client, slave_proxy_added, proxy_removed, property_changed, NULL);
    g_dbus_client_set_ready_watch(client, slave_client_ready, NULL);

    g_main_loop_run(main_loop);

    // 线程结束后，回收资源
    g_dbus_client_unref(client);
    g_source_remove(signal);
    g_slist_free_full(main_services, g_free);
    dbus_connection_unref(dbus_conn);

    printf("---> %s:%d, exit\n", __FUNCTION__, __LINE__);
    return 0;
}

int bluez_slave_uninit() {
    printf("---> %s:%d\n", __FUNCTION__, __LINE__);

    g_main_loop_quit(main_loop);
    return 0;
}