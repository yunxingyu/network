/**
 * @file credential_provider.h
 * @brief 凭证提供者接口。每个后端自带凭证管理逻辑（HTTP Pull / AWS STS / Null），
 *        不再有集中式的 token_provider 工厂。
 *
 *        本头文件仅含 C++ 标准类型，不依赖任何厂商 SDK 头（守红线）。
 */

#pragma once

#include <cstdint>
#include <string>

namespace remote_stream {

    /// 跨后端统一的凭证包装体。不同后端使用不同字段子集。
    struct CredentialBundle {
        // ── Agora ──
        std::string token;
        std::string rtc_token;
        std::string rtm_token;
        std::string channel_name;
        std::string uid;
        std::string rtm_user_id;

        // ── KVS (AWS STS) ──
        std::string access_key;
        std::string secret_key;
        std::string session_token;

        // ── 通用 ──
        int64_t expires_at{0}; // Unix 过期时间戳（0 = 未知）
        int expires_in{0};     // 有效期秒数

        bool valid() const {
            return !token.empty() || !rtc_token.empty() || !rtm_token.empty() || !access_key.empty();
        }
    };

    /**
     * @brief 凭证提供者接口。每个传输后端可选提供自己的实现：
     *
     *   Agora → AgoraCredentialProvider（HTTP Pull token_server）
     *   KVS   → KvsCredentialProvider（AWS STS）
     *   P2P   → NullCredentialProvider（内嵌信令无需凭证）
     *
     * 与旧 ITokenProvider 的主要区别：不再有 ApplyCredentials / ParseCliArg /
     * ValidateConfig / StartupLogLine 等跨后端耦合方法。凭证管理完全归属于后端。
     */
    class ICredentialProvider {
    public:
        virtual ~ICredentialProvider() = default;

        /// 可读名称（日志用）
        virtual const char *Name() const = 0;

        /// 是否支持主动拉取凭证（已配置服务地址等必要参数）
        virtual bool CanFetch() const = 0;

        /// 向凭证服务发起请求，获取新凭证
        virtual int Fetch(CredentialBundle *out, int timeout_ms = 5000) = 0;

        /// 当前是否已有有效凭证（来自 config 预置或上次 Fetch 成功）
        virtual bool HasValidCredentials() const = 0;

        /// 凭证指纹（供轮询循环检测凭证变更）
        virtual std::string CredentialFingerprint() const = 0;

        /// 主凭证值（日志/比较用）
        virtual std::string GetPrimaryToken() const = 0;
    };

    /// 后端不需要凭证时使用的空实现
    class NullCredentialProvider : public ICredentialProvider {
    public:
        const char *Name() const override { return "null"; }
        bool CanFetch() const override { return false; }
        int Fetch(CredentialBundle *, int) override { return 1; }
        bool HasValidCredentials() const override { return true; }
        std::string CredentialFingerprint() const override { return "null"; }
        std::string GetPrimaryToken() const override { return ""; }
    };

} // namespace remote_stream
