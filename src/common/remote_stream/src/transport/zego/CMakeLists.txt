# Zego 后端 — 自包含 CMake
# 依赖: Zego ExpressVideo SDK（随模块 vendoring：zego/include + zego/lib/<arch>）
# 链接: libZegoExpressEngine.so（单一动态库，无 libssl/srtp 静态冲突）
# 控制通道: Zego IM (sendBroadcastMessage / onIMRecvBroadcastMessage)
# 凭证: HTTP Pull token_server（约定同 agora/token_fetcher）
#
# 注: 模块根 CMakeLists.txt 的 ENABLE_TRANSPORT_ZEGO 块已显式列出以下源文件，
#     本文件与 transport/agora/CMakeLists.txt 同构（文档化自包含布局）。

target_sources(remote_stream PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/zego_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/zego_config.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/zego_im_control_channel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/zego_token_provider.cpp)
