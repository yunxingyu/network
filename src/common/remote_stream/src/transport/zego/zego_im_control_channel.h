/**
 * @file zego_im_control_channel.h
 * @brief Zego IM 遥控通道：将 Zego IM 消息映射为 IControlChannel 接口。
 *        本文件属于 src/transport/zego/ 后端目录，自包含。
 */

#pragma once

#include "control_channel.h"

namespace remote_stream {

    /// Zego IM 控制通道。封装 Zego IM 消息的收发逻辑，
    /// 外部只看到 IControlChannel 接口。
    class ZegoImControlChannel : public IControlChannel {
    public:
        ZegoImControlChannel() = default;
        ~ZegoImControlChannel() override = default;

        int Init() override { return 0; }
        void Fini() override {}
        void OnRemoteCommand(const std::string &raw_json) override;
        void SendStatus(const std::string &json) override;
        bool IsConnected() const override { return false; } // TODO: bind 房间状态
    };

} // namespace remote_stream
