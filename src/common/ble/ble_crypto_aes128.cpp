/**
 * @file ble_crypto_aes128.cpp
 * @brief AES-128 ECB 加密实现
 *
 * 逻辑原样迁移自 BlePackageProcessor::AES_ENCRYPT / AES_DECRYPT，
 * 仅将方法签名适配 BleCrypto 接口。
 *
 * 注意：使用本地副本 ble_aes_encrypt / ble_aes_keyschedule 而非
 * libmpc 的 AES_encrypt，避免被 KVS 静态链接的 OpenSSL libcrypto.a
 * 中同名符号劫持（两函数签名不同：libmpc 用 uint32_t* expkey，
 * OpenSSL 用 AES_KEY 结构体，误用会导致 SIGSEGV）。
 */

#include "ble_crypto_aes128.h"
#include "ld_ble_protocol.h"

// ============================================================================
// 本地 AES-128 实现副本（来源：libs/libmpc/src/aes128.c，避免符号冲突）
// 使用 AES_IMPLEMENTATION=1（Sbox 查表版），不依赖外部符号。
// ============================================================================
namespace {

static const uint8_t kSbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5,
    0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0,
    0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc,
    0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a,
    0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0,
    0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b,
    0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85,
    0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5,
    0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17,
    0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88,
    0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c,
    0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9,
    0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6,
    0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e,
    0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94,
    0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68,
    0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16};

static const uint32_t kRcon[10] = {
    0x01000000, 0x02000000, 0x04000000, 0x08000000,
    0x10000000, 0x20000000, 0x40000000, 0x80000000,
    0x1b000000, 0x36000000};

#define BLE_BYTE0(x) ((x) >> 24)
#define BLE_BYTE1(x) (((x) >> 16) & 0xff)
#define BLE_BYTE2(x) (((x) >> 8) & 0xff)
#define BLE_BYTE3(x) ((x) & 0xff)
#define BLE_WORD8_TO_WORD32(b0, b1, b2, b3) \
    ((uint32_t)(b0) << 24 | (uint32_t)(b1) << 16 | (uint32_t)(b2) << 8 | (b3))
#define BLE_XTIME(x) ((((x) & 0x7f7f7f7f) << 1) ^ ((((x) & 0x80808080) >> 7) * 0x0000001b))
#define BLE_UPR(x, n) ((x) >> 8 * n) | ((x) << (32 - 8 * n))
#define BLE_FWD_MCOL(x) (BLE_XTIME(x) ^ (BLE_UPR((x ^ BLE_XTIME(x)), 3)) ^ (BLE_UPR(x, 2)) ^ (BLE_UPR(x, 1)))
#define BLE_ROT3(x) ((x << 8) | (x >> 24))

/// AES-128 密钥扩展（加密方向），与 libmpc AES_keyschedule_enc（AES_IMPLEMENTATION=1）逐行一致。
/// 使用累积 XOR 链：copy0 ^= SubWord(RotWord(copy3)) ^ Rcon；copy1 ^= copy0；copy2 ^= copy1；copy3 ^= copy2。
static void ble_aes_keyschedule(const uint32_t* key, uint32_t* expkey) {
    uint32_t* local_pointer = expkey;
    int i = 0;
    uint32_t copy0 = key[0];
    uint32_t copy1 = key[1];
    uint32_t copy2 = key[2];
    uint32_t copy3 = key[3];

    local_pointer[0] = copy0;
    local_pointer[1] = copy1;
    local_pointer[2] = copy2;
    local_pointer[3] = copy3;

    for (; i < 10;) {
        copy0 ^= BLE_WORD8_TO_WORD32(
                     kSbox[BLE_BYTE1(copy3)], kSbox[BLE_BYTE2(copy3)],
                     kSbox[BLE_BYTE3(copy3)], kSbox[BLE_BYTE0(copy3)]) ^
                 kRcon[i++];
        copy1 ^= copy0;
        copy2 ^= copy1;
        copy3 ^= copy2;
        local_pointer += 4;
        local_pointer[0] = copy0;
        local_pointer[1] = copy1;
        local_pointer[2] = copy2;
        local_pointer[3] = copy3;
    }
}

/// AES-128 单块加密（16 字节），与 libmpc AES_encrypt 完全一致（AES_IMPLEMENTATION=1）
/// 原始实现将 MixColumns 与 AddRoundKey 耦合在一行中，最后一轮的 SubBytes 作用于
/// MixColumns 的输出；本函数的轮结构需严格匹配该逻辑。
static void ble_aes_encrypt(const uint32_t* input, uint32_t* output,
                            const uint32_t* expkey) {
    const uint32_t* local_pointer = expkey;
    uint32_t s0 = input[0] ^ local_pointer[0];
    uint32_t s1 = input[1] ^ local_pointer[1];
    uint32_t s2 = input[2] ^ local_pointer[2];
    uint32_t s3 = input[3] ^ local_pointer[3];
    uint32_t t0, t1, t2, t3;
    int r = 10;

    local_pointer += 4;  // 第一轮密钥（expkey+4），置于循环外，与原始实现一致
    for (;;) {
        // SubBytes + ShiftRows（不含 AddRoundKey）
        t0 = BLE_WORD8_TO_WORD32(
                 kSbox[BLE_BYTE0(s0)], kSbox[BLE_BYTE1(s1)],
                 kSbox[BLE_BYTE2(s2)], kSbox[BLE_BYTE3(s3)]);
        t1 = BLE_WORD8_TO_WORD32(
                 kSbox[BLE_BYTE0(s1)], kSbox[BLE_BYTE1(s2)],
                 kSbox[BLE_BYTE2(s3)], kSbox[BLE_BYTE3(s0)]);
        t2 = BLE_WORD8_TO_WORD32(
                 kSbox[BLE_BYTE0(s2)], kSbox[BLE_BYTE1(s3)],
                 kSbox[BLE_BYTE2(s0)], kSbox[BLE_BYTE3(s1)]);
        t3 = BLE_WORD8_TO_WORD32(
                 kSbox[BLE_BYTE0(s3)], kSbox[BLE_BYTE1(s0)],
                 kSbox[BLE_BYTE2(s1)], kSbox[BLE_BYTE3(s2)]);
        // MixColumns + AddRoundKey 耦合（与原始实现 fwd_mcol(t)^lp[...] 一致）
        s0 = BLE_FWD_MCOL(t0) ^ local_pointer[0];
        s1 = BLE_FWD_MCOL(t1) ^ local_pointer[1];
        s2 = BLE_FWD_MCOL(t2) ^ local_pointer[2];
        s3 = BLE_FWD_MCOL(t3) ^ local_pointer[3];
        local_pointer += 4;
        if (--r == 1) break;
    }
    // 最后一轮：SubBytes + ShiftRows（作用于 MixColumns 输出 s）+ AddRoundKey
    // local_pointer 此时指向 expkey+40（最后一轮密钥）
    t0 = BLE_WORD8_TO_WORD32(kSbox[BLE_BYTE0(s0)], kSbox[BLE_BYTE1(s1)],
                              kSbox[BLE_BYTE2(s2)], kSbox[BLE_BYTE3(s3)]);
    t1 = BLE_WORD8_TO_WORD32(kSbox[BLE_BYTE0(s1)], kSbox[BLE_BYTE1(s2)],
                              kSbox[BLE_BYTE2(s3)], kSbox[BLE_BYTE3(s0)]);
    t2 = BLE_WORD8_TO_WORD32(kSbox[BLE_BYTE0(s2)], kSbox[BLE_BYTE1(s3)],
                              kSbox[BLE_BYTE2(s0)], kSbox[BLE_BYTE3(s1)]);
    t3 = BLE_WORD8_TO_WORD32(kSbox[BLE_BYTE0(s3)], kSbox[BLE_BYTE1(s0)],
                              kSbox[BLE_BYTE2(s1)], kSbox[BLE_BYTE3(s2)]);
    t0 ^= local_pointer[0];
    t1 ^= local_pointer[1];
    t2 ^= local_pointer[2];
    t3 ^= local_pointer[3];
    output[0] = t0;
    output[1] = t1;
    output[2] = t2;
    output[3] = t3;
}

// 逆 Sbox（用于解密密钥调度中解密的 InvMixColumns 步骤不再需要额外表：
// AES 解密密钥调度与加密完全相同，密钥扩展结果一致）。
static const uint8_t kInvSbox[256] = {
    0x52, 0x09, 0x6a, 0xd5, 0x30, 0x36, 0xa5, 0x38,
    0xbf, 0x40, 0xa3, 0x9e, 0x81, 0xf3, 0xd7, 0xfb,
    0x7c, 0xe3, 0x39, 0x82, 0x9b, 0x2f, 0xff, 0x87,
    0x34, 0x8e, 0x43, 0x44, 0xc4, 0xde, 0xe9, 0xcb,
    0x54, 0x7b, 0x94, 0x32, 0xa6, 0xc2, 0x23, 0x3d,
    0xee, 0x4c, 0x95, 0x0b, 0x42, 0xfa, 0xc3, 0x4e,
    0x08, 0x2e, 0xa1, 0x66, 0x28, 0xd9, 0x24, 0xb2,
    0x76, 0x5b, 0xa2, 0x49, 0x6d, 0x8b, 0xd1, 0x25,
    0x72, 0xf8, 0xf6, 0x64, 0x86, 0x68, 0x98, 0x16,
    0xd4, 0xa4, 0x5c, 0xcc, 0x5d, 0x65, 0xb6, 0x92,
    0x6c, 0x70, 0x48, 0x50, 0xfd, 0xed, 0xb9, 0xda,
    0x5e, 0x15, 0x46, 0x57, 0xa7, 0x8d, 0x9d, 0x84,
    0x90, 0xd8, 0xab, 0x00, 0x8c, 0xbc, 0xd3, 0x0a,
    0xf7, 0xe4, 0x58, 0x05, 0xb8, 0xb3, 0x45, 0x06,
    0xd0, 0x2c, 0x1e, 0x8f, 0xca, 0x3f, 0x0f, 0x02,
    0xc1, 0xaf, 0xbd, 0x03, 0x01, 0x13, 0x8a, 0x6b,
    0x3a, 0x91, 0x11, 0x41, 0x4f, 0x67, 0xdc, 0xea,
    0x97, 0xf2, 0xcf, 0xce, 0xf0, 0xb4, 0xe6, 0x73,
    0x96, 0xac, 0x74, 0x22, 0xe7, 0xad, 0x35, 0x85,
    0xe2, 0xf9, 0x37, 0xe8, 0x1c, 0x75, 0xdf, 0x6e,
    0x47, 0xf1, 0x1a, 0x71, 0x1d, 0x29, 0xc5, 0x89,
    0x6f, 0xb7, 0x62, 0x0e, 0xaa, 0x18, 0xbe, 0x1b,
    0xfc, 0x56, 0x3e, 0x4b, 0xc6, 0xd2, 0x79, 0x20,
    0x9a, 0xdb, 0xc0, 0xfe, 0x78, 0xcd, 0x5a, 0xf4,
    0x1f, 0xdd, 0xa8, 0x33, 0x88, 0x07, 0xc7, 0x31,
    0xb1, 0x12, 0x10, 0x59, 0x27, 0x80, 0xec, 0x5f,
    0x60, 0x51, 0x7f, 0xa9, 0x19, 0xb5, 0x4a, 0x0d,
    0x2d, 0xe5, 0x7a, 0x9f, 0x93, 0xc9, 0x9c, 0xef,
    0xa0, 0xe0, 0x3b, 0x4d, 0xae, 0x2a, 0xf5, 0xb0,
    0xc8, 0xeb, 0xbb, 0x3c, 0x83, 0x53, 0x99, 0x61,
    0x17, 0x2b, 0x04, 0x7e, 0xba, 0x77, 0xd6, 0x26,
    0xe1, 0x69, 0x14, 0x63, 0x55, 0x21, 0x0c, 0x7d};

#define BLE_INV_MCOL(x)                                         \
    ({                                                           \
        uint32_t f2 = BLE_XTIME(x);                              \
        uint32_t f4 = BLE_XTIME(f2);                             \
        uint32_t f8 = BLE_XTIME(f4);                             \
        (x) ^= f8;                                               \
        f2 ^= f4 ^ f8 ^ (BLE_UPR((f2 ^ (x)), 3)) ^              \
              (BLE_UPR((f4 ^ (x)), 2)) ^ (BLE_UPR((x), 1));     \
    })

/// AES-128 单块解密（16 字节），与 libmpc AES_decrypt 完全一致（AES_IMPLEMENTATION=1）
static void ble_aes_decrypt(const uint32_t* input, uint32_t* output,
                            const uint32_t* expkey) {
    const uint32_t* local_pointer = expkey + 40;
    uint32_t s0 = input[0] ^ local_pointer[0];
    uint32_t s1 = input[1] ^ local_pointer[1];
    uint32_t s2 = input[2] ^ local_pointer[2];
    uint32_t s3 = input[3] ^ local_pointer[3];
    uint32_t t0, t1, t2, t3;
    int r = 10;

    local_pointer -= 8;
    for (;;) {
        t0 = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s0)],
                                  kInvSbox[BLE_BYTE1(s3)],
                                  kInvSbox[BLE_BYTE2(s2)],
                                  kInvSbox[BLE_BYTE3(s1)]) ^
             local_pointer[4];
        t1 = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s1)],
                                  kInvSbox[BLE_BYTE1(s0)],
                                  kInvSbox[BLE_BYTE2(s3)],
                                  kInvSbox[BLE_BYTE3(s2)]) ^
             local_pointer[5];
        t2 = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s2)],
                                  kInvSbox[BLE_BYTE1(s1)],
                                  kInvSbox[BLE_BYTE2(s0)],
                                  kInvSbox[BLE_BYTE3(s3)]) ^
             local_pointer[6];
        t3 = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s3)],
                                  kInvSbox[BLE_BYTE1(s2)],
                                  kInvSbox[BLE_BYTE2(s1)],
                                  kInvSbox[BLE_BYTE3(s0)]) ^
             local_pointer[7];
        s0 = BLE_INV_MCOL(t0);
        s1 = BLE_INV_MCOL(t1);
        s2 = BLE_INV_MCOL(t2);
        s3 = BLE_INV_MCOL(t3);
        local_pointer -= 4;
        if (--r == 1) break;
    }

    // 显式使用 expkey[0-3] 作为最后一轮密钥，避免依赖 local_pointer
    // 负索引的未定义行为（原始代码依赖栈布局巧合，不同编译器/平台结果不同）。
    output[0] = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s0)],
                                     kInvSbox[BLE_BYTE1(s3)],
                                     kInvSbox[BLE_BYTE2(s2)],
                                     kInvSbox[BLE_BYTE3(s1)]) ^
                expkey[0];
    output[1] = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s1)],
                                     kInvSbox[BLE_BYTE1(s0)],
                                     kInvSbox[BLE_BYTE2(s3)],
                                     kInvSbox[BLE_BYTE3(s2)]) ^
                expkey[1];
    output[2] = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s2)],
                                     kInvSbox[BLE_BYTE1(s1)],
                                     kInvSbox[BLE_BYTE2(s0)],
                                     kInvSbox[BLE_BYTE3(s3)]) ^
                expkey[2];
    output[3] = BLE_WORD8_TO_WORD32(kInvSbox[BLE_BYTE0(s3)],
                                     kInvSbox[BLE_BYTE1(s2)],
                                     kInvSbox[BLE_BYTE2(s1)],
                                     kInvSbox[BLE_BYTE3(s0)]) ^
                expkey[3];
}

}  // namespace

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

    uint32_t aes_key[4] = {AES_KEY};
    uint32_t exp_Key[44] = {0};
    ble_aes_keyschedule(aes_key, exp_Key);

    for (int i = 0; i < len; i += 16) {
        uint32_t aes_in[4] = {0};
        for (int n = 0; n < 4; n++) {
            BLE_CRYPTO_LOAD32H(*(aes_in + n), data + i + 4 * n);
        }

        uint32_t aes_out[4] = {0};
        ble_aes_encrypt(aes_in, aes_out, exp_Key);

        for (int m = 0; m < 4; m++) {
            BLE_CRYPTO_STORE32H(*(aes_out + m), data + i + 4 * m);
        }
    }
}

void Aes128EcbCrypto::Decrypt(uint8_t *data, int len) {
    if (len % 16 != 0) {
        return;
    }

    uint32_t aes_key[4] = {AES_KEY};
    uint32_t exp_Key[44] = {0};
    ble_aes_keyschedule(aes_key, exp_Key);  // 加密/解密密钥扩展完全相同

    for (int i = 0; i < len; i += 16) {
        uint32_t aes_in[4] = {0};
        for (int n = 0; n < 4; n++) {
            BLE_CRYPTO_LOAD32H(*(aes_in + n), data + i + 4 * n);
        }

        uint32_t aes_out[4] = {0};
        ble_aes_decrypt(aes_in, aes_out, exp_Key);

        for (int m = 0; m < 4; m++) {
            BLE_CRYPTO_STORE32H(*(aes_out + m), data + i + 4 * m);
        }
    }
}
