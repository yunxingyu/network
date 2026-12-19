/**
 * @file app_config.cpp
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 推流节点运行时配置加载实现。
 *        配置源为独立的 /userdata/mp_data/remote_stream.yaml（yaml-cpp 解析），
 *        与割草机业务配置 mowpack_config.json / ShmCfg 彻底解耦：
 *          - 避免 ShmCfg 128 字节 string 槽截断 token/license（声网 101 / 服务端封禁）；
 *          - 避免 task_manager 周期性把 ShmCfg 全量 dump 覆盖 mowpack_config.json。
 *        模板见 remote_stream/src/core/remote_stream.yaml（带注释）。
 *        加载策略：yaml 不存在 / 解析失败 → 直接返回错误，由 main 退出（不做迁移、不兜底默认值），
 *        强制运维通过模板创建合法配置。
 *        YAML 键名约定：厂商无关字段（总开关 / 日志 / 视频通用参数 / 音频通用参数）无前缀；
 *        后端专属字段保留 agora_* / kvs_* / webrtc_* 前缀。
 * @version 0.3
 * @date 2026-07-10
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#include "app/app_config.h"

#include <string>
#include <unistd.h>

#include <yaml-cpp/yaml.h>

#include "config_field.h"
#include "ld_log.h"
#if defined(RS_ENABLE_TRANSPORT_AGORA)
#include "transport/agora/agora_config.h"
#endif
#if defined(RS_ENABLE_TRANSPORT_KVS)
#include "transport/kvs/kvs_config.h"
#endif
#if defined(RS_ENABLE_TRANSPORT_WEBRTC)
#include "transport/webrtc/webrtc_config_parser.h"
#endif
#if defined(RS_ENABLE_TRANSPORT_ZEGO)
#include "transport/zego/zego_config.h"
#endif

namespace remote_stream {

    namespace {

        // 独立配置文件（运行时唯一真源，YAML）。
        constexpr const char *kRemoteStreamConfigFile = "/userdata/mp_data/remote_stream.yaml";

        // 可执行文件所在目录（web 资源默认路径 <exe_dir>/web）。
        std::string ExeDir() {
            char buf[4096];
            ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
            if (n <= 0) return "";
            buf[n] = '\0';
            std::string p(buf);
            auto slash = p.find_last_of('/');
            return (slash != std::string::npos) ? p.substr(0, slash) : ".";
        }

        // YAML bool 读取：兼容 true/false 与 1/0（yaml-cpp convert<bool> 不识别裸数字）。
        bool YamlBool(const YAML::Node &n, const char *key, bool def) {
            const YAML::Node &v = n[key];
            if (!v || !v.IsDefined()) return def;
            bool b;
            if (YAML::convert<bool>::decode(v, b)) return b;
            int i;
            if (YAML::convert<int>::decode(v, i)) return i != 0;
            return def;
        }

        // 从 YAML 节点填充 AppConfig。通用字段直接解析；厂商专属字段委托给各后端的自解析器。
        void LoadFromYaml(const YAML::Node &n, AppConfig &c) {
            // ── 通用字段（AppConfig 直接解析）──
            c.transport_type = n["remote_transport_type"].as<std::string>(c.transport_type);
            c.auto_join = YamlBool(n, "auto_join", c.auto_join);
            c.log_level = n["log_level"].as<int32_t>(c.log_level);
            c.no_client_timeout_sec = n["no_client_timeout_sec"].as<int32_t>(c.no_client_timeout_sec);
            c.ctl_req_id = n["ctl_req_id"].as<std::string>("");
            c.ctl_action = n["ctl_action"].as<std::string>("");
            // sn：宿主注入（RsDaemon::SetSn，如 MachineInfo::dev_sn）优先；
            // 未注入时才从 yaml 读取，保证 CBB 独立部署（纯 yaml 无宿主）可用。
            if (c.sn.empty()) {
                c.sn = n["sn"].as<std::string>("");
            }
            // device_key_path：宿主注入（RsDaemon::SetDeviceKeyPath，如
            // MachineInfo::aws_key_path）优先；未注入时才从 yaml 读取。
            if (c.device_key_path.empty()) {
                c.device_key_path = n["device_key_path"].as<std::string>("");
            }
            c.sn_auto_fill = YamlBool(n, "sn_auto_fill", c.sn_auto_fill);

            c.video.width = n["video_width"].as<int32_t>(c.video.width);
            c.video.height = n["video_height"].as<int32_t>(c.video.height);
            c.video.fps = n["video_fps"].as<int32_t>(c.video.fps);
            c.video.bitrate_bps = n["video_bitrate_bps"].as<int32_t>(c.video.bitrate_bps);
            c.video.gop = n["video_gop"].as<int32_t>(c.video.gop);
            c.video.merge_enable = YamlBool(n, "video_merge_enable", c.video.merge_enable);
            c.video.merge_overlap_px = n["video_merge_overlap_px"].as<int32_t>(c.video.merge_overlap_px);
            c.video.merge_vshift_px = n["video_merge_vshift_px"].as<int32_t>(c.video.merge_vshift_px);
            c.video.merge_align = YamlBool(n, "video_merge_align", c.video.merge_align);
            c.video.merge_align_thresh = n["video_merge_align_thresh"].as<int32_t>(c.video.merge_align_thresh);

            c.audio.enable = YamlBool(n, "audio_enable", c.audio.enable);
            c.audio.sample_rate = n["audio_sample_rate"].as<int32_t>(c.audio.sample_rate);
            c.audio.channels = n["audio_channels"].as<int32_t>(c.audio.channels);
            c.audio.volume = n["audio_volume"].as<int32_t>(c.audio.volume);
            c.audio.device = n["audio_device"].as<std::string>(c.audio.device);

            // ── 厂商专属字段：委托给各后端自解析器（按编译开关裁剪）──
#if defined(RS_ENABLE_TRANSPORT_AGORA)
            AgoraConfigParser::Parse(n, c.agora);
#endif
#if defined(RS_ENABLE_TRANSPORT_KVS)
            KvsConfigParser::Parse(n, c.kvs);
#endif
#if defined(RS_ENABLE_TRANSPORT_WEBRTC)
            WebRtcConfigParser::Parse(n, c.webrtc);
#endif
#if defined(RS_ENABLE_TRANSPORT_ZEGO)
            ZegoConfigParser::Parse(n, c.zego);
#endif
        }

// ★ R16 配置声明式：通用字段用 ConfigField 数组自动序列化。
// 厂商专属字段仍委托给各后端 parser（结构体嵌套，ConfigField 不处理）。
// 新增通用字段 = 在本数组中加一行，Emit / Load 自动生效。
#define FIELD_STR(key, ptr) {key, const_cast<void *>(static_cast<const void *>(ptr)), ConfigFieldType::STRING, false}
#define FIELD_I32(key, ptr) {key, ptr, ConfigFieldType::INT32, false}
#define FIELD_U32(key, ptr) {key, ptr, ConfigFieldType::UINT32, false}
#define FIELD_BOOL(key, ptr) {key, ptr, ConfigFieldType::BOOL, false}

        static void RegisterGenericFields(const AppConfig &c,
                                          std::vector<ConfigField> &fields) {
            auto &cc = const_cast<AppConfig &>(c);
            // clang-format off
  fields = {
    // 通用
    {"remote_transport_type", &cc.transport_type,    ConfigFieldType::STRING, true},
    {"sn",                    &cc.sn,                 ConfigFieldType::STRING, false},
    {"device_key_path",       &cc.device_key_path,    ConfigFieldType::STRING, false},
    {"sn_auto_fill",          &cc.sn_auto_fill,       ConfigFieldType::BOOL,   false},
    {"auto_join",             &cc.auto_join,          ConfigFieldType::BOOL,   true},
    {"log_level",             &cc.log_level,          ConfigFieldType::INT32,  true},
    {"no_client_timeout_sec", &cc.no_client_timeout_sec, ConfigFieldType::INT32, true},
    {"ctl_req_id",            &cc.ctl_req_id,         ConfigFieldType::STRING, false},
    {"ctl_action",            &cc.ctl_action,         ConfigFieldType::STRING, false},
    // 视频
    FIELD_I32("video_width",              &cc.video.width),
    FIELD_I32("video_height",             &cc.video.height),
    FIELD_I32("video_fps",                &cc.video.fps),
    FIELD_I32("video_bitrate_bps",        &cc.video.bitrate_bps),
    FIELD_I32("video_gop",                &cc.video.gop),
    FIELD_BOOL("video_merge_enable",      &cc.video.merge_enable),
    FIELD_I32("video_merge_overlap_px",   &cc.video.merge_overlap_px),
    FIELD_I32("video_merge_vshift_px",    &cc.video.merge_vshift_px),
    FIELD_BOOL("video_merge_align",       &cc.video.merge_align),
    FIELD_I32("video_merge_align_thresh", &cc.video.merge_align_thresh),
    // 音频
    FIELD_BOOL("audio_enable",      &cc.audio.enable),
    FIELD_I32("audio_sample_rate",  &cc.audio.sample_rate),
    FIELD_I32("audio_channels",     &cc.audio.channels),
    FIELD_I32("audio_volume",       &cc.audio.volume),
    FIELD_STR("audio_device",       &cc.audio.device),
  };
            // clang-format on
        }

        // 用 Emitter 序列化：通用字段遍历 ConfigField 数组，厂商专属字段委托各后端 parser
        void EmitConfig(YAML::Emitter &out, const AppConfig &c) {
            out << YAML::BeginMap;

            // ── 通用字段：ConfigField 自动遍历 ──
            std::vector<ConfigField> generic;
            RegisterGenericFields(c, generic);
            for (const auto &f : generic) {
                ConfigFieldEmit(out, f);
            }

            // ── 厂商专属字段：委托后端 parser 序列化 ──
            // (Phase 3 R16 后续：每后端自己提供 EmitFields() 函数，由 ConfigField 统一注册)
            out << YAML::Key << "agora_app_id" << YAML::Value << c.agora.app_id;
            out << YAML::Key << "agora_channel" << YAML::Value << c.agora.channel;
            out << YAML::Key << "agora_token" << YAML::Value << c.agora.token;
            out << YAML::Key << "agora_license" << YAML::Value << c.agora.license;
            out << YAML::Key << "agora_sdk_log_dir" << YAML::Value << c.agora.sdk_log_dir;
            out << YAML::Key << "agora_uid" << YAML::Value << c.agora.uid;
            out << YAML::Key << "agora_area_code" << YAML::Value << c.agora.area_code;
            out << YAML::Key << "agora_bwe_min_bps" << YAML::Value << c.agora.bwe_min_bps;
            out << YAML::Key << "agora_bwe_max_bps" << YAML::Value << c.agora.bwe_max_bps;
            out << YAML::Key << "agora_bwe_start_bps" << YAML::Value << c.agora.bwe_start_bps;
            out << YAML::Key << "agora_audio_jitter_buffer" << YAML::Value << c.agora.audio_jitter_buffer;
            out << YAML::Key << "agora_audio_decode" << YAML::Value << c.agora.audio_decode;
            out << YAML::Key << "agora_lan_accelerate" << YAML::Value << c.agora.lan_accelerate;
            out << YAML::Key << "agora_rtm_uid" << YAML::Value << c.agora.rtm_uid;
            out << YAML::Key << "agora_rtm_token" << YAML::Value << c.agora.rtm_token;
            out << YAML::Key << "agora_rtc_token" << YAML::Value << c.agora.rtc_token;
            out << YAML::Key << "agora_token_server_url" << YAML::Value << c.agora.token_server_url;
            out << YAML::Key << "kvs_credential_url" << YAML::Value << c.kvs.credential_url;
            out << YAML::Key << "kvs_access_key" << YAML::Value << c.kvs.access_key;
            out << YAML::Key << "kvs_secret_key" << YAML::Value << c.kvs.secret_key;
            out << YAML::Key << "kvs_session_token" << YAML::Value << c.kvs.session_token;
            out << YAML::Key << "kvs_region" << YAML::Value << c.kvs.region;
            out << YAML::Key << "kvs_channel_name" << YAML::Value << c.kvs.channel_name;
            out << YAML::Key << "kvs_cognito_pool_id" << YAML::Value << c.kvs.cognito_pool_id;
            out << YAML::Key << "kvs_iot_endpoint" << YAML::Value << c.kvs.iot_endpoint;
            out << YAML::Key << "kvs_iot_role_alias" << YAML::Value << c.kvs.iot_role_alias;
            out << YAML::Key << "kvs_iot_cert_path" << YAML::Value << c.kvs.iot_cert_path;
            out << YAML::Key << "kvs_iot_private_key_path" << YAML::Value << c.kvs.iot_private_key_path;
            out << YAML::Key << "kvs_iot_ca_cert_path" << YAML::Value << c.kvs.iot_ca_cert_path;
            out << YAML::Key << "kvs_enable_turn" << YAML::Value << c.kvs.enable_turn;
            out << YAML::Key << "kvs_enable_twcc" << YAML::Value << c.kvs.enable_twcc;
            out << YAML::Key << "kvs_max_bitrate_bps" << YAML::Value << c.kvs.max_bitrate_bps;
            out << YAML::Key << "kvs_min_bitrate_bps" << YAML::Value << c.kvs.min_bitrate_bps;
            out << YAML::Key << "kvs_start_bitrate_bps" << YAML::Value << c.kvs.start_bitrate_bps;
            out << YAML::Key << "webrtc_listen_port" << YAML::Value << c.webrtc.listen_port;
            out << YAML::Key << "webrtc_enable_mdns" << YAML::Value << c.webrtc.enable_mdns;
            out << YAML::Key << "webrtc_signaling_url" << YAML::Value << c.webrtc.signaling_url;
            out << YAML::Key << "webrtc_device_id" << YAML::Value << c.webrtc.device_id;
            out << YAML::Key << "webrtc_stun_url" << YAML::Value << c.webrtc.stun_url;
            out << YAML::Key << "webrtc_turn_url" << YAML::Value << c.webrtc.turn_url;
            out << YAML::Key << "webrtc_turn_username" << YAML::Value << c.webrtc.turn_username;
            out << YAML::Key << "webrtc_turn_credential" << YAML::Value << c.webrtc.turn_credential;
            out << YAML::Key << "webrtc_web_root" << YAML::Value << c.webrtc.web_root;
            out << YAML::Key << "zego_app_id" << YAML::Value << c.zego.app_id;
            out << YAML::Key << "zego_app_sign" << YAML::Value << c.zego.app_sign;
            out << YAML::Key << "zego_token" << YAML::Value << c.zego.token;
            out << YAML::Key << "zego_license" << YAML::Value << c.zego.license;
            out << YAML::Key << "zego_room_id" << YAML::Value << c.zego.room_id;
            out << YAML::Key << "zego_stream_id" << YAML::Value << c.zego.stream_id;
            out << YAML::Key << "zego_sdk_log_dir" << YAML::Value << c.zego.sdk_log_dir;
            out << YAML::Key << "zego_token_server_url" << YAML::Value << c.zego.token_server_url;
            out << YAML::EndMap;
        }

    } // namespace

    // 原子写配置：写 .tmp → 回读校验合法 YAML map → rename 覆盖。
    // 任一步失败都清理临时文件并返回 false，确保目标文件永远是合法完整状态。
    // 当前主路径（Load/Reload）只读不写；此函数供配置下发 / 外部工具安全更新 yaml 使用。
    bool WriteConfig(const char *path, const AppConfig &cfg) {
        // ⚠️ 凭证字段绝不落盘（硬性保证）：远端拉取（Pull/STS）的 token 只存在内存。
        // yaml 中的凭证字段仅允许手工编辑（联调测试用）。写盘时凭证字段一律沿用
        // 磁盘现值（文件不存在/不可读则置空），防止任何调用方把内存凭证写入文件。
        AppConfig out = cfg;
        out.agora.token.clear();
        out.agora.rtc_token.clear();
        out.agora.rtm_token.clear();
        out.kvs.access_key.clear();
        out.kvs.secret_key.clear();
        out.kvs.session_token.clear();
        out.kvs.credential_expiration = 0;
        out.zego.token.clear();
        try {
            YAML::Node disk = YAML::LoadFile(path);
            if (disk.IsMap()) {
                out.agora.token = disk["agora_token"].as<std::string>("");
                out.agora.rtc_token = disk["agora_rtc_token"].as<std::string>("");
                out.agora.rtm_token = disk["agora_rtm_token"].as<std::string>("");
                out.kvs.access_key = disk["kvs_access_key"].as<std::string>("");
                out.kvs.secret_key = disk["kvs_secret_key"].as<std::string>("");
                out.kvs.session_token = disk["kvs_session_token"].as<std::string>("");
                out.kvs.credential_expiration =
                    disk["kvs_credential_expiration"].as<uint64_t>(0);
                out.zego.token = disk["zego_token"].as<std::string>("");
            }
        } catch (const YAML::Exception &) {
            // 文件缺失/半写：保持上方已清空的凭证字段
        }

        YAML::Emitter out_emitter;
        EmitConfig(out_emitter, out);
        if (!out_emitter.good()) {
            LOGE("配置序列化失败: %s", out_emitter.GetLastError().c_str());
            return false;
        }

        std::string tmppath = std::string(path) + ".tmp";
        FILE *fp = fopen(tmppath.c_str(), "wb");
        if (!fp) {
            LOGE("写配置打开临时文件失败: %s", tmppath.c_str());
            return false;
        }
        fwrite(out_emitter.c_str(), 1, out_emitter.size(), fp);
        fclose(fp);

        // 写后校验：回读 tmp 确认是合法 YAML map，避免半写/损坏文件被 rename 上线。
        try {
            YAML::Node check = YAML::LoadFile(tmppath);
            if (!check.IsMap()) {
                remove(tmppath.c_str());
                LOGE("写配置校验失败: 根节点非 map");
                return false;
            }
        } catch (const YAML::Exception &e) {
            remove(tmppath.c_str());
            LOGE("写配置校验失败: %s", e.what());
            return false;
        }

        if (rename(tmppath.c_str(), path) != 0) {
            remove(tmppath.c_str());
            LOGE("写配置 rename 失败: %s -> %s", tmppath.c_str(), path);
            return false;
        }
        return true;
    }

    void AppConfig::ApplyRuntimeSn(const std::string &sn) {
        if (sn.empty()) return;
        this->sn = sn;
        // 共享频道场景：只保证 sn 为机器 SN，保留 yaml 手工配置的频道/房间。
        if (!sn_auto_fill) return;
        agora.channel    = sn;        // agora_channel
        agora.rtm_uid    = sn;        // agora_rtm_uid
        kvs.channel_name = sn;        // kvs_channel_name
        webrtc.device_id = sn;        // webrtc_device_id
        zego.room_id     = sn;        // zego_room_id
        zego.stream_id   = sn + "_1"; // zego_stream_id
    }

    int AppConfig::LoadFrom(const char *path) {
        if (path == nullptr || access(path, F_OK) != 0) {
            LOGE("配置文件不存在: %s（请从模板 remote_stream.yaml 创建并填写后放到该路径）",
                 path == nullptr ? "(null)" : path);
            return -1;
        }

        YAML::Node node;
        try {
            node = YAML::LoadFile(path);
        } catch (const YAML::Exception &e) {
            LOGE("配置文件解析失败: %s: %s", path, e.what());
            return -1;
        }
        if (!node.IsMap()) {
            LOGE("配置文件根节点不是 map: %s", path);
            return -1;
        }

        LoadFromYaml(node, *this);

        // 身份字段统一按 sn 填充（宿主注入优先；独立部署时用 yaml 的 sn）。
        // 放在 LoadFromYaml 之后：各后端 parser 已把 yaml 里的频道/房间读入内存。
        if (!sn.empty()) {
            ApplyRuntimeSn(sn);
        }

        // web_root 读空则回退 <exe_dir>/web（设备托管遥控界面）。
        if (webrtc.web_root.empty()) {
            std::string d = ExeDir();
            if (!d.empty()) webrtc.web_root = d + "/web";
        }

        LOGI("配置已加载: auto_join=%d transport=%s channel=%s uid=%u %dx%d@%d bitrate=%d "
             "token_len=%zu audio_enable=%d %dHz %dch vol=%d jitter=%d decode=%d sn=%s sn_auto_fill=%d",
             auto_join, transport_type.c_str(), agora.channel.c_str(), agora.uid, video.width, video.height,
             video.fps, video.bitrate_bps, agora.token.size(), audio.enable, audio.sample_rate,
             audio.channels, audio.volume, agora.audio_jitter_buffer, agora.audio_decode,
             sn.empty() ? "(空)" : sn.c_str(), sn_auto_fill ? 1 : 0);
        LOGI("RTM遥控: rtm_uid=%s token_len=%zu（rtm_uid 空则不启跨网遥控）",
             agora.rtm_uid.c_str(), agora.rtm_token.size());
        LOGI("KVS配置: region=%s channel=%s turn=%d twcc=%d max_bps=%d min_bps=%d start_bps=%d",
             kvs.region.c_str(), kvs.channel_name.c_str(), kvs.enable_turn, kvs.enable_twcc,
             kvs.max_bitrate_bps, kvs.min_bitrate_bps, kvs.start_bitrate_bps);
        LOGI("WebRTC配置: listen_port=%d mdns=%d signaling=%s device=%s stun=%s turn=%s web_root=%s",
             webrtc.listen_port, webrtc.enable_mdns ? 1 : 0, webrtc.signaling_url.c_str(),
             webrtc.device_id.c_str(), webrtc.stun_url.c_str(), webrtc.turn_url.c_str(),
             webrtc.web_root.c_str());

        return 0;
    }

    int AppConfig::Load() {
        return LoadFrom(kRemoteStreamConfigFile);
    }

    int AppConfig::Reload() {
        // Reload 由 main 每秒调用：文件临时不可读（被编辑/半写/删除）时保持现状，不刷、不退出。
        YAML::Node node;
        try {
            node = YAML::LoadFile(kRemoteStreamConfigFile);
        } catch (const YAML::Exception &) {
            return -1;
        }
        if (!node.IsMap()) return -1;

        // 仅刷新运行时可变字段（与 main 循环每秒调用配套）。
        // sn 特殊处理：注入值优先且不可热切换；仅内存为空时才尝试从 yaml 补读
        // （独立部署场景：启动时 yaml 无 sn，之后配置下发补上，下一轮生效）。
        if (sn.empty()) {
            std::string v = node["sn"].as<std::string>("");
            if (!v.empty()) sn = v;
        }
        auto_join = YamlBool(node, "auto_join", auto_join);
        transport_type = node["remote_transport_type"].as<std::string>(transport_type);
        no_client_timeout_sec = node["no_client_timeout_sec"].as<int32_t>(no_client_timeout_sec);
        ctl_req_id = node["ctl_req_id"].as<std::string>(ctl_req_id);
        ctl_action = node["ctl_action"].as<std::string>(ctl_action);
        audio.enable = YamlBool(node, "audio_enable", audio.enable);
        audio.volume = node["audio_volume"].as<int32_t>(audio.volume);

        // 视频/编码/后端码率参数：原只在启动 LoadFrom 读取，改 yaml 后必须重启进程；
        // 这里补齐热更新，使切换 transport 触发 pipeline 重建时能直接读到新值。
        video.width = node["video_width"].as<int32_t>(video.width);
        video.height = node["video_height"].as<int32_t>(video.height);
        video.fps = node["video_fps"].as<int32_t>(video.fps);
        video.bitrate_bps = node["video_bitrate_bps"].as<int32_t>(video.bitrate_bps);
        video.gop = node["video_gop"].as<int32_t>(video.gop);
        video.merge_enable = YamlBool(node, "video_merge_enable", video.merge_enable);
        video.merge_overlap_px =
            node["video_merge_overlap_px"].as<int32_t>(video.merge_overlap_px);
        video.merge_vshift_px =
            node["video_merge_vshift_px"].as<int32_t>(video.merge_vshift_px);
        video.merge_align = YamlBool(node, "video_merge_align", video.merge_align);
        video.merge_align_thresh =
            node["video_merge_align_thresh"].as<int32_t>(video.merge_align_thresh);
        audio.sample_rate = node["audio_sample_rate"].as<int32_t>(audio.sample_rate);
        audio.channels = node["audio_channels"].as<int32_t>(audio.channels);
        audio.device = node["audio_device"].as<std::string>(audio.device);
        agora.bwe_min_bps = node["agora_bwe_min_bps"].as<int32_t>(agora.bwe_min_bps);
        agora.bwe_max_bps = node["agora_bwe_max_bps"].as<int32_t>(agora.bwe_max_bps);
        agora.bwe_start_bps = node["agora_bwe_start_bps"].as<int32_t>(agora.bwe_start_bps);
        kvs.enable_turn = YamlBool(node, "kvs_enable_turn", kvs.enable_turn);
        kvs.enable_twcc = YamlBool(node, "kvs_enable_twcc", kvs.enable_twcc);
        kvs.max_bitrate_bps = node["kvs_max_bitrate_bps"].as<int32_t>(kvs.max_bitrate_bps);
        kvs.min_bitrate_bps = node["kvs_min_bitrate_bps"].as<int32_t>(kvs.min_bitrate_bps);
        kvs.start_bitrate_bps = node["kvs_start_bitrate_bps"].as<int32_t>(kvs.start_bitrate_bps);

        // Token 字段特殊处理：仅当 YAML 显式提供了非空值时才覆盖内存值。
        // 防止 Pull 模式下 token_server 拉取的 token 被 YAML 的空字符串反复清空，
        // 导致凭证指纹变化 → 误判重启 → 反复拉取 token 的死循环。
        // Push 模式（IoT 下发新 token 到 YAML）：下一轮 Reload 读到非空值 → 正常生效。
        {
            std::string v = node["agora_token"].as<std::string>("");
            if (!v.empty()) agora.token = v;
        }
        agora.license = node["agora_license"].as<std::string>(agora.license);
        {
            std::string v = node["agora_rtm_token"].as<std::string>("");
            if (!v.empty()) agora.rtm_token = v;
        }
        {
            std::string v = node["agora_rtc_token"].as<std::string>("");
            if (!v.empty()) agora.rtc_token = v;
        }
        // token_server 配置仅当 YAML 显式提供了非空值时才覆盖。
        // 理由同 token 字段：IoT 推送的 WriteConfig 不含设备本地设置（如 token_server_url），
        // 若无条件覆盖，空字符串会刷掉内存中的有效值。
        {
            std::string v = node["agora_token_server_url"].as<std::string>("");
            if (!v.empty()) agora.token_server_url = v;
        }
        {
            std::string v = node["kvs_session_token"].as<std::string>("");
            if (!v.empty()) kvs.session_token = v;
        }
        // Zego 凭证字段：与 Agora 同约定，仅当 YAML 显式提供非空值才覆盖（防 Pull 内存值被空串清空）
        {
            std::string v = node["zego_token"].as<std::string>("");
            if (!v.empty()) zego.token = v;
        }
        zego.license = node["zego_license"].as<std::string>(zego.license);
        {
            std::string v = node["zego_token_server_url"].as<std::string>("");
            if (!v.empty()) zego.token_server_url = v;
        }

        return 0;
    }

} // namespace remote_stream
