/**
 * @file agora_token_provider.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief Agora Token 提供者：HTTP POST → token_server → 解析 AccessToken2 响应。
 *        内部复用 token_fetcher 的零依赖 HTTP/JSON 实现。
 *        管理 Agora 专属的凭证指纹、CLI 参数解析、配置校验。
 * @version 0.2
 * @date 2026-08-08
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <string>

#include "token_provider.h"

namespace remote_stream {

    class AgoraTokenProvider : public ITokenProvider {
    public:
        // ── 凭证获取 ──
        bool CanFetch(const AppConfig &cfg) const override;
        int Fetch(const AppConfig &cfg, TokenCredentials *out,
                  int timeout_ms = 5000) override;
        const char *Name() const override { return "agora"; }

        // ── 凭证管理 ──
        void ApplyCredentials(const TokenCredentials &cred,
                              AppConfig &cfg) override;
        bool HasConfigCredentials(const AppConfig &cfg) const override;
        std::string CredentialFingerprint(const AppConfig &cfg) const override;
        std::string GetPrimaryToken(const AppConfig &cfg) const override;
        int64_t CredentialExpiration(const AppConfig &cfg) const override;
        bool IsTokenOnlyChange(const AppConfig &cfg,
                               const std::string &prev_primary) const override;

        // ── CLI / 校验 ──
        int ParseCliArg(int argc, char **argv, int idx,
                        AppConfig &cfg) override;
        std::string ValidateConfig(const AppConfig &cfg) const override;
        std::string StartupLogLine(const AppConfig &cfg) const override;
    };

} // namespace remote_stream
