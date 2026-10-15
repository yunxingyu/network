/**
 * @file kvs_token_provider.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief KVS Token 提供者：HTTP POST → 设备端 STS 凭证接口
 *        （/api/dev/device/kvs/webrtc/credentials，verification_token = md5(sn+ts)+ts）
 *        → 获取 MASTER 临时凭证（AK/SK/SessionToken，900s）。
 *        CanFetch 依据 kvs_credential_url + sn 是否就绪（Pull 模式）；
 *        凭证过期时间戳经 credential_expiration 暴露给 AppController 时间驱动刷新。
 * @version 0.3
 * @date 2026-08-14
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include "token_provider.h"

namespace remote_stream {

    class KvsTokenProvider : public ITokenProvider {
    public:
        // ── 凭证获取 ──
        bool CanFetch(const AppConfig &cfg) const override;
        int Fetch(const AppConfig &cfg, TokenCredentials *out,
                  int timeout_ms = 5000) override;
        const char *Name() const override { return "kvs"; }

        // ── 凭证管理 ──
        void ApplyCredentials(const TokenCredentials &cred,
                              AppConfig &cfg) override;
        bool HasConfigCredentials(const AppConfig &cfg) const override;
        std::string CredentialFingerprint(const AppConfig &cfg) const override;
        std::string GetPrimaryToken(const AppConfig &cfg) const override;
        int64_t CredentialExpiration(const AppConfig &cfg) const override;
        bool IsTokenOnlyChange(const AppConfig &cfg,
                               const std::string &prev_primary) const override;
    };

} // namespace remote_stream
