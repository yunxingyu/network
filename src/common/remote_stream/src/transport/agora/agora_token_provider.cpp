/**
 * @file agora_token_provider.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief Agora Token 提供者实现：复用 token_fetcher 完成 HTTP Pull，
 *        管理 Agora 专属的凭证指纹、CLI 参数、配置校验、凭证分发。
 * @version 0.2
 * @date 2026-08-08
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "agora_token_provider.h"

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "app/app_config.h"
#include "token_fetcher.h"

namespace remote_stream {

    // ── 凭证获取 ──────────────────────────────────────────────────

    bool AgoraTokenProvider::CanFetch(const AppConfig &cfg) const {
        return !cfg.agora.token_server_url.empty();
    }

    int AgoraTokenProvider::Fetch(const AppConfig &cfg, TokenCredentials *out,
                                  int timeout_ms) {
        if (!out) return -1;

        TokenFetchRequest tfr;
        tfr.server_url = cfg.agora.token_server_url;
        // sn 与 KVS 同源：MachineInfo::dev_sn（RsDaemon 注入 cfg.sn），空则退用 channel。
        tfr.sn = !cfg.sn.empty() ? cfg.sn : cfg.agora.channel;
        tfr.key_path = cfg.device_key_path;

        AgoraTokenResponse rsp;
        if (FetchAgoraToken(tfr, &rsp, timeout_ms) != 0) return -2;
        if (rsp.token.empty()) return -2;

        out->token = rsp.token;
        out->rtc_token = rsp.token;
        out->rtm_token = rsp.token;
        // 身份字段以服务端响应为准（文档 4.4：客户端不能指定，必须使用返回值）
        out->channel_name = !rsp.channel_name.empty() ? rsp.channel_name : tfr.sn;
        out->uid = !rsp.uid.empty() ? rsp.uid : "0";
        out->rtm_user_id = !rsp.rtm_user_id.empty() ? rsp.rtm_user_id : tfr.sn;
        out->expires_in = rsp.expires_in > 0 ? rsp.expires_in : 900;
        out->expires_at = rsp.expires_at > 0
                              ? rsp.expires_at
                              : static_cast<int64_t>(std::time(nullptr)) + out->expires_in;

        return 0;
    }

    // ── 凭证管理 ──────────────────────────────────────────────────

    void AgoraTokenProvider::ApplyCredentials(const TokenCredentials &cred,
                                              AppConfig &cfg) {
        if (!cred.token.empty()) cfg.agora.token = cred.token;
        if (!cred.rtc_token.empty()) cfg.agora.rtc_token = cred.rtc_token;
        if (!cred.rtm_token.empty()) cfg.agora.rtm_token = cred.rtm_token;
        // channel_name / uid / rtm_user_id 以服务端响应为准，回写配置
        if (!cred.channel_name.empty()) cfg.agora.channel = cred.channel_name;
        if (!cred.uid.empty()) {
            cfg.agora.uid = static_cast<uint32_t>(strtoul(cred.uid.c_str(), nullptr, 10));
        }
        if (!cred.rtm_user_id.empty()) cfg.agora.rtm_uid = cred.rtm_user_id;
        // 保存过期时间戳供时间驱动提前刷新（AppController::HandleCredentialExpiry）
        if (cred.expires_at > 0) {
            cfg.agora.credential_expiration = static_cast<uint64_t>(cred.expires_at);
        }
    }

    int64_t AgoraTokenProvider::CredentialExpiration(const AppConfig &cfg) const {
        return static_cast<int64_t>(cfg.agora.credential_expiration);
    }

    bool AgoraTokenProvider::HasConfigCredentials(
        const AppConfig &cfg) const {
        return !cfg.agora.token.empty();
    }

    std::string AgoraTokenProvider::CredentialFingerprint(
        const AppConfig &cfg) const {
        return cfg.agora.token + "|" + cfg.agora.rtc_token + "|" + cfg.agora.rtm_token;
    }

    std::string AgoraTokenProvider::GetPrimaryToken(
        const AppConfig &cfg) const {
        return cfg.agora.token;
    }

    bool AgoraTokenProvider::IsTokenOnlyChange(
        const AppConfig &cfg, const std::string &prev_primary) const {
        // Agora: "仅 token 变更" = agora.token 变了但其他凭证字段未变
        // （kvs 字段不属于 Agora 管辖，由跨后端聚合层处理）
        return cfg.agora.token != prev_primary && !cfg.agora.token.empty();
    }

    // ── CLI / 校验 ────────────────────────────────────────────────

    int AgoraTokenProvider::ParseCliArg(int argc, char **argv, int idx,
                                        AppConfig &cfg) {
        const char *arg = argv[idx];
        if ((strcmp(arg, "-i") == 0 || strcmp(arg, "--app-id") == 0) && idx + 1 < argc) {
            cfg.agora.app_id = argv[idx + 1];
            return 1; // consumed: this + next
        }
        if ((strcmp(arg, "-c") == 0 || strcmp(arg, "--channel") == 0) && idx + 1 < argc) {
            cfg.agora.channel = argv[idx + 1];
            return 1;
        }
        if ((strcmp(arg, "-u") == 0 || strcmp(arg, "--uid") == 0) && idx + 1 < argc) {
            cfg.agora.uid = static_cast<uint32_t>(
                strtoul(argv[idx + 1], nullptr, 10));
            return 1;
        }
        if (strcmp(arg, "-T") == 0 || strcmp(arg, "--no-token") == 0) {
            cfg.agora.token.clear();
            return 0; // consumed only this arg
        }
        return 0; // not an Agora arg
    }

    std::string AgoraTokenProvider::ValidateConfig(
        const AppConfig &cfg) const {
        if (cfg.agora.app_id.empty()) {
            return "Agora 后端需要 App ID，请在 remote_stream.yaml 中设置 "
                   "agora_app_id 或使用 -i 参数";
        }
        return "";
    }

    std::string AgoraTokenProvider::StartupLogLine(
        const AppConfig &cfg) const {
        return "app_id=" + cfg.agora.app_id + " channel=" + cfg.agora.channel + " uid=" + std::to_string(cfg.agora.uid);
    }

} // namespace remote_stream
