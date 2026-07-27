#include "ble_package_processor.h"
#include "ble_crypto_aes128.h"
#include "ble_crypto_null.h"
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
    : aes_crypto_(std::make_unique<Aes128EcbCrypto>()),
      null_crypto_(std::make_unique<NullBleCrypto>()) {
    SelfTest();
}

void BlePackageProcessor::ResetMode() {
    data_mode_ = BleDataMode::UNKNOWN;
}

BleCrypto* BlePackageProcessor::ActiveSendCrypto() const {
    switch (data_mode_) {
        case BleDataMode::LEGACY_AES:
            return aes_crypto_.get();
        case BleDataMode::SECURE_LINK:
            return null_crypto_.get();
        case BleDataMode::UNKNOWN:
        default:
            return (kDefaultMode == BleDataMode::LEGACY_AES) ? aes_crypto_.get() : null_crypto_.get();
    }
}

BleDataMode BlePackageProcessor::ActiveSendMode() const {
    return (data_mode_ != BleDataMode::UNKNOWN) ? data_mode_ : kDefaultMode;
}

void BlePackageProcessor::SelfTest() {
    // 固定测试向量分别自检两个 crypto
    uint8_t test_data[16] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
                             0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77};
    uint8_t original[16];
    memcpy(original, test_data, 16);

    // AES round-trip 自检
    aes_crypto_->Encrypt(test_data, 16);
    bool aes_active = (memcmp(test_data, original, 16) != 0);
    if (aes_active) {
        char hex[33] = {0};
        for (int i = 0; i < 16; i++) sprintf(hex + i * 2, "%02x", test_data[i]);
        aes_crypto_->Decrypt(test_data, 16);
        if (memcmp(test_data, original, 16) == 0) {
            LOGI("BlePackageProcessor self-test: AES-128 ECB ACTIVE, round-trip OK, ciphertext: %s", hex);
        } else {
            LOGE("BlePackageProcessor self-test: AES-128 ECB decrypt MISMATCH! data corrupted");
        }
    } else {
        LOGE("BlePackageProcessor self-test: AES crypto did NOT modify data!");
    }

    // Null 透传自检
    memcpy(test_data, original, 16);
    null_crypto_->Encrypt(test_data, 16);
    if (memcmp(test_data, original, 16) == 0) {
        LOGI("BlePackageProcessor self-test: Null crypto OK (plaintext pass-through, rely on link-layer AES-CCM)");
    } else {
        LOGE("BlePackageProcessor self-test: Null crypto BROKEN (modified data)!");
    }

    LOGI("BlePackageProcessor dual-stack ready, default send mode = %s",
         kDefaultMode == BleDataMode::LEGACY_AES ? "LEGACY_AES" : "SECURE_LINK");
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
    // 最小帧长：以无 CRC 的最短帧（10B 头 + 0 payload）为准，容收模式兼容带/不带 CRC 两种帧
    if (len < PACK_HEARD_LEN) {
        sprintf(err_buff, "data len is too short %d < %d", len, PACK_HEARD_LEN);
        err_msg = err_buff;
        return false;
    }

    // TODO: 校验数据头
    if ((uint8_t)data[0] != (uint8_t)0x55 || (uint8_t)data[1] != (uint8_t)0xaa) {
        sprintf(err_buff, "data head is not correct %02x %02x", (uint8_t)data[0], (uint8_t)data[1]);
        err_msg = err_buff;
        return false;
    }

    // 先读固定头里的权威长度字段 data_len（两协议版本都在偏移 6），用于下面确定性判定 CRC 是否存在
    uint8_t pack_type = (uint8_t)data[2];  // 包类型
    uint8_t pack_cmd = (uint8_t)data[3];   // 指令ID
    uint8_t pack_total = (uint8_t)data[4]; // 总包数
    uint8_t pack_id = (uint8_t)data[5];    // 包序号
    uint8_t data_len = (uint8_t)data[6];   // 加密后数据长度
    uint8_t data_len2 = (uint8_t)data[7];  // 加密前数据长度

    // 容收（tolerant）：用 data_len 自描述推 CRC 是否存在——确定性整数比对，非启发式探测。
    //   len == 头+data_len+2 → 带 CRC（老 App / mr527）：校验尾部 CRC
    //   len == 头+data_len   → 无 CRC（新 App / rk3576 安全连接）：跳过校验
    //   其余                 → 长度真不符，拒绝
    int len_no_crc = PACK_HEARD_LEN + data_len;
    int len_with_crc = len_no_crc + CRC_DATA_LEN;
    [[maybe_unused]] bool has_crc = false;   // 长度判定得出；加密模式据此独判（有 CRC ⟺ LEGACY_AES，见下方解密选模式）
    if (len == len_with_crc) {
        has_crc = true;
        uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)data, 2, len - 4);
        if (crc != ((uint16_t)data[len - 2] << 8) + (uint16_t)data[len - 1]) {
            sprintf(err_buff, "data crc is not correct %04x != %04x", crc, ((uint16_t)data[len - 2] << 8) + (uint16_t)data[len - 1]);
            err_msg = err_buff;
            return false;
        }
    } else if (len != len_no_crc) {
        sprintf(err_buff, "data len is not correct recv_len[%d] no_crc[%d] with_crc[%d]", len, len_no_crc, len_with_crc);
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

    // 应用层解密：按本连接数据模式选 crypto。
    // - data_len==0（ACK/空包）：无 payload，无需解密也无需判模式。
    // - 首包：以"CRC 有无 ⟺ 加密模式"独判（发送侧 BuildPacket 把 AES/补齐/CRC 三者绑在同一模式）：
    //   有 CRC → LEGACY_AES（AES 解密）；无 CRC → SECURE_LINK（明文）。
    uint8_t *payload = (uint8_t *)data + PACK_HEARD_LEN;
    if (data_len > 0) {
        BleCrypto *recv_crypto = nullptr;
#if defined(BLE_DISABLE_APP_ENCRYPT)
        // rk3576（安全连接平台）：应用层双栈，兼容旧 App（AES-128-ECB）与新 App（明文，依赖链路层 AES-CCM）。
        if (data_mode_ == BleDataMode::UNKNOWN) {
            data_mode_ = has_crc ? BleDataMode::LEGACY_AES : BleDataMode::SECURE_LINK;
            LOGI("BLE data-mode LOCKED: %s (cmd=0x%02x, by length)",
                 data_mode_ == BleDataMode::LEGACY_AES ? "LEGACY_AES" : "SECURE_LINK", pack_cmd);
        }
        recv_crypto = (data_mode_ == BleDataMode::LEGACY_AES) ? aes_crypto_.get() : null_crypto_.get();
#else
        // mr527（legacy 平台）：链路层开放、仅应用层 AES，所有客户端都发 AES，无需模式判定。
        recv_crypto = aes_crypto_.get();
#endif
        recv_crypto->Decrypt(payload, data_len);
    }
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
 * @brief 按分包序号确定性组装总包（清理由包序列驱动，不依赖超时）
 *
 * 规则：
 * - pack_id==1：权威会话起点，清空重建
 * - cmd/total 与缓存不一致：旧残留失效，以当前包为新会话起点重建
 * - 重复 pack_id：幂等忽略
 * - 其余：同会话新分包，追加
 *
 * @param ble_total_package
 * @param ble_package
 * @return true 已收齐；false 未收齐
 */
bool BlePackageProcessor::AllPacketsReceived(LDBleTotalPackage &ble_total_package, LDBleSubPackage &ble_package) {
    const LDBleHeader &h = ble_package.pack_header;

    if (h.pack_id == 1) {
        // 首包：权威会话起点，无条件重建
        ble_total_package.pack_cmd = h.pack_cmd;
        ble_total_package.pack_total = h.pack_total;
        ble_total_package.pack_type = h.pack_type;
        ble_total_package.data_map.clear();
        ble_total_package.data_map.emplace(h.pack_id, ble_package.pack_data);
    } else if (ble_total_package.pack_cmd != h.pack_cmd || ble_total_package.pack_total != h.pack_total) {
        // 元数据不一致：旧残留已失效，以当前包为新会话起点重建
        LOGD("pack meta changed, rebuild. cmd old:%02x new:%02x, total old:%d new:%d",
             ble_total_package.pack_cmd, h.pack_cmd, ble_total_package.pack_total, h.pack_total);
        ble_total_package.pack_cmd = h.pack_cmd;
        ble_total_package.pack_total = h.pack_total;
        ble_total_package.pack_type = h.pack_type;
        ble_total_package.data_map.clear();
        ble_total_package.data_map.emplace(h.pack_id, ble_package.pack_data);
    } else if (ble_total_package.data_map.count(h.pack_id) == 0) {
        // 同会话新分包：追加
        ble_total_package.data_map.emplace(h.pack_id, ble_package.pack_data);
    }
    // 其余情况为重复包，幂等忽略

    return ble_total_package.pack_total > 0 && ble_total_package.data_map.size() == ble_total_package.pack_total;
}

std::string BlePackageProcessor::BuildResponseCode(int code) {
    Json::Value root;
    root["code"] = code;
    return root.toStyledString().c_str();
}

// 单包打包
void BlePackageProcessor::BuildPacket(LDBleHeader &pack_header, const char *src_data, int src_offset, int src_len, LDBleSendPackage &pack_data) {
    memset(pack_data.data, 0, MAX_PACK_LEN);
    // 发送格式跟随本连接锁定的数据模式（与 ActiveSendCrypto / ActiveSendMode 同源），而非编译宏：
    //   LEGACY_AES（旧 App）：应用层 AES-128-ECB → 负载 16 字节补齐 + 帧尾 CRC16
    //   SECURE_LINK（新 App）：无应用层加密 → 不补齐、不带 CRC（依赖链路层 AES-CCM）
    // 同一份固件即可兼容新旧 App：上行帧的补齐/CRC 与首包探测锁定的模式保持一致。
    // 注：补齐必须与 AES 同源——AES-ECB 按 16 字节块运算，LEGACY_AES 下若不补齐会导致 AES 对齐错误。
    const bool legacy = (ActiveSendMode() == BleDataMode::LEGACY_AES);
    uint8_t data_len = legacy ? ((src_len % 16 == 0) ? src_len : (src_len + 16 - src_len % 16)) : src_len;
    uint8_t data_len2 = src_len;
    // 帧总长 = 头(10) + 负载；LEGACY_AES 再含 2 字节 CRC 尾
    uint8_t cur_pack_total_len = PACK_HEARD_LEN + data_len + (legacy ? CRC_DATA_LEN : 0);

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
        // 应用层加密：跟随本连接数据模式（未锁定用编译期默认 kDefaultMode）
        ActiveSendCrypto()->Encrypt((uint8_t *)pack_data.data + PACK_HEARD_LEN, data_len);
    }

    // CRC 尾：仅 LEGACY_AES（旧 App）附带；SECURE_LINK 由链路层 AES-CCM 保护完整性，不带应用层 CRC
    if (legacy) {
        uint16_t crc = CRC16_Cal(0xFFFF, (uint8_t *)(pack_data.data), 2, cur_pack_total_len - 4);
        pack_data.data[cur_pack_total_len - 2] = (char)((crc >> 8) & 0x00ff);
        pack_data.data[cur_pack_total_len - 1] = (char)(crc & 0x00ff);
    }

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
