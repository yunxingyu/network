# WebRTC 后端 — 自包含 CMake（P2P 局域网 + SelfWebRTC 跨网，共享 libdatachannel）
# 依赖: libdatachannel (include/ lib/)
# 链接: libdatachannel.so + OpenSSL (TLS, mr527)
# 控制通道: WebRTC DataChannel
# 凭证: Null（P2P 内嵌信令 / SelfWebRTC 信令服务鉴权）

target_sources(remote_stream PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/p2p_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/local_http_signaler.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/self_webrtc_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cloud_signaler.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ice_server_fetcher.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/webrtc_session.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/webrtc_config_parser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/data_channel_control.cpp)
