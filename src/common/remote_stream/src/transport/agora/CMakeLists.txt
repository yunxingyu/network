# Agora 后端 — 自包含 CMake
# 依赖: Agora RTSA SDK (sdk/)
# 链接: libagora-rtc-sdk.so
# 控制通道: RTM (agora_rtm_* API)
# 凭证: HTTP Pull token_server

target_sources(remote_stream PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/agora_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/agora_config.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/rtm_control_channel.cpp)
