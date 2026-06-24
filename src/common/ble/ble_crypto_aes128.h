/**
 * @file ble_crypto_aes128.h
 * @brief AES-128 ECB 加密实现（从 BlePackageProcessor 提取）
 *
 * 使用硬编码密钥（ld_ble_protocol.h 中的 AES_KEY 宏），
 * 纯 ECB 模式，无 IV，每 16 字节独立加密/解密。
 */

#pragma once

#include "ble_crypto.h"

class Aes128EcbCrypto : public BleCrypto {
public:
    void Encrypt(uint8_t *data, int len) override;
    void Decrypt(uint8_t *data, int len) override;
};
