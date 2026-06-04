#include "ble_package_processor.h"
#include "ble_crypto_aes128.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"

// --------------------------------------------------------------
//                          CRC16校验
// --------------------------------------------------------------
static const uint8_t chCRCHTalbe[] = // CRC 校验数组
    {0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
     0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1,
     0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
     0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
     0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1,
     0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
     0x00, 0xC1, 0x81, 0x40};

static const uint8_t chCRCLTalbe[] = // CRC 校验数组
    {0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06, 0x07, 0xC7, 0x05, 0xC5, 0xC4, 0x04, 0xCC, 0x0C,
     0x0D, 0xCD, 0x0F, 0xCF, 0xCE, 0x0E, 0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09, 0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9,
     0x1B, 0xDB, 0xDA, 0x1A, 0x1E, 0xDE, 0xDF, 0x1F, 0xDD, 0x1D, 0x1C, 0xDC, 0x14, 0xD4, 0xD5, 0x15, 0xD7, 0x17,
     0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3, 0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3, 0xF2, 0x32,
     0x36, 0xF6, 0xF7, 0x37, 0xF5, 0x35, 0x34, 0xF4, 0x3C, 0xFC, 0xFD, 0x3D, 0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A,
     0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38, 0x28, 0xE8, 0xE9, 0x29, 0xEB, 0x2B, 0x2A, 0xEA, 0xEE, 0x2E, 0x2F, 0xEF,
     0x2D, 0xED, 0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26, 0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21,
     0x20, 0xE0, 0xA0, 0x60, 0x61, 0xA1, 0x63, 0xA3, 0xA2, 0x62, 0x66, 0xA6, 0xA7, 0x67, 0xA5, 0x65, 0x64, 0xA4,
     0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F, 0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB, 0x69, 0xA9, 0xA8, 0x68, 0x78, 0xB8,
     0xB9, 0x79, 0xBB, 0x7B, 0x7A, 0xBA, 0xBE, 0x7E, 0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
     0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71, 0x70, 0xB0, 0x50, 0x90, 0x91, 0x51, 0x93, 0x53,
     0x52, 0x92, 0x96, 0x56, 0x57, 0x97, 0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C, 0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E,
     0x5A, 0x9A, 0x9B, 0x5B, 0x99, 0x59, 0x58, 0x98, 0x88, 0x48, 0x49, 0x89, 0x4B, 0x8B, 0x8A, 0x4A, 0x4E, 0x8E,
     0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C, 0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42, 0x43, 0x83,
     0x41, 0x81, 0x80, 0x40};

static uint16_t CRC16_Cal(uint16_t inital, const uint8_t *pchMsg, int32_t offset, uint16_t wDataLen) {
    uint8_t chCRCHi = (inital >> 8);
    uint8_t chCRCLo = (inital & 0xff);
    uint16_t wIndex;
    pchMsg += offset;
    while (wDataLen--) {
        wIndex = chCRCLo ^ *pchMsg++;
        chCRCLo = chCRCHi ^ chCRCHTalbe[wIndex];
        chCRCHi = chCRCLTalbe[wIndex];
    }
    return ((chCRCHi << 8) | chCRCLo);
}

BlePackageProcessor::BlePackageProcessor()
    : crypto_(std::make_unique<Aes128EcbCrypto>()) {
    SelfTest();
}

BlePackageProcessor::BlePackageProcessor(std::unique_ptr<BleCrypto> crypto)
    : crypto_(std::move(crypto)) {
    SelfTest();
}

void BlePackageProcessor::SelfTest() {
    // 使用一段固定的测试数据进行加密/解密自检
    uint8_t test_data[16] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
                             0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77};
    uint8_t original[16];
    memcpy(original, test_data, 16);

    crypto_->Encrypt(test_data, 16);

    bool encrypted = (memcmp(test_data, original, 16) != 0);

    if (encrypted) {
        // 数据被修改 → 确认是 AES 加密器
        char hex[33] = {0};
        for (int i = 0; i < 16; i++) sprintf(hex + i * 2, "%02x", test_data[i]);
        LOGI("BlePackageProcessor self-test: AES-128 ECB encryption ACTIVE, ciphertext: %s", hex);

        // 解密验证 round-trip
        crypto_->Decrypt(test_data, 16);
        if (memcmp(test_data, original, 16) == 0) {
            LOGI("BlePackageProcessor self-test: AES decrypt OK, round-trip verified");
        } else {
            LOGE("BlePackageProcessor self-test: AES decrypt MISMATCH! data corrupted");
        }
    } else {
        // 数据未被修改 → NullBleCrypto（明文透传）
        LOGI("BlePackageProcessor self-test: app-layer encryption DISABLED (plaintext pass-through, rely on link-layer AES-CCM)");
    }
}

BlePackageProcessor::~BlePackageProcessor() {}

bool BlePackageProcessor::IsAckPack(LDBleSubPackage &ble_package) {
    return ble_package.pack_header.pack_type == PACKAGE_TYPE_ACK_CTL;
}

// 单包数据解析数据
bool BlePackageProcessor::ParseData(uint8_t *data, int len, LDBleSubPackage &ble_package, std::string &err_msg) {
    // LOGI("AES-128 ORIGIN data:==========");
    // for (int i = 0; i < len; i++)
    // {
    //     printf("0x%02x, ", (uint8_t)(*(data + i)));
    // }
    // printf("\n");

    char err_buff[256] = {0};
    if (len < MIN_PACK_LEN) {
        sprintf(err_buff, "data len is too short %d < 12", len);
        err_msg = err_buff;
        return false;
    }

    // TODO: 校验数据头
    if ((uint8_t)data[0] != (uint8_t)0x55 || (uint8_t)data[1] != (uint8_t)0xaa) {
        sprintf(err_buff, "data head is not correct %02x %02x", (uint8_t)data[0], (uint8_t)data[1]);
        err_msg = err_buff;
        return false;
    }

    // TODO: 校验数据尾
    uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)data, 2, len - 4);
    if (crc != ((uint16_t)data[len - 2] << 8) + (uint16_t)data[len - 1]) {
        sprintf(err_buff, "data crc is not correct %04x != %04x", crc, ((uint16_t)data[len - 2] << 8) + (uint16_t)data[len - 1]);
        err_msg = err_buff;
        return false;
    }

    uint8_t pack_type = (uint8_t)data[2];  // 包类型
    uint8_t pack_cmd = (uint8_t)data[3];   // 指令ID
    uint8_t pack_total = (uint8_t)data[4]; // 总包数
    uint8_t pack_id = (uint8_t)data[5];    // 包序号
    uint8_t data_len = (uint8_t)data[6];   // 加密后数据长度
    uint8_t data_len2 = (uint8_t)data[7];  // 加密前数据长度

    // TODO: 校验数据长度
    if (len != MIN_PACK_LEN + data_len) {
        sprintf(err_buff, "data len is not correct recv_len[%d] != pack_len[%d]", len, MIN_PACK_LEN + data_len);
        err_msg = err_buff;
        return false;
    }

    if (data_len2 > data_len) {
        sprintf(err_buff, "data len is not correct data_len2[%d] > data_len[%d]", data_len2, data_len);
        err_msg = err_buff;
        return false;
    }

    // TODO: 校验数据包序号
    if (pack_id > pack_total) {
        sprintf(err_buff, "data pack_id is not correct pack_id[%d] > pack_total[%d]", pack_id, pack_total);
        err_msg = err_buff;
        return false;
    }

    // TODO: AES-128 解密
    crypto_->Decrypt((uint8_t *)data + PACK_HEARD_LEN, data_len);
    // LOGI("AES-128 decrypt data:==========");
    // for (int i = 0; i < len; i++)
    // {
    //     printf("0x%02x, ", (uint8_t)(*(data + i)));
    // }
    // printf("\n");

    // TODO: 存储数据包
    LDBleHeader pack_header;
    pack_header.pack_type = pack_type;
    pack_header.pack_cmd = pack_cmd;
    pack_header.pack_total = pack_total;
    pack_header.pack_id = pack_id;

    ble_package.pack_header = pack_header;
    memcpy(ble_package.pack_data.data, (char *)data + PACK_HEARD_LEN, data_len2);
    ble_package.pack_data.data_len = data_len2;

    return true;
}

/**
 * @brief 将对包进行组装
 * @param ble_total_package
 * @param ble_package
 * @return true 是否接收到完整的包
 * @return false
 */
bool BlePackageProcessor::AllPacketsReceived(LDBleTotalPackage &ble_total_package, LDBleSubPackage &ble_package) {
    if (ble_package.pack_header.pack_id == 1) {
        // 载入数据包
        ble_total_package.pack_cmd = ble_package.pack_header.pack_cmd;
        ble_total_package.pack_total = ble_package.pack_header.pack_total;
        ble_total_package.pack_type = ble_package.pack_header.pack_type;
        ble_total_package.data_map.clear();
        ble_total_package.data_map.emplace(ble_package.pack_header.pack_id, ble_package.pack_data);

        // LOGD("start first pack data, pack_cmd = %02x, pack_total = %d", ble_package.pack_header.pack_cmd, ble_package.pack_header.pack_total);
    } else {
        if (ble_package.pack_header.pack_cmd != ble_total_package.pack_cmd) {
            LOGD("pack_cmd is not same, old_cmd = %02x, new_cmd = %02x", ble_total_package.pack_cmd, ble_package.pack_header.pack_cmd);
            return false;
        }

        if (ble_package.pack_header.pack_total != ble_total_package.pack_total) {
            LOGD("pack_total is not same, old_total = %d, new_total = %d", ble_total_package.pack_total, ble_package.pack_header.pack_total);
            return false;
        }
        ble_total_package.data_map.emplace(ble_package.pack_header.pack_id, ble_package.pack_data);
    }

    if (ble_total_package.pack_total == ble_total_package.data_map.size()) {
        return true;
    }

    return false;
}

std::string BlePackageProcessor::BuildResponseCode(int code) {
    Json::Value root;
    root["code"] = code;
    return root.toStyledString().c_str();
}

// 单包打包
void BlePackageProcessor::BuildPacket(LDBleHeader &pack_header, const char *src_data, int src_offset, int src_len, LDBleSendPackage &pack_data) {
    memset(pack_data.data, 0, MAX_PACK_LEN);
    // 数据16字节对齐
    uint8_t data_len = (src_len % 16 == 0) ? src_len : (src_len + 16 - src_len % 16);
    uint8_t data_len2 = src_len;
    uint8_t cur_pack_total_len = MIN_PACK_LEN + data_len;

    pack_data.data_len = cur_pack_total_len;

    // 数据组包
    pack_data.data[0] = (char)0x55;
    pack_data.data[1] = (char)0xaa;
    pack_data.data[2] = (char)pack_header.pack_type;
    pack_data.data[3] = (char)pack_header.pack_cmd;
    pack_data.data[4] = (char)pack_header.pack_total;
    pack_data.data[5] = (char)pack_header.pack_id;
    pack_data.data[6] = (char)data_len;
    pack_data.data[7] = (char)data_len2;
    pack_data.data[8] = (char)0x00;
    pack_data.data[9] = (char)0x00;

    // AES_加密
    if (src_len != 0) {
        // 数据拷贝
        memcpy(pack_data.data + PACK_HEARD_LEN, src_data + src_offset, src_len);
        // LOGW("len[%d]: %d %d %d %d %d %d %d %d %d %d %s", src_len, pack_data.data[0],pack_data.data[1],pack_data.data[2],pack_data.data[3],pack_data.data[4], 
        //     pack_data.data[5],pack_data.data[6],pack_data.data[7],pack_data.data[8],pack_data.data[9],pack_data.data + PACK_HEARD_LEN);
        // AES加密
        crypto_->Encrypt((uint8_t *)pack_data.data + PACK_HEARD_LEN, data_len);
    }

    // 校验和
    uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)(pack_data.data), 2, cur_pack_total_len - 4);
    // char msg_buff[64];
    // sprintf(msg_buff, "data crc is %04x", crc);
    // LOGD("%s", msg_buff);

    pack_data.data[cur_pack_total_len - 2] = (char)((crc >> 8) & 0x00ff);
    pack_data.data[cur_pack_total_len - 1] = (char)(crc & 0x00ff);

    return;
}

// 总包加载
bool BlePackageProcessor::BuildAllPacket(const char *data, int len, uint8_t pack_type, uint8_t pack_cmd, std::vector<LDBleSendPackage> &data_vec) {
    if (len > MAX_PACK_DATA_LEN * 255) {
        LOGE("data len is too long, len = %d", len);
        return false;
    }

    uint8_t total_cnt = (len / MAX_PACK_DATA_LEN) + ((len % MAX_PACK_DATA_LEN) == 0 ? 0 : 1);
    LOGD("BlePackageProcessor::BuildAllPacket total_cnt[%u], len = %d",total_cnt,len);
    for (uint8_t i = 0; i < total_cnt; i++) {

        LDBleHeader pack_header;
        pack_header.pack_type   = pack_type;
        pack_header.pack_cmd    = pack_cmd;
        pack_header.pack_total  = total_cnt;
        pack_header.pack_id     = (i + 1);

        uint8_t data_len = (i == total_cnt - 1) ? (len - i * MAX_PACK_DATA_LEN) : MAX_PACK_DATA_LEN;

        LDBleSendPackage pack_data;
        BuildPacket(pack_header, data, i * MAX_PACK_DATA_LEN, data_len, pack_data);
        data_vec.push_back(pack_data);
    }

    return true;
}
