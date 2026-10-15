# post_build.cmake — POST_BUILD 部署命令：拷贝 .so + yaml 模板到输出目录
# 由顶层 CMakeLists.txt 在 rs_core + remote_stream 定义后 include

# ── cedar 编码器 .so 部署（mr527）──
if(PLATFORM_mr527 AND MR527_USE_CEDAR_ENCODER)
    add_custom_command(TARGET remote_stream POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CEDAR_DIR}/lib/libvencoder.so ${LIBRARY_OUTPUT_PATH}
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CEDAR_DIR}/lib/libcdc_base.so ${LIBRARY_OUTPUT_PATH}
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CEDAR_DIR}/lib/libMemAdapter.so ${LIBRARY_OUTPUT_PATH}
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CEDAR_DIR}/lib/libvenc_base.so ${LIBRARY_OUTPUT_PATH}
        COMMENT "Copying cedar encoder .so → ${LIBRARY_OUTPUT_PATH}")
endif()

# ── OpenCV .so 部署（rk3576 / mr527）──
if(PLATFORM_rk3576 OR PLATFORM_mr527)
    foreach(_so ${PLATFORM_OPENCV_LIBS})
        add_custom_command(TARGET remote_stream POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${_so} ${LIBRARY_OUTPUT_PATH}/
            COMMENT "Copying ${_so} → ${LIBRARY_OUTPUT_PATH}")
    endforeach()
endif()

# ── Agora SDK .so 部署 ──
if(ENABLE_TRANSPORT_AGORA)
    set(AGORA_SO_PATH ${AGORA_DIR}/lib/${AGORA_ARCH}/libagora-rtc-sdk.so)
    if(EXISTS ${AGORA_SO_PATH})
        add_custom_command(TARGET remote_stream POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${AGORA_SO_PATH} ${LIBRARY_OUTPUT_PATH}/
            COMMENT "Copying libagora-rtc-sdk.so → ${LIBRARY_OUTPUT_PATH}")
    else()
        message(WARNING "Agora SDK not found: ${AGORA_SO_PATH}")
    endif()
endif()

# ── Zego SDK .so 部署（ExpressVideo 后端）──
if(ENABLE_TRANSPORT_ZEGO)
    set(ZEGO_SO_PATH ${ZEGO_DIR}/lib/${ZEGO_ARCH}/libZegoExpressEngine.so)
    if(EXISTS ${ZEGO_SO_PATH})
        add_custom_command(TARGET remote_stream POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${ZEGO_SO_PATH} ${LIBRARY_OUTPUT_PATH}/
            COMMENT "Copying libZegoExpressEngine.so → ${LIBRARY_OUTPUT_PATH}")
    else()
        message(WARNING "Zego SDK not found: ${ZEGO_SO_PATH}")
    endif()
endif()

# ── libdatachannel .so 部署（WebRTC 后端）──
if(ENABLE_TRANSPORT_WEBRTC)
    set(WEBRTC_REAL_SO ${WEBRTC_DIR}/lib/${WEBRTC_ARCH}/libdatachannel.so.0.24.5)
    if(EXISTS ${WEBRTC_REAL_SO})
        add_custom_command(TARGET remote_stream POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${WEBRTC_REAL_SO} ${LIBRARY_OUTPUT_PATH}/libdatachannel.so.0.24
            COMMAND ${CMAKE_COMMAND} -E rm -f ${LIBRARY_OUTPUT_PATH}/libdatachannel.so
            COMMENT "Copying libdatachannel.so.0.24 → ${LIBRARY_OUTPUT_PATH}")
    else()
        message(WARNING "libdatachannel not found: ${WEBRTC_REAL_SO}")
    endif()
    if(PLATFORM_mr527)
        # 与 CMakeLists.txt 中链接用的是同一份库（仓库级 third_party）
        set(OPENSSL3_DIR ${TOP_CMAKE_DIR}/third_party/openssl/lib/mr527)
        foreach(_ssl_lib libssl.so.3 libcrypto.so.3)
            if(EXISTS ${OPENSSL3_DIR}/${_ssl_lib})
                add_custom_command(TARGET remote_stream POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        ${OPENSSL3_DIR}/${_ssl_lib} ${LIBRARY_OUTPUT_PATH}/
                    COMMENT "Copying ${_ssl_lib} → ${LIBRARY_OUTPUT_PATH}")
            else()
                message(WARNING "OpenSSL 3 not found: ${OPENSSL3_DIR}/${_ssl_lib}")
            endif()
        endforeach()
    endif()
endif()

# ── yaml 配置模板部署 ──
add_custom_command(TARGET remote_stream POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${RS_ROOT}/config/remote_stream.yaml
        ${EXECUTABLE_OUTPUT_PATH}/remote_stream.yaml
    COMMENT "Copying remote_stream.yaml → ${EXECUTABLE_OUTPUT_PATH}/remote_stream.yaml")
