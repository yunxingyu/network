/**
 * @file zego_token_provider.h
 * @brief Zego 凭证提供者：HTTP Pull token_server（同 Agora Pull 约定，
 *        POST {"sn","verification_token"} → {"code":0,"token","expires_in"}）。
 *        Pull 未配置时走 Push 模式（IoT → yaml → Reload）。
 */

#pragma once

#include "token_provider.h"

namespace remote_stream {

    class ZegoTokenProvider : public ITokenProvider {
    public:
        bool CanFetch(const AppConfig &cfg) const override;
        int Fetch(const AppConfig &cfg, TokenCredentials *out,
                  int timeout_ms = 5000) override;
        const char *Name() const override { return "zego"; }

        void ApplyCredentials(const TokenCredentials &cred, AppConfig &cfg) override;
        bool HasConfigCredentials(const AppConfig &cfg) const override;
        std::string CredentialFingerprint(const AppConfig &cfg) const override;
        std::string GetPrimaryToken(const AppConfig &cfg) const override;
        bool IsTokenOnlyChange(const AppConfig &cfg,
                               const std::string &prev_primary) const override;
        std::string ValidateConfig(const AppConfig &cfg) const override;
        std::string StartupLogLine(const AppConfig &cfg) const override;
    };

} // namespace remote_stream
