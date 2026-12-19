/**
 * @file transport_config.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 传输层配置视图。厂商无关参数 + 各厂商专属 POD 配置。
 *        厂商配置结构体仅含标准类型（不含任何 SDK 头），因此可放在公共层；
 *        各后端只读自己认识的块，其余忽略。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace remote_stream {

    /// 视频编码参数（所有后端通用）
    struct VideoParams {
        int32_t width{544};  // HALF 队列分辨率（carrier 的 ORIGIN 采集已注释，仅 HALF/QUARTER 入 shm）
        int32_t height{640}; // HALF 队列分辨率
        int32_t fps{25};
        int32_t bitrate_bps{1000000};   // 约 1 Mbps，适用于 544x640
        int32_t gop{40};                // 25fps≈1.6s / 20fps=2s 一个关键帧，丢包后更快恢复
        bool merge_enable{false};       // 双摄合并（仅 rk3576）：bit0+bit1 各旋转后横拼 1280×544；后端重建生效，传输层不读
        int32_t merge_overlap_px{0};    // L1 重叠交叉淡入宽（旋转后坐标系，仅 rk3576）；向上取整到 16 的倍数，0=硬拼接
        int32_t merge_vshift_px{0};     // 右路相对左路的垂直偏移（+向下，补偿两路上下错位）；仅 rk3576
        bool merge_align{false};        // L2 差分门控融合（仅 rk3576，merge_enable=true 时生效）：启动自动标定 homography
                                        // 对齐地面/远景，吻合处融合去噪、近景偏移大处退回纯左路→无重影；输出 640×544 居中
        int32_t merge_align_thresh{30}; // L2 差分门限（|左-warp右| 亮度差，≥此值退回纯左路）；越小越激进退左路、越大越融合
    };

    /// 音频输出（喇叭播放）参数
    struct AudioSinkParams {
        bool enable{true};             // 音频播放总开关
        int32_t sample_rate{48000};    // PCM 采样率，须与 App 发流端一致
        int32_t channels{1};           // 声道数
        int32_t volume{80};            // 软件音量 0-100，运行时可调
        std::string device{"default"}; // ALSA 设备名（可填 hw:X,Y）
    };

    /**
     * @brief 声网 RTSA 专属配置（POD，不含 SDK 头）。仅 AgoraTransport 读取。
     *
     * ⚠️ 对应的 ShmCfg / mowpack_config.json 键保持 agora_* 前缀不变：
     *    这些键由 mpm 生成、可能工厂预置，改名属现网事故风险。
     *    此处只是把字段在 C++ 内归进子结构，对外键名一字不动。
     */
    struct AgoraCfg {
        std::string app_id;
        std::string token;
        std::string license; // RTSA 商用授权码（32 字符），试用期为空
        std::string channel{"mga_remote_view"};
        uint32_t uid{0};
        uint32_t area_code{0xFFFFFFFF}; // AREA_CODE_GLOB
        std::string sdk_log_dir{"io.agora"};
        int32_t bwe_min_bps{800000};    // 下限抬到 800k：100k 下 640×544 单帧只剩几十字节，画面糊
        int32_t bwe_max_bps{3000000};   // 上限留余量，实际由声网 BWE 按网络下调
        int32_t bwe_start_bps{1000000}; // 起步码率上调，避免开局糊
        bool audio_jitter_buffer{true}; // SDK 抖动缓冲 + PLC，弱网改善断音
        bool audio_decode{true};        // SDK 是否解码下行音频为 PCM（诊断开关）
        bool lan_accelerate{true};      // P2P/局域网直连(需 appid 后台开 P2P + 双方一致 + 频道≤2 用户)；state 见 on_rtc_stats
        // —— RTM 遥控通道（Web→设备，独立于 RTC 媒体频道）——
        // Web SDK 4.x 不支持 RTC data stream 发送，跨网遥控（Web→设备）改走 RTM：
        // Web 端 agora-rtm-sdk 发 → 设备 RTSA 内置 on_rtm_data 收 → OnControlMessage。
        std::string rtm_uid;   // RTM 用户 id（≤64B，如设备 SN）；空则不启 RTM 遥控
        std::string rtm_token; // RTM token；空则 fallback 到 token（融合模式）或 rtc_token（拆分模式）
        // —— Token 兼容策略 ——
        // 融合模式（推荐）：agora_token 同时用于 RTC joinChannel 和 RTM login
        // 拆分模式（兼容）：agora_rtc_token（RTC）+ agora_rtm_token（RTM）各自独立
        // 优先级：拆分字段 > 融合字段。即 rtc_token 非空则用 rtc_token，否则用 token
        std::string rtc_token; // RTC token（拆分模式）；空则 fallback 到 token（融合模式）
        // —— Token Pull 模式 ——
        std::string token_server_url; // Token 服务 HTTP 地址（如 http://10.10.21.154:8080/api/v1/agora/token）
                                      // 空则不启 Pull 模式（仍走 Push：IoT → YAML → Reload）
        // Token 过期时间戳（Unix 秒，来自响应 expires_at，仅内存不落盘）。
        // 供 AppController::HandleCredentialExpiry 提前静默刷新（token 有效期 900s）。
        uint64_t credential_expiration{0};
    };

    struct KvsCfg {
        /// STS 临时凭证拉取地址（设备端 /device/kvs/webrtc/credentials）
        std::string credential_url;
        std::string access_key;
        std::string secret_key;
        std::string iot_cert_path;
        std::string iot_private_key_path;
        std::string iot_ca_cert_path;
        std::string iot_endpoint;
        std::string iot_role_alias;
        std::string session_token;
        uint64_t credential_expiration{0};
        std::string region{"us-east-1"};
        std::string channel_name;
        std::string cognito_pool_id;
        bool enable_turn{true};
        bool enable_twcc{true};
        int32_t max_bitrate_bps{2000000};
        int32_t min_bitrate_bps{800000};   // 同上：避免极端降码率把画面打到不可辨认
        int32_t start_bitrate_bps{1000000};
    };

    /**
     * @brief 自研 WebRTC 后端配置（POD，不含 SDK 头）。仅 P2pTransport / SelfWebRtcTransport 读取。
     *
     * 拆两组：
     *   - p2p 后端（局域网）：用 listen_port 在设备内嵌 HTTP 信令端点，App 直连设备 IP 交换 SDP；
     *     仅 host candidate（ice_servers 留空）→ 单跳直连、零云端。
     *   - self_webrtc 后端（跨网，本期不实现）：连云端 WS 信令 + STUN/TURN 穿透。
     *
     * Warning: ShmCfg/mowpack_config.json keys use webrtc_* prefix (new keys, agora_/kvs_ unchanged).
     */
    /// 单个 ICE server 配置（POD，不含 SDK 头）。跨网时由 /ice-servers 动态填充，
    /// 或 yaml 手填。WebRtcSession 遍历构 rtc::IceServer。
    struct IceServerCfg {
        std::vector<std::string> urls; // 如 "stun:...", "turn:...?transport=udp", "turns:...?transport=tcp"
        std::string username;          // TURN 用户名（STUN/无凭证留空）
        std::string credential;        // TURN 密码（STUN/无凭证留空）
    };

    struct WebRtcCfg {
        // —— p2p 后端（局域网 HTTP 信令）——
        int32_t listen_port{8080}; // HTTP 信令端点端口
        bool enable_mdns{false};   // mDNS 广播发现（预留，默认关，依赖 avahi）
        std::string web_root;      // 遥控界面 web 资源根目录（GET / 返回该目录文件，设备托管）；
                                   // 空=不提供静态文件（GET / 回退内嵌测试页）

        // —— self_webrtc 后端（跨网 WS 信令，本期不实现）——
        std::string signaling_url; // 云端 WS 信令地址 wss://...
        std::string device_id;     // 设备标识（信令房间号）
        std::string token;         // 信令鉴权 token

        // —— ICE servers（跨网才填；局域网 p2p 留空 → 仅 host candidate）——
        std::string stun_url; // 如 "stun:turn.xxx.com:3478"（yaml 静态兜底）
        std::string turn_url; // 如 "turn:turn.xxx.com:3478"（yaml 静态兜底）
        std::string turn_username;
        std::string turn_credential;
        // 动态 ICE servers（self_webrtc 启动时由 /ice-servers 拉取填充，含 5min REST 凭证）。
        // 非空时优先用；空则退回上面的 stun_url/turn_url（p2p 局域网留空 = host-only）。
        std::vector<IceServerCfg> ice_servers;
    };

    /**
     * @brief 即构 Zego ExpressVideo 专属配置（POD，不含 SDK 头）。仅 ZegoTransport 读取。
     *
     * 鉴权三选一（与官方"在线鉴权"结论一致）：
     *   - AppSign 鉴权：zego_app_sign 非空（基础音视频足够，无需 License 文件）
     *   - Token 鉴权：zego_token 非空（SDK 2.17.3+ 官方推荐，服务端签发临时 token）
     *   - License 鉴权：zego_license 非空（仅 License 鉴权收费功能需要；createEngine 前 setLicense，
     *     运行中不可改，变更需引擎重建）
     */
    struct ZegoCfg {
        std::string app_id;   // 数字字符串（ZegoEngineProfile.appID 为 unsigned int）
        std::string app_sign; // AppSign（64 字符）；空则必须 Token 鉴权
        std::string token;    // 临时 token（ZegoRoomConfig.token）；空=AppSign 鉴权
        std::string license;  // License 鉴权串（仅计费功能需要，可空）
        std::string room_id{"mga_remote_view"};
        std::string stream_id;                   // 推流 streamID（仅 [0-9A-Za-z-_]）；空则 "mower_" + sn
        std::string sdk_log_dir{"zego.express"}; // Zego SDK 日志目录
        std::string token_server_url;            // Pull 模式 token 服务地址；空=Push（IoT → yaml）
    };

    /**
     * @brief 传给 StreamTransport::Init 的统一配置视图（厂商中立）。
     *        ★ 厂商专属配置由各后端 parse_config 自解析，经 void* 透传；
     *        pipeline / AppConfig 不感知后端具体字段。
     */
    struct TransportConfig {
        std::string name;     // 后端名（"agora"/"kvs"/"p2p"/"self_webrtc"/"zego"）
        std::string sn;       // 设备序列号（宿主注入，如 MachineInfo::dev_sn）；
                              // 后端按需使用（Zego 用于生成每设备唯一的 streamID/userID），
                              // 不影响既有后端（新增字段，非破坏性扩展）
        int32_t log_level{1}; // 0=DEBUG, 1=INFO, 2=WARN, 3=ERROR
        VideoParams video;
        AudioSinkParams audio;
        void *backend_config{nullptr}; // 后端专属配置块（AgoraCfg* / KvsCfg* / WebRtcCfg* / ZegoCfg*）
    };

} // namespace remote_stream