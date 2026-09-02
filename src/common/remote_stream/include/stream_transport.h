/**
 * @file stream_transport.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 厂商中立的远程推流传输接口。屏蔽 Agora/TRTC/WebRTC/... 等不同 SDK 的差异。
 *        本头文件**不得依赖任何厂商 SDK 头文件**（验收红线），仅含 C++ 标准类型。
 * @version 0.1
 * @date 2026-06-29
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <cstdint>
#include <stddef.h>
#include <string>

namespace remote_stream {

    struct TransportConfig; // 前置声明，定义见 transport_config.h

    enum class VideoCodec {
        H264 = 0,
        H265,
    };

    /// 上行：编码后的一帧视频数据
    struct VideoPacket {
        const uint8_t *data{nullptr};
        size_t len{0};
        bool is_key_frame{false};
        int fps{0};
        VideoCodec codec{VideoCodec::H264};
        int64_t pts_us{0};
    };

    /// 下行：解码后的 PCM（S16LE interleaved）
    struct AudioFrame {
        const int16_t *pcm{nullptr};
        size_t sample_count{0}; // int16 样点数（= 字节数 / 2）
        int sample_rate{48000};
        int channels{1};
    };

    /**
     * @brief 传输引擎 → 上层 的回调集合。
     *
     * ⚠️ 线程契约：所有回调可能在厂商 SDK 的内部线程触发，**必须非阻塞**。
     *    绝不可在此直接写声卡或调用编码器重操作（编码器只记参数，声卡只入队）。
     *    不需要的回调保留默认空实现即可。
     */
    class StreamTransportListener {
    public:
        virtual ~StreamTransportListener() = default;

        virtual void OnConnected() {}
        virtual void OnReconnecting() {}
        virtual void OnDisconnected() {}
        /// 错误兜底：厂商 SDK 原始错误码透传（仅日志/排障），不承载业务语义。
        /// 可识别的语义错误（token 失效、观众离开等）由 transport 层归一为下方专用回调。
        virtual void OnError(int code, const std::string &msg) {}

        /// token 已失效（transport 将 SDK 错误码归一后触发）：上层应 Pull 新 token
        /// 并重建连接（区别于 OnTokenPrivilegeWillExpire 的提前静默续期）。
        virtual void OnTokenExpired() {}

        /// 观众全离开，请求完全下线（省费方案：不留房间/频道在线）。
        /// transport 层完成去抖判定（含观众回归取消）后触发；上层应主动 Stop/Fini。
        virtual void OnAllViewersLeft() {}

        /// 网络自适应反馈 → 编码器 SetBitrate
        virtual void OnTargetBitrateChanged(int bps) {}
        /// 网络请求关键帧 → 编码器 RequestIDR
        virtual void OnRequestKeyFrame() {}
        /// 下行音频（App→设备）→ 声卡入队
        virtual void OnDownstreamAudio(const AudioFrame &frame) {}
        /// 下行控制消息（App→设备，UTF-8 文本/JSON）→ 上层语义处理。
        /// 厂商中立层只透传原始字符串，不含任何业务语义（守红线）。
        virtual void OnControlMessage(const std::string &msg) {}

        /// token 即将过期（SDK 在过期前 ~30s 触发），上层应获取新 token 并调用
        /// StreamTransport::UpdateToken() 静默续期，避免 ERR_TOKEN_EXPIRED 断流。
        /// 若 UpdateToken 失败或未及时续期，SDK 会随后触发 OnError(ERR_TOKEN_EXPIRED)。
        virtual void OnTokenPrivilegeWillExpire() {}
        // 预留扩展（下行视频 / 上行语音），加默认空实现，非破坏：
        // virtual void OnDownstreamVideo(const VideoPacket &pkt) {}
    };

    /**
     * @brief 厂商中立的传输引擎接口。所有后端（Agora/TRTC/WebRTC/...）实现此接口。
     */
    class StreamTransport {
    public:
        virtual ~StreamTransport() = default;

        /**
         * @brief 初始化引擎并连接到服务（建连/加入频道等）。
         * @param cfg      传输配置视图（厂商无关 + 命中的厂商专属块）
         * @param listener 回调接收者，不可为空
         * @return 0 成功，负数失败
         */
        virtual int Init(const TransportConfig &cfg, StreamTransportListener *listener) = 0;

        /// 断开连接、释放厂商资源
        virtual void Fini() = 0;

        /// 是否已连接（pipeline 用它 gating 推流循环）
        virtual bool IsConnected() const = 0;

        /// 发送一帧编码后的视频
        virtual int SendVideo(const VideoPacket &pkt) = 0;

        /**
         * @brief 热更新鉴权 token（不重启连接）。
         *
         * 后端在 token 即将过期前调用此方法，传输引擎内部静默 renew，
         * 避免断流重启。各后端按需 override（如 Agora 的 agora_rtc_renew_token）。
         * @param new_token 新 token；空串表示无更新。
         * @return 0 成功，负数失败或不支持。
         */
        virtual int UpdateToken(const std::string &new_token) {
            (void)new_token;
            return -1;
        }

        // virtual int SendAudio(const AudioFrame &frame) { return -1; }  // 将来上行语音
    };

} // namespace remote_stream
