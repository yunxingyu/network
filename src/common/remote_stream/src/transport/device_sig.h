/**
 * @file device_sig.h
 * @brief 设备端凭证接口签名鉴权（LD-DEVICE-SIG-V1）。
 *        Agora Token / KVS WebRTC 凭证接口共用：用设备 AWS IoT 证书私钥
 *        （aws_mqtt.key）对 5 行待签串做 SHA-256 签名（RSA→PKCS#1 v1.5，
 *        EC→DER ECDSA），Base64 后与 sn/timestamp/nonce 组成请求体。
 *
 *        仅依赖 C++ 标准库 + OpenSSL libcrypto，不依赖任何厂商 SDK 头。
 * @version 0.1
 * @date 2026-12-16
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <string>

namespace remote_stream {

    /// 设备签名鉴权结果（请求体 4 字段中的 3 个动态值）
    struct DeviceSigInfo {
        int64_t timestamp{0}; // Unix 秒
        std::string nonce;    // 16 字节随机数 → 32 位小写 hex
        std::string signature; // 标准 Base64（含 = 填充，不换行）
    };

    /**
     * @brief 生成设备签名鉴权信息。
     *
     * @param key_path  设备证书私钥路径（AWS IoT MQTT 同一把 aws_mqtt.key）
     * @param sign_path 接口路由路径（不含网关前缀），必须为固定值：
     *                  "/device/agora/token" 或 "/device/kvs/webrtc/credentials"
     * @param sn        设备序列号
     * @param out       输出 timestamp / nonce / signature
     * @param err       失败原因（可空）
     * @return true 成功
     */
    bool BuildDeviceSig(const std::string &key_path,
                        const std::string &sign_path,
                        const std::string &sn,
                        DeviceSigInfo *out, std::string *err);

    /**
     * @brief 生成设备端凭证接口请求体（仅 4 字段，后台会拒绝任何额外字段）：
     *        {"sn":"...","timestamp":<数字>,"nonce":"...","signature":"..."}
     *
     * @return true 成功
     */
    bool BuildDeviceAuthBody(const std::string &key_path,
                             const std::string &sign_path,
                             const std::string &sn,
                             std::string *body_json, std::string *err);

    /// 设备端签名待签路径常量（不得带网关前缀 /api/dev 等）
    constexpr const char *kSignPathAgoraToken = "/device/agora/token";
    constexpr const char *kSignPathKvsCredential = "/device/kvs/webrtc/credentials";

} // namespace remote_stream
