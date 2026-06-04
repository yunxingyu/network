/**
 * @file ble_crypto_null.h
 * @brief BLE 应用层加密的空实现（新项目使用）
 *
 * encrypt/decrypt 均为空操作，数据原样透传。
 * 适用于已启用链路层 AES-CCM 加密的项目，避免双重加密的开销。
 */

#pragma once

#include "ble_crypto.h"

class NullBleCrypto : public BleCrypto {
public:
    void Encrypt(uint8_t * /*data*/, int /*len*/) override {}
    void Decrypt(uint8_t * /*data*/, int /*len*/) override {}
};
