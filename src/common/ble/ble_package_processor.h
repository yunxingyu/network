/**
 * @file ble_package_processor.h
 * @author zhoukanghua (zhoukanghua@ldrobot.com)
 * @brief 蓝牙数据处理（封装解析校验加密解密）
 * @version 0.1
 * @date 2024-11-08
 *
 * @copyright Copyright (c) 2024
 *
 */

#pragma once

#include "ld_ble_protocol.h"
#include "ble_crypto.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <iostream>
#include <memory>
#include "ld_log.h"

// 应用层数据模式：过渡兼容旧 App（应用层 AES-128-ECB）与新 App（应用层明文，依赖链路层 AES-CCM）。
// 连接初始为 UNKNOWN，由首包探测锁定；回复包跟随锁定模式；断连复位回 UNKNOWN。
enum class BleDataMode {
    UNKNOWN,         // 未锁定（连接初始 / 探测模糊）
    LEGACY_AES,      // 旧 App：应用层 AES-128-ECB
    SECURE_LINK,     // 新 App：应用层明文（依赖链路层 AES-CCM）
};

class BlePackageProcessor {
public:
    // 同时持有 AES / Null 两个 crypto；默认发送模式由编译宏 BLE_DISABLE_APP_ENCRYPT 决定
    BlePackageProcessor();
    ~BlePackageProcessor();

    /**
     * @brief 是否为ACK包
     * 
     * @param ble_package 
     * @return true 
     * @return false 
     */
    bool IsAckPack(LDBleSubPackage &ble_package);

    /**
     * @brief 单包数据解析数据
     * 
     * @param data 
     * @param len 
     * @param ble_package 
     * @param err_msg 
     * @return true 
     * @return false 
     */
    bool ParseData(uint8_t *data, int len, LDBleSubPackage &ble_package, std::string &err_msg);

    /**
     * @brief 将对包进行组装
     * 
     * @param ble_total_package 
     * @param ble_package 
     * @return true 
     * @return false 
     */
    bool AllPacketsReceived(LDBleTotalPackage &ble_total_package, LDBleSubPackage &ble_package);

    std::string BuildResponseCode(int code);

    /**
     * @brief 单包打包
     * 
     * @param pack_header 
     * @param src_data 
     * @param src_offset 
     * @param src_len 
     * @param pack_data 
     */
    void BuildPacket(LDBleHeader &pack_header, const char *src_data, int src_offset, int src_len, LDBleSendPackage &pack_data);

    /**
     * @brief 总包加载
     * 
     * @param data 
     * @param len 
     * @param pack_type 
     * @param pack_cmd 
     * @param data_vec 
     * @return true 
     * @return false 
     */
    bool BuildAllPacket(const char *data, int len, uint8_t pack_type, uint8_t pack_cmd, std::vector<LDBleSendPackage> &data_vec);

    /**
     * @brief 断连复位：清锁定的数据模式回到 UNKNOWN（由 BleClient::UpdateConnected(false) 调用）
     */
    void ResetMode();

    BleDataMode CurrentMode() const { return data_mode_; }

private:
    // 双 crypto 实例（连接生命周期内常驻，无运行期分配）
    std::unique_ptr<BleCrypto> aes_crypto_;
    std::unique_ptr<BleCrypto> null_crypto_;
    BleDataMode data_mode_ = BleDataMode::UNKNOWN;

    // 编译期默认模式（UNKNOWN / 探测模糊时回退），与平台原生加密策略一致
#if defined(BLE_DISABLE_APP_ENCRYPT)
    static constexpr BleDataMode kDefaultMode = BleDataMode::SECURE_LINK;
#else
    static constexpr BleDataMode kDefaultMode = BleDataMode::LEGACY_AES;
#endif

    /**
     * @brief 发送加密用的 active crypto（锁定跟随接收模式，未锁定用 kDefaultMode）
     */
    BleCrypto* ActiveSendCrypto() const;

    /**
     * @brief 发送数据模式（与 ActiveSendCrypto 同源）：锁定跟随接收模式，未锁定回退 kDefaultMode。
     *        BuildPacket 的负载补齐 / CRC 尾跟随此模式，保证上行帧格式与本连接锁定模式一致
     *        （LEGACY_AES=AES+16字节补齐+CRC16；SECURE_LINK=无加密+不补齐+无CRC），使同一份固件兼容新旧 App。
     */
    BleDataMode ActiveSendMode() const;

    /**
     * @brief 启动时对 AES / Null 两个 crypto 分别自检
     */
    void SelfTest();
};
