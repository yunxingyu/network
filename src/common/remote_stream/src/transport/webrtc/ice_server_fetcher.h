/**
 * @file ice_server_fetcher.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 从信令服务器 GET /ice-servers 拉取 ICE 配置（STUN + 带 5min REST 凭证的
 *        TURN/turns）。self_webrtc 跨网后端用：两端对称 NAT/CGNAT 时 P2P 打不通，靠 TURN
 *        relay 兜底。同时支持 https（TLS 校验，默认 makerzoon）与 http（无 TLS，ldrobot 等）。
 *
 *        实现要点（见 .cpp）：
 *        - 手写 OpenSSL HTTPS GET（已链接、无新依赖，对齐 LocalHttpSignaler 手写风格）；
 *        - 显式加载 /etc/ssl/certs/ca-certificates.crt 验证证书，**规避交叉编译 OpenSSL
 *          openssldir 指向构建机路径**导致的 unknown CA（不再依赖 SSL_CERT_FILE env）；
 *        - 响应 JSON 复用 minijson.h 解析。
 * @version 0.1
 * @date 2026-07-11
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <string>
#include <vector>

#include "transport_config.h" // IceServerCfg

namespace remote_stream {

    /// GET url 拉取 {iceServers:[...], ttl} 返回 ICE 配置；url 可为 http 或 https。
    /// 失败（网络/超时/TLS/解析）返回空 vector，调用方退回 yaml 静态 stun/turn。
    /// @param https_url 如 "https://signal.makerzoon.com/ice-servers?device_id=mower01"
    ///                  或 "http://coturn.ldrobot.com:19894/ice-servers?device_id=xxx"
    /// @param timeout_sec 连接/读超时（秒）
    std::vector<IceServerCfg> FetchIceServers(const std::string &https_url,
                                              int timeout_sec = 8);

} // namespace remote_stream
