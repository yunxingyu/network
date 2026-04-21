#pragma once

/**
 * @file ble_service.h
 * @author Young.Yang (yangxiaotao@ldrobot.com)
 * @brief 蓝牙服务类
 * @version 1.0
 * @date 2026-01-29
 * @copyright Copyright (c) 2026
 * 
 */
#if defined(PLATFORM_mr527)
#include <bt_manager.h>
#include "ble_sdk/mr527/gatt_service.h"
#define BLE_SERVICE GattServer::GetInstance()
#endif

#if defined(PLATFORM_rk3576)
#include "ble_sdk/rk3576/bt_manager.h"
#include "ble_sdk/rk3576/gatt_service.h"
#define BLE_SERVICE GattServer::GetInstance()
#endif