/**
 * @file ble_crypto_aes128.cpp
 * @brief AES-128 ECB 加密实现
 *
 * 逻辑原样迁移自 BlePackageProcessor::AES_ENCRYPT / AES_DECRYPT，
 * 仅将方法签名适配 BleCrypto 接口。
 */

#include "ble_crypto_aes128.h"
#include "ld_ble_protocol.h"
#include "aes128.h"

// uint8_t y[4] -> uint32_t x
#define BLE_CRYPTO_LOAD32H(x, y)                                                                  \
    do { (x) = ((uint32_t)((y)[0] & 0xff) << 24) | ((uint32_t)((y)[1] & 0xff) << 16) | \
               ((uint32_t)((y)[2] & 0xff) << 8) | ((uint32_t)((y)[3] & 0xff)); } while (0)

// uint32_t x -> uint8_t y[4]
#define BLE_CRYPTO_STORE32H(x, y)                          \
    do {                                        \
        (y)[0] = (uint8_t)(((x) >> 24) & 0xff); \
        (y)[1] = (uint8_t)(((x) >> 16) & 0xff); \
        (y)[2] = (uint8_t)(((x) >> 8) & 0xff);  \
        (y)[3] = (uint8_t)((x) & 0xff);         \
    } while (0)

void Aes128EcbCrypto::Encrypt(uint8_t *data, int len) {
    if (len % 16 != 0) {
        return;
    }

    uint32_t aes_key[AES_KEY_SIZE] = {AES_KEY};
    uint32_t exp_Key[AES_EXPKEY_SIZE] = {0};
    AES_keyschedule_enc(aes_key, exp_Key);

    for (int i = 0; i < len; i += 16) {
        uint32_t aes_in[4] = {0};
        for (int n = 0; n < 4; n++) {
            BLE_CRYPTO_LOAD32H(*(aes_in + n), data + i + 4 * n);
        }

        uint32_t aes_out[4] = {0};
        AES_encrypt((uint32_t *)&aes_in, (uint32_t *)&aes_out, exp_Key);

        for (int m = 0; m < 4; m++) {
            BLE_CRYPTO_STORE32H(*(aes_out + m), data + i + 4 * m);
        }
    }
}

void Aes128EcbCrypto::Decrypt(uint8_t *data, int len) {
    if (len % 16 != 0) {
        return;
    }

    uint32_t aes_key[AES_KEY_SIZE] = {AES_KEY};
    uint32_t exp_Key[AES_EXPKEY_SIZE] = {0};
    AES_keyschedule_dec(aes_key, exp_Key);

    for (int i = 0; i < len; i += 16) {
        uint32_t aes_in[4] = {0};
        for (int n = 0; n < 4; n++) {
            BLE_CRYPTO_LOAD32H(*(aes_in + n), data + i + 4 * n);
        }

        uint32_t aes_out[4] = {0};
        AES_decrypt((uint32_t *)&aes_in, (uint32_t *)&aes_out, exp_Key);

        for (int m = 0; m < 4; m++) {
            BLE_CRYPTO_STORE32H(*(aes_out + m), data + i + 4 * m);
        }
    }
}
