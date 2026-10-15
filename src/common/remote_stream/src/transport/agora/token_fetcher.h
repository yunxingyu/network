/**
 * @file token_fetcher.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 声网 Token 拉取（Pull 模式）：设备 HTTP POST → Token 服务 → 新 token。
 *        纯 C++ 标准库 + 原生 socket 实现，零外部依赖（与 local_http_signaler 同级）。
 * @version 0.1
 * @date 2026-08-05
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <string>

namespace remote_stream {

    struct TokenFetchRequest {
        std::string server_url;   // Token 服务地址
        std::string sn;           // 设备序列号（req.sn）
        std::string channel_name; // RTC 频道名（可选，默认使用 sn）
        std::string uid;          // RTC 用户 ID（可选，默认 "0" 由 Agora 分配）
        std::string rtm_user_id;  // RTM 登录用户 ID（可选，默认使用 sn）
    };

    /**
     * @brief 向 Token 服务拉取新的声网 RTC+RTM 融合 Token。
     *
     * 行为：
     *  1. 解析 server_url（仅支持 http://host:port/path，不支持 https）
     *  2. 生成 verification_token = md5(sn + timestamp) + timestamp
     *  3. TCP connect，POST JSON 请求 {"sn":"...", "verification_token":"..."}
     *  4. 读取 JSON 响应，提取 data.token 字段
     *
     * 返回的 Token 为 Agora AccessToken2 (007) 格式，同时具备 RTC 和 RTM 权限，
     * 可直接用于 RTC joinChannel 和 RTM login，无需拆分。
     *
     * 线程安全：本函数可能在主循环线程调用（同步阻塞），不在 SDK 回调线程。
     *
     * @param req 请求参数
     * @param timeout_ms 连接+读取超时（毫秒），默认 5000
     * @return 新 token 字符串；失败返回空字符串
     */
    std::string FetchAgoraToken(const TokenFetchRequest &req, int timeout_ms = 5000);

} // namespace remote_stream
