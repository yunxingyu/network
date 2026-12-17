project(remote_stream)

# rs 模块根目录（独立编译 = CMAKE_SOURCE_DIR；network 集成时 = add_subdirectory 所在目录）
set(RS_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

# 仓库根：network 集成时顶层 CMakeLists 已定义 TOP_CMAKE_DIR；独立编译时即本模块自身。
# 仅用于定位仓库级 third_party/（如 mr527 的 OpenSSL 3）。
if(NOT DEFINED TOP_CMAKE_DIR)
    set(TOP_CMAKE_DIR ${CMAKE_SOURCE_DIR})
endif()

# 从编译器路径推导 sysroot（CMAKE_SYSROOT 可能未设置，如 network 集成时）
# 用 CACHE 确保值在 add_subdirectory 父级也可见
if(NOT CMAKE_SYSROOT AND CMAKE_CXX_COMPILER)
    get_filename_component(_tc_bindir ${CMAKE_CXX_COMPILER} DIRECTORY)
    get_filename_component(_tc_root ${_tc_bindir} DIRECTORY)
    if(EXISTS "${_tc_root}/sysroot")
        set(CMAKE_SYSROOT "${_tc_root}/sysroot" CACHE PATH "Toolchain sysroot" FORCE)
    elseif(EXISTS "${_tc_root}/aarch64-buildroot-linux-gnu/sysroot")
        set(CMAKE_SYSROOT "${_tc_root}/aarch64-buildroot-linux-gnu/sysroot" CACHE PATH "Toolchain sysroot" FORCE)
    elseif(EXISTS "${_tc_root}/aarch64-openwrt-linux/sysroot")
        set(CMAKE_SYSROOT "${_tc_root}/aarch64-openwrt-linux/sysroot" CACHE PATH "Toolchain sysroot" FORCE)
    endif()
endif()

# 传输后端开关：控制把哪些厂商 SDK 编进固件（省 flash）。
# 各后端在静态初始化期自注册到 stream_transport_registry，运行时由
# AppConfig::transport_type（默认 "agora"）决定使用哪个。新增厂商 = 新增开关 + transport/<vendor>/ 实现。
option(ENABLE_TRANSPORT_AGORA "Link Agora RTSA SDK transport backend" ON)
option(ENABLE_TRANSPORT_KVS "Link AWS KVS WebRTC transport backend" ON)
# 自研 WebRTC 后端（libdatachannel）。默认 OFF：依赖未交叉编译进 lib/ 前不开。
option(ENABLE_TRANSPORT_WEBRTC "Link self-hosted WebRTC (libdatachannel) transport backend" ON)
# Zego ExpressVideo 后端（libZegoExpressEngine.so，随模块 vendoring：zego/lib/<arch>）
option(ENABLE_TRANSPORT_ZEGO "Link Zego ExpressVideo transport backend" ON)

# MR527 编码后端：cedar 硬件编码（默认）或 x264 软件编码（兜底）。类名/factory 不变，
# 仅切换编译哪个 .cpp 与链哪组库（见 src/video/mr527/mr527_video_encoder.h）。
# cedar 入口库由 src/video/mr527/cedar/ 提供，来源 tina_multimedia 源码交叉编译。
option(MR527_USE_CEDAR_ENCODER "MR527: Allwinner cedar HW H.264 encoder (ON) else x264 software fallback" ON)
option(RS_BUILD_EXECUTABLE "Build standalone remote_stream executable (OFF when embedded in network)" ON)

# 平台无关的公共源文件（CBB 架构：rs_daemon / app / pipeline / transport / registry / common / adapters）
# ★ main.cpp 不在此列 —— 它编译为独立可执行，link rs_core。
file(GLOB RS_CORE_SRC
    "${RS_ROOT}/src/rs_daemon.cpp"
    "${RS_ROOT}/src/app/*.cpp"
    "${RS_ROOT}/src/pipeline/*.cpp"
    "${RS_ROOT}/src/registry/*.cpp"
    "${RS_ROOT}/src/transport/registry.cpp"
    "${RS_ROOT}/src/transport/token_provider_factory.cpp"
    "${RS_ROOT}/src/log_sink.cpp"
    "${RS_ROOT}/src/adapters/shm_video_source_adapter.cpp"
    "${RS_ROOT}/src/adapters/ld_log_sink.cpp"
)
# EventBus 控制下沉（需链 libmpc）
list(APPEND RS_CORE_SRC
    "${RS_ROOT}/src/adapters/event_bus_control_sink.cpp")

# 设备端凭证接口签名鉴权（Agora Token / KVS WebRTC 凭证共用，OpenSSL EVP）
list(APPEND RS_CORE_SRC "${RS_ROOT}/src/transport/device_sig.cpp")

# ★ 平台源文件追加（必须在 add_library 之前，让平台 .cpp 编进 rs_core）
if(PLATFORM_rk3576)
    include(cmake/platform_rk3576.cmake)
else()
    include(cmake/platform_mr527.cmake)
endif()

# 传输后端源文件 + 厂商 SDK（按开关）。
# src/*.cpp 为非递归 glob，transport/<vendor>/ 下的后端在此显式接入。
set(TRANSPORT_SRC)
set(TRANSPORT_LIBS)
set(TRANSPORT_INCLUDE_DIRS)
if(ENABLE_TRANSPORT_AGORA)
    list(APPEND TRANSPORT_SRC
        ${RS_ROOT}/src/transport/agora/agora_transport.cpp
        ${RS_ROOT}/src/transport/agora/agora_config.cpp
        ${RS_ROOT}/src/transport/agora/rtm_control_channel.cpp
        ${RS_ROOT}/src/transport/agora/agora_token_provider.cpp
        ${RS_ROOT}/src/transport/agora/token_fetcher.cpp)
    set(AGORA_DIR ${RS_ROOT}/src/transport/agora)
    # 目录布局 lib/<arch>/：aarch64 上机，x86_64 供 host 联调
    if(PLATFORM_host)
        set(AGORA_ARCH x86_64)
    else()
        set(AGORA_ARCH aarch64)
    endif()
    list(APPEND TRANSPORT_LIBS agora-rtc-sdk)
    list(APPEND TRANSPORT_INCLUDE_DIRS ${AGORA_DIR}/include)
    LINK_DIRECTORIES(${AGORA_DIR}/lib/${AGORA_ARCH})
endif()

if(ENABLE_TRANSPORT_KVS)
    list(APPEND TRANSPORT_SRC
        ${RS_ROOT}/src/transport/kvs/kvs_transport.cpp
        ${RS_ROOT}/src/transport/kvs/kvs_config.cpp
        ${RS_ROOT}/src/transport/kvs/kvs_token_provider.cpp)
    set(KVS_DIR ${RS_ROOT}/src/transport/kvs)
    # KVS 预编译静态库按平台工具链分库存放（与 libdatachannel 同模式：rk3576 buildroot
    # 与 mr527 GCC12.3 ABI 不兼容，各编一份）。
    if(PLATFORM_mr527)
        set(KVS_ARCH aarch64/mr527)
    else()
        set(KVS_ARCH aarch64/rk3576)
    endif()
    # KVS 核心库 + 第三方依赖。kvspic/kvspicClient 由依赖间接拉入，不显式列。
    list(APPEND TRANSPORT_LIBS
        kvsWebrtcSignalingClient kvsWebrtcClient kvsCommonLws
        kvspicUtils kvspicState websockets srtp2 usrsctp
        pthread dl)
    # OpenSSL：mr527 sysroot 仅有 1.1，已把静态 libssl.a/libcrypto.a 编进 KVS 同目录。
    # rk3576 用 sysroot 动态 ssl/crypto。
    #
    # 关键：libdatachannel.so 同时依赖 OpenSSL 3（third_party/openssl/lib/mr527/）。如果 KVS 的静态
    # OpenSSL 符号全局导出，会预占 libdatachannel 的动态 OpenSSL 引用，导致同一进程内两套
    # OpenSSL 3 实例冲突，DTLS 握手时报 "SSL local private key check failed"（自检临时私钥失败）。
    # 用 --exclude-libs 把 KVS 静态 OpenSSL 的符号限制在可执行内部（不导出），KVS 与
    # libdatachannel 各自使用自己的 OpenSSL 实例，互不污染。
    # libcap：仅 rk3576 的 libwebsockets.a 引用了 cap_* 符号（mr527 编译配置不同、不引用，
    # 且 mr527 sysroot 无 libcap），故 cap 只在 rk3576 链接。
    # mr527/rk3576：静态链 OpenSSL 1.1.1（mr527 sysroot 仅 1.1；rk3576 借 mr527 同版库）。
    # 必须 --exclude-libs 隐藏静态 OpenSSL 符号，否则抢占 libdatachannel.so 的 libssl.so.3
    # (OpenSSL 3)，self_webrtc DTLS 证书生成会报 "Unable to set certificate public key"。
    if(PLATFORM_mr527 OR PLATFORM_rk3576)
        list(APPEND TRANSPORT_LIBS
            "-Wl,--exclude-libs,libssl.a"
            "-Wl,--exclude-libs,libcrypto.a"
            "-Wl,--exclude-libs,libusrsctp.a"
            # 隐藏 KVS 静态 libsrtp2 符号：libdatachannel.so 自带一份 libsrtp 并把 srtp_*
            # 全局导出(未做 visibility 隐藏)，若可执行也导出 KVS 的 srtp_init/crypto_kernel，
            # ELF 默认绑定下两边会 interpose 到同一份全局 crypto_kernel 状态 → srtp_init() 重复
            # 初始化/状态错乱 → initKvsWebRtc 返回 STATUS_SRTP_INIT_FAILED(0x5b000005)。
            # 与 libusrsctp.a 同理(那是 SCTP，srtp2 是 SRTP)，必须一并 exclude。
            "-Wl,--exclude-libs,libsrtp2.a"
            ${KVS_DIR}/lib/${KVS_ARCH}/libssl.a
            ${KVS_DIR}/lib/${KVS_ARCH}/libcrypto.a)
        if(PLATFORM_rk3576)
            list(APPEND TRANSPORT_LIBS cap)
        endif()
    else()
        list(APPEND TRANSPORT_LIBS ssl crypto)
    endif()
    list(APPEND TRANSPORT_INCLUDE_DIRS ${KVS_DIR}/include)
    LINK_DIRECTORIES(${KVS_DIR}/lib/${KVS_ARCH})
endif()

# device_sig 依赖 OpenSSL libcrypto（SHA-256 / RSA PKCS#1 v1.5 / ECDSA）。
# KVS 分支已按平台引入（mr527/rk3576 静态 libcrypto.a，其余动态 ssl/crypto）；
# 若关闭 KVS，这里补同样的链接，避免仅 Agora 构建 undefined reference。
if(NOT ENABLE_TRANSPORT_KVS)
    if(PLATFORM_mr527 OR PLATFORM_rk3576)
        if(PLATFORM_mr527)
            set(_DEVICE_SIG_ARCH aarch64/mr527)
        else()
            set(_DEVICE_SIG_ARCH aarch64/rk3576)
        endif()
        list(APPEND TRANSPORT_LIBS
            "-Wl,--exclude-libs,libssl.a"
            "-Wl,--exclude-libs,libcrypto.a"
            ${RS_ROOT}/src/transport/kvs/lib/${_DEVICE_SIG_ARCH}/libssl.a
            ${RS_ROOT}/src/transport/kvs/lib/${_DEVICE_SIG_ARCH}/libcrypto.a)
    else()
        list(APPEND TRANSPORT_LIBS ssl crypto)
    endif()
endif()

if(ENABLE_TRANSPORT_ZEGO)
    list(APPEND TRANSPORT_SRC
        ${RS_ROOT}/src/transport/zego/zego_transport.cpp
        ${RS_ROOT}/src/transport/zego/zego_config.cpp
        ${RS_ROOT}/src/transport/zego/zego_im_control_channel.cpp
        ${RS_ROOT}/src/transport/zego/zego_token_provider.cpp)
    # Zego SDK 与 KVS 同模式随模块 vendoring：include/ + lib/<arch>/，不依赖仓库级 third_party。
    # aarch64 .so 已实测无 GLIBCXX 符号依赖（GLIBC 上限 2.17），同一份同时适配
    # mr527(GCC12.3/glibc2.33) 与 rk3576(buildroot GCC13)。
    set(ZEGO_DIR ${RS_ROOT}/src/transport/zego)
    if(PLATFORM_host)
        set(ZEGO_ARCH x86_64)
    else()
        set(ZEGO_ARCH aarch64)
    endif()
    list(APPEND TRANSPORT_LIBS ZegoExpressEngine)
    list(APPEND TRANSPORT_INCLUDE_DIRS ${ZEGO_DIR}/include)
    LINK_DIRECTORIES(${ZEGO_DIR}/lib/${ZEGO_ARCH})
endif()

if(ENABLE_TRANSPORT_WEBRTC)
    list(APPEND TRANSPORT_SRC
        ${RS_ROOT}/src/transport/webrtc/p2p_transport.cpp
        ${RS_ROOT}/src/transport/webrtc/local_http_signaler.cpp
        ${RS_ROOT}/src/transport/webrtc/self_webrtc_transport.cpp
        ${RS_ROOT}/src/transport/webrtc/cloud_signaler.cpp
        ${RS_ROOT}/src/transport/webrtc/ice_server_fetcher.cpp
        ${RS_ROOT}/src/transport/webrtc/webrtc_session.cpp
        ${RS_ROOT}/src/transport/webrtc/webrtc_config_parser.cpp
        ${RS_ROOT}/src/transport/webrtc/data_channel_control.cpp)
    set(WEBRTC_DIR ${RS_ROOT}/src/transport/webrtc)
    # libdatachannel.so 必须按平台工具链分别编译：rk3576 用 buildroot GCC 13+，
    # mr527 用 GCC 12.3，两套 ABI 不兼容（GCC 13 引入的 GLIBCXX_3.4.32 符号 mr527 链不到）。
    # 故 .so 按平台分库存放：lib/aarch64/rk3576 与 lib/aarch64/mr527（与 KVS 同构）。
    if(PLATFORM_mr527)
        set(WEBRTC_ARCH aarch64/mr527)
    else()
        set(WEBRTC_ARCH aarch64/rk3576)
    endif()
    # libdatachannel.so 动态链接。mr527 sysroot 仅有 OpenSSL 1.1，而 libdatachannel
    # 依赖 OpenSSL 3（libssl.so.3 / libcrypto.so.3），需显式引入 third_party/ 预编译库。
    list(APPEND TRANSPORT_LIBS datachannel)
    list(APPEND TRANSPORT_INCLUDE_DIRS ${WEBRTC_DIR}/include)
    LINK_DIRECTORIES(${WEBRTC_DIR}/lib/${WEBRTC_ARCH})
    if(PLATFORM_mr527)
        # 仓库级 third_party（network 集成时在顶层仓库根，不是 network/src/common 下）
        set(OPENSSL3_DIR ${TOP_CMAKE_DIR}/third_party/openssl/lib/mr527)
        list(APPEND TRANSPORT_LIBS
            ${OPENSSL3_DIR}/libssl.so.3
            ${OPENSSL3_DIR}/libcrypto.so.3
        )
    endif()
endif()

# yaml-cpp 库选择（设备静态链）
link_directories(${RS_ROOT}/src/yaml-cpp/lib)
set(YAML_LIB libyaml-cpp.a)

# ★ CBB 架构：rs_core 静态库（可被独立进程或 network 宿主链接）
add_library(rs_core STATIC ${RS_CORE_SRC} ${TRANSPORT_SRC})
target_include_directories(rs_core
    PUBLIC  ${RS_ROOT}/include    # 消费者只需 include/
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src         # 内部实现用 src/
    PRIVATE ${TRANSPORT_INCLUDE_DIRS}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../libs/libmpc/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../libs/mpsdk
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../SDK
    PRIVATE ${RS_ROOT}/src/yaml-cpp/include
)
if(PLATFORM_rk3576)
    target_include_directories(rs_core PRIVATE
        ${CMAKE_SYSROOT}/usr/include/rockchip
        ${CMAKE_SYSROOT}/usr/include/rga)
endif()

target_link_libraries(rs_core
    ${COMMON_LIB}
    ${PLATFORM_ENCODER_LIBS}
    ${PLATFORM_AUDIO_LIBS}
    ${PLATFORM_OPENCV_LIBS}
    ${TRANSPORT_LIBS}
    ${YAML_LIB}
)

# ★ 导出变量给父级 CMake（network 集成时需要这些做 POST_BUILD 部署 + 链接）
set(RS_ENCODER_LIBS ${PLATFORM_ENCODER_LIBS} PARENT_SCOPE)
set(RS_AUDIO_LIBS ${PLATFORM_AUDIO_LIBS} PARENT_SCOPE)
set(RS_OPENCV_LIBS ${PLATFORM_OPENCV_LIBS} PARENT_SCOPE)
set(RS_TRANSPORT_LIBS ${TRANSPORT_LIBS} PARENT_SCOPE)
# 收集所有 LINK_DIRECTORIES 导出给父级
get_property(_rs_link_dirs DIRECTORY PROPERTY LINK_DIRECTORIES)
set(RS_TRANSPORT_LINKDIRS "${_rs_link_dirs}" PARENT_SCOPE)
# 厂商/方案 SDK 的 .so 目录与架构同样要导出：宿主 target（network 的 iot）的 POST_BUILD
# 需要按同一路径拷贝动态库。子目录普通变量不向父级传播，父级拼出的路径会变空字符串，
# 拷贝规则被 EXISTS 判假静默跳过（表现为设备上 dlopen/加载期找不到 .so）。
set(AGORA_DIR ${AGORA_DIR} PARENT_SCOPE)
set(AGORA_ARCH ${AGORA_ARCH} PARENT_SCOPE)
set(ZEGO_DIR ${ZEGO_DIR} PARENT_SCOPE)
set(ZEGO_ARCH ${ZEGO_ARCH} PARENT_SCOPE)
set(WEBRTC_DIR ${WEBRTC_DIR} PARENT_SCOPE)
set(WEBRTC_ARCH ${WEBRTC_ARCH} PARENT_SCOPE)
set(YAML_CPP_DIR ${RS_ROOT}/src/yaml-cpp PARENT_SCOPE)
if(PLATFORM_mr527)
    set(CEDAR_DIR ${CEDAR_DIR} PARENT_SCOPE)
endif()
target_link_libraries(rs_core mpc)

# 平台预处理器宏（shm_video_source.h 等头文件的 #if defined(PLATFORM_*) 依赖）
if(PLATFORM_rk3576)
    target_compile_definitions(rs_core PRIVATE PLATFORM_rk3576)
else()
    target_compile_definitions(rs_core PRIVATE PLATFORM_mr527)
endif()
# 后端开关宏：共享代码（app_config / token_provider_factory）按开关裁剪对后端符号的引用，
# 关闭某后端时不引用其 .cpp 符号（否则 undefined reference：后端 .cpp 未编进 rs_core）。
if(ENABLE_TRANSPORT_AGORA)
    target_compile_definitions(rs_core PRIVATE RS_ENABLE_TRANSPORT_AGORA)
endif()
if(ENABLE_TRANSPORT_KVS)
    target_compile_definitions(rs_core PRIVATE RS_ENABLE_TRANSPORT_KVS)
endif()
if(ENABLE_TRANSPORT_WEBRTC)
    target_compile_definitions(rs_core PRIVATE RS_ENABLE_TRANSPORT_WEBRTC)
endif()
if(ENABLE_TRANSPORT_ZEGO)
    target_compile_definitions(rs_core PRIVATE RS_ENABLE_TRANSPORT_ZEGO)
endif()
if(PLATFORM_rk3576 OR PLATFORM_mr527)
    target_compile_definitions(rs_core PRIVATE RS_DUAL_CAM_PLATFORM)
endif()
if(PLATFORM_rk3576)
    target_include_directories(rs_core PRIVATE
        ${CMAKE_SYSROOT}/usr/include/rockchip
        ${CMAKE_SYSROOT}/usr/include/rga
        ${OPENCV_DIR}/include/opencv4)
endif()
if(PLATFORM_mr527)
    target_include_directories(rs_core PRIVATE ${OPENCV_DIR}/include/opencv4)
    if(MR527_USE_CEDAR_ENCODER)
        target_include_directories(rs_core PRIVATE ${CEDAR_DIR}/include)
        target_compile_definitions(rs_core PRIVATE USE_CEDAR_ENCODER)
    else()
        target_include_directories(rs_core PRIVATE ${RS_ROOT}/src/video/mr527/x264/include)
    endif()
endif()
# ★ 独立可执行（仅 RS_BUILD_EXECUTABLE=ON 时编译）
if(RS_BUILD_EXECUTABLE)
    add_executable(remote_stream src/main.cpp)
    # --whole-archive: 静态库中后端自注册代码，无人直接引用，链接器默认跳过 → 强制全部拉入
    target_link_libraries(remote_stream
        -Wl,--whole-archive rs_core -Wl,--no-whole-archive
        ${PLATFORM_ENCODER_LIBS}
        ${PLATFORM_AUDIO_LIBS}
        ${PLATFORM_OPENCV_LIBS})

    # POST_BUILD 部署命令（拷贝 .so + yaml 模板）
    include(cmake/post_build.cmake)
endif()

# KVS CA 证书部署说明：
# Amazon_Root_CA_1.pem 需由设备管理员部署到 /etc/ssl/certs/Amazon_Root_CA_1.pem，
# main.cpp 的 InitEnv() 会从该路径加载。不再随编译产物拷贝。

if(RS_BUILD_EXECUTABLE)
    set(PROJECTNAME "remote_stream")
    IF(UNIX)
        if(BUILD_DEBUG)
            ADD_CUSTOM_COMMAND(TARGET ${PROJECTNAME}
                POST_BUILD
                COMMAND cp ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME} ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME}.debug
                COMMAND ${CMAKE_STRIP} ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME}
            )
        endif(BUILD_DEBUG)
    ENDIF(UNIX)
endif()