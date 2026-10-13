/**
 * @file local_http_signaler.h
 * @author fangshijian (fangshijian@ldrobot.com)
 * @brief 设备内嵌的极简 HTTP 信令端点（局域网 P2P 用）。
 *        单端点 POST /webrtc/offer：body = SDP offer（vanilla，含 candidates），
 *        返回 SDP answer（vanilla，含 candidates）。原生 socket 实现，零外部依赖。
 *
 * 工作模式：vanilla ICE 半双工——App 等 ICE gathering complete 后把含全部 candidate
 *        的 offer 一次性 POST，设备吸收后等自身 gathering complete 返回含 candidate 的
 *        answer。一次往返拿全协商数据，无 trickle 异步交互，最简可靠。
 * @version 0.1
 * @date 2026-07-06
 * @copyright Copyright (c) {2026} 深圳乐动机器人版权所有
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>

namespace remote_stream {

    class LocalHttpSignaler {
    public:
        /// 处理 SDP offer：吸收并回填 SDP answer。返回 0 成功，负数失败。
        using OfferHandler =
            std::function<int(const std::string &sdp_offer, std::string *sdp_answer)>;

        LocalHttpSignaler();
        ~LocalHttpSignaler();

        LocalHttpSignaler(const LocalHttpSignaler &) = delete;
        LocalHttpSignaler &operator=(const LocalHttpSignaler &) = delete;

        /// 启动监听（内部 accept 线程）。handler 在该线程同步调用，需注意协商耗时（~1-3s）。
        /// @param web_root 遥控界面 web 资源根目录；非空则 GET / 提供静态文件（设备托管），
        ///                 空=不提供静态文件（GET / 回退内嵌测试页）。
        /// @return 0 成功；负数失败
        int Start(uint16_t port, std::string web_root, OfferHandler handler);

        /// 停止监听并 join 线程（幂等）。
        void Stop();

    private:
        void ServerLoop();
        bool HandleConnection(int fd);

        int listen_fd_{-1};
        uint16_t port_{0};
        std::string web_root_;
        std::thread thread_;
        std::atomic<bool> running_{false};
        OfferHandler handler_;
    };

} // namespace remote_stream
