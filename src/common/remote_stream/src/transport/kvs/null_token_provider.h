/**
 * @file null_token_provider.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 空凭证提供者：用于不需要凭证拉取的后端（WebRTC 内嵌信令 / 纯配置文件模式）。
 *        所有凭证管理方法返回空/默认值。
 * @version 0.2
 * @date 2026-08-08
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include "token_provider.h"

namespace remote_stream {

    class NullTokenProvider : public ITokenProvider {
    public:
        bool CanFetch(const AppConfig &cfg) const override {
            (void)cfg;
            return false;
        }
        int Fetch(const AppConfig &cfg, TokenCredentials *out,
                  int timeout_ms = 5000) override {
            (void)cfg;
            (void)out;
            (void)timeout_ms;
            return -1;
        }
        const char *Name() const override { return "null"; }

        void ApplyCredentials(const TokenCredentials &cred,
                              AppConfig &cfg) override {
            (void)cred;
            (void)cfg; // p2p / self_webrtc 无需凭证字段
        }
        bool HasConfigCredentials(const AppConfig &cfg) const override {
            (void)cfg;
            return true; // 无需凭证即视为"已满足"
        }
        std::string CredentialFingerprint(const AppConfig &cfg) const override {
            (void)cfg;
            return ""; // 无凭证 → 指纹不变
        }
        std::string GetPrimaryToken(const AppConfig &cfg) const override {
            (void)cfg;
            return "";
        }
        bool IsTokenOnlyChange(const AppConfig &cfg,
                               const std::string &prev_primary) const override {
            (void)cfg;
            (void)prev_primary;
            return false;
        }
    };

} // namespace remote_stream
