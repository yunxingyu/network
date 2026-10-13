/**
 * @file token_provider.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 平台无关的 Token/凭证 提供者接口。屏蔽不同后端（Agora HTTP Pull / KVS STS / …）
 *        在凭证获取、续期、指纹比对、配置分发上的全部差异，使 main 轮询循环完全后端无关。
 *        本头文件**不得依赖任何厂商 SDK 头文件**（守红线），仅含 C++ 标准类型。
 * @version 0.2
 * @date 2026-08-08
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace remote_stream {

    struct AppConfig; // 前置声明，定义见 core/app_config.h

    /// 跨后端统一的凭证包装体。不同后端使用不同字段子集：
    ///   Agora:  token / rtc_token / rtm_token
    ///   KVS:    access_key / secret_key / session_token
    ///   WebRTC: 无需凭证（内嵌信令免鉴权）
    struct TokenCredentials {
        // ── Agora ──
        std::string token;        // 融合 token（同时用于 RTC joinChannel + RTM login）
        std::string rtc_token;    // RTC 独立 token（拆分模式）
        std::string rtm_token;    // RTM 独立 token（拆分模式）
        std::string channel_name; // token 绑定的 RTC 频道名
        std::string uid;          // token 绑定的 RTC 用户 ID
        std::string rtm_user_id;  // token 绑定的 RTM 用户 ID

        // ── KVS (AWS STS) ──
        std::string access_key;
        std::string secret_key;
        std::string session_token;

        // ── 通用 ──
        int64_t expires_at{0}; // Unix 过期时间戳（0 = 未知）
        int expires_in{0};     // 有效期秒数
        std::string region;    // AWS / Agora 区域（KVS: region_name, Agora: area_code）

        /// 是否有任何有效凭证（任一后端字段非空即视为有效）。
        bool valid() const {
            return !token.empty() || !rtc_token.empty() || !rtm_token.empty() || !access_key.empty();
        }
    };

    /**
     * @brief 平台无关的 Token/凭证 提供者接口。
     *
     * 职责边界：
     *   1. 凭证获取     — Fetch()：从后端专属服务拉取新凭证
     *   2. 凭证指纹     — CredentialFingerprint()：返回凭证关键字段摘要，供 main 检测变更
     *   3. 凭证分发     — ApplyCredentials()：将拉取结果写入 AppConfig 对应字段
     *   4. 凭证状态查询 — HasConfigCredentials() / GetPrimaryToken() /
     *                     IsTokenOnlyChange()
     *   5. CLI 参数解析 — ParseCliArg()：后端专属命令行参数
     *   6. 配置校验     — ValidateConfig()：后端专属必填字段检查
     *
     * 线程模型：所有方法均在 main 主循环线程同步调用，实现者内部可阻塞 I/O。
     */
    class ITokenProvider {
    public:
        virtual ~ITokenProvider() = default;

        // ── 凭证获取 ────────────────────────────────────────────────

        /// 当前后端是否支持凭证拉取（已配置服务地址等必要参数）。
        /// 返回 false 表示该后端走配置文件凭证模式（Push），无需主动 Pull。
        virtual bool CanFetch(const AppConfig &cfg) const = 0;

        /// 向凭证服务发起请求，获取新凭证。
        virtual int Fetch(const AppConfig &cfg, TokenCredentials *out,
                          int timeout_ms = 5000) = 0;

        /// 可读名称，用于日志输出。
        virtual const char *Name() const = 0;

        // ── 凭证管理（配置读写）────────────────────────────────────

        /// 将拉取到的凭证写入 AppConfig 中该后端对应的字段。
        virtual void ApplyCredentials(const TokenCredentials &cred,
                                      AppConfig &cfg) = 0;

        /// 配置文件中是否已有有效凭证（来自 Push 模式 / 预置配置）。
        /// 返回 true → main 标记 token_from_config=true，过期不自动拉取。
        virtual bool HasConfigCredentials(const AppConfig &cfg) const = 0;

        /// 返回凭证指纹字符串，用于 main 循环检测凭证变更（触发重启或静默续期）。
        /// 指纹应包含影响传输连接的所有凭证字段。
        virtual std::string CredentialFingerprint(
            const AppConfig &cfg) const = 0;

        /// 返回主凭证字段的值（供日志和比较用）。
        /// Agora → agora.token；KVS → kvs.access_key。
        virtual std::string GetPrimaryToken(const AppConfig &cfg) const = 0;

        /// 返回当前凭证过期时间戳（Unix 秒）。0 = 未知/不适用（如 Agora 靠 SDK 回调、p2p 无凭证）。
        /// 返回 >0 时，AppController 在过期前主动 Pull 刷新（时间驱动，供无回调的后端使用）。
        virtual int64_t CredentialExpiration(const AppConfig &cfg) const {
            (void)cfg;
            return 0;
        }

        /// 判断凭证变更是否为"仅主 token 变更"（可走 UpdateToken 静默续期），
        /// 还是涉及其他字段变更（需要重启 pipeline）。
        /// @param cfg           当前配置
        /// @param prev_primary  上一轮 GetPrimaryToken 的值
        virtual bool IsTokenOnlyChange(const AppConfig &cfg,
                                       const std::string &prev_primary) const = 0;

        // ── CLI / 校验 ──────────────────────────────────────────────

        /// 解析后端专属命令行参数。
        /// @return 消耗的 argv 索引增量（0 = 未消费该参数）。
        virtual int ParseCliArg(int argc, char **argv, int idx,
                                AppConfig &cfg) {
            (void)argc;
            (void)argv;
            (void)idx;
            (void)cfg;
            return 0;
        }

        /// 校验后端专属必填配置。返回非空字符串 = 错误信息（main 应退出）。
        virtual std::string ValidateConfig(const AppConfig &cfg) const {
            (void)cfg;
            return "";
        }

        /// 启动日志行（打印后端关键配置值）。返回空字符串则 main 不输出此行。
        virtual std::string StartupLogLine(const AppConfig &cfg) const {
            (void)cfg;
            return "";
        }
    };

    /// 工厂：根据传输后端名创建对应的凭证提供者。
    std::unique_ptr<ITokenProvider> CreateTokenProvider(
        const std::string &transport_type);

} // namespace remote_stream
