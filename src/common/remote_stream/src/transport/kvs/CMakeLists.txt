# KVS 后端 — 自包含 CMake
# 依赖: AWS KVS WebRTC C SDK (sdk/)
# 链接: 静态库集 (kvsWebrtcSignalingClient, kvsWebrtcClient, kvsCommonLws, ...)
# 控制通道: WebRTC DataChannel
# 凭证: AWS STS (或 Null)

target_sources(remote_stream PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/kvs_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/kvs_config.cpp)
