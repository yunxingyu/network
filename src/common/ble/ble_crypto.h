/**
 * @file ble_crypto.h
 * @brief BLE 应用层加密接口（Strategy 模式）
 *
 * 提供可插拔的加密策略：
 * - Aes128EcbCrypto: 旧项目使用，AES-128 ECB 加密
 * - NullBleCrypto:   新项目使用，空操作（依赖链路层 AES-CCM）
 */

#pragma once

#include <cstdint>
#include <memory>

class BleCrypto {
public:
    virtual ~BleCrypto() = default;

    /**
     * @brief 原地加密数据
     * @param data 数据缓冲区
     * @param len  数据长度（必须为 16 的整数倍，否则由实现决定行为）
     */
    virtual void Encrypt(uint8_t *data, int len) = 0;

    /**
     * @brief 原地解密数据
     * @param data 数据缓冲区
     * @param len  数据长度（必须为 16 的整数倍，否则由实现决定行为）
     */
    virtual void Decrypt(uint8_t *data, int len) = 0;
};
