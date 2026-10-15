/**
 * @file token_provider_factory.cpp
 * @brief CreateTokenProvider 工厂实现：按传输后端名返回对应的凭证提供者。
 *        各后端的 ITokenProvider 实现已迁入 transport/<backend>/ 目录。
 */

#include "token_provider.h"

#include <memory>
#include <string>

#if defined(RS_ENABLE_TRANSPORT_AGORA)
#include "transport/agora/agora_token_provider.h"
#endif
#if defined(RS_ENABLE_TRANSPORT_KVS)
#include "transport/kvs/kvs_token_provider.h"
#endif
#include "transport/kvs/null_token_provider.h" // header-only，任意开关组合可用
#if defined(RS_ENABLE_TRANSPORT_ZEGO)
#include "transport/zego/zego_token_provider.h"
#endif

namespace remote_stream {

    std::unique_ptr<ITokenProvider> CreateTokenProvider(
        const std::string &transport_type) {
#if defined(RS_ENABLE_TRANSPORT_AGORA)
        if (transport_type == "agora") {
            return std::make_unique<AgoraTokenProvider>();
        }
#endif
#if defined(RS_ENABLE_TRANSPORT_KVS)
        if (transport_type == "kvs") {
            return std::make_unique<KvsTokenProvider>();
        }
#endif
#if defined(RS_ENABLE_TRANSPORT_ZEGO)
        if (transport_type == "zego") {
            return std::make_unique<ZegoTokenProvider>();
        }
#endif
        // p2p / self_webrtc / 未知后端：无需主动拉取凭证
        return std::make_unique<NullTokenProvider>();
    }

} // namespace remote_stream
