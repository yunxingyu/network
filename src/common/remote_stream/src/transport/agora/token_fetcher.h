/**
 * @file token_fetcher.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 声网 Token 拉取（Pull 模式）：设备 HTTP POST → Token 服务 → 新 token。
 *        纯 C++ 标准库 + 原生 socket 实现，零外部依赖（与 local_http_signaler 同级）。
 *
 *        设备端鉴权：LD-DEVICE-SIG-V1（用设备证书私钥 aws_mqtt.key 签名），
 *        请求体仅 4 字段 {"sn","timestamp","nonce","signature"}，见 device_sig.h。
 * @version 0.2
 * @date 2026-12-16
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <string>

namespace remote_stream {

    struct TokenFetchRequest {
        std::string server_url; // Token 服务地址（http://host:port/path）
        std::string sn;         // 设备序列号（req.sn）
        std::string key_path;   // 设备证书私钥路径（aws_mqtt.key，签名用）
    };

    /// 声网设备端 Token 接口响应（data 字段）
    struct AgoraTokenResponse {
        std::string token;        // AccessToken2，同时用于 RTC joinChannel 和 RTM login
        std::string channel_name; // RTC 频道名（服务端生成，固定为设备 SN）
        std::string uid;          // RTC 用户 ID（服务端生成，固定为 "0"）
        std::string rtm_user_id;  // RTM 登录用户 ID（服务端生成，固定为设备 SN）
        int64_t expires_at{0};    // 过期 Unix 秒时间戳（0=未知）
        int expires_in{0};        // 有效期秒数
    };

    /**
     * @brief 向 Token 服务拉取新的声网 RTC+RTM 融合 Token。
     *
     * 行为：
     *  1. 解析 server_url（仅支持 http://host:port/path，不支持 https）
     *  2. 生成设备签名鉴权请求体（LD-DEVICE-SIG-V1，签名路径 /device/agora/token）
     *  3. TCP connect，POST JSON 请求
     *  4. 读取 JSON 响应，提取 data 下的 token/channel_name/uid/rtm_user_id/
     *     expires_in/expires_at（不打印 token 明文）
     *
     * 返回的 Token 为 Agora AccessToken2 (007) 格式，同时具备 RTC 和 RTM 权限，
     * 可直接用于 RTC joinChannel 和 RTM login，无需拆分。
     *
     * 线程安全：本函数可能在主循环线程调用（同步阻塞），不在 SDK 回调线程。
     *
     * @param req 请求参数
     * @param out 响应结果
     * @param timeout_ms 连接+读取超时（毫秒），默认 5000
     * @return 0 成功；<0 失败（-1 参数/签名/URL，-2 网络/HTTP，-3 服务端返回错误，
     *         -4 响应解析失败）
     */
    int FetchAgoraToken(const TokenFetchRequest &req, AgoraTokenResponse *out,
                        int timeout_ms = 5000);

} // namespace remote_stream
