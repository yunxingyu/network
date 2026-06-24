SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -pthread")

# SET(CMAKE_BUILD_TYPE "Release")
# SET(CMAKE_EXE_LINKER_FLAGS "-Wl,-gc-sections -z noexecstack")
# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -march=native")
# set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -march=native")
SET(BUILD_TEST OFF)
###########
# aws-crt-cpp
###########
if(PLATFORM_rk3576)
    function(aws_use_package package_name)
        set(DEP_AWS_LIBS ${DEP_AWS_LIBS} ${TOP_CMAKE_DIR}/third_party/aws-crt-cpp/lib/rk3576/lib${package_name}.so PARENT_SCOPE)
    endfunction()
elseif(PLATFORM_mr527)
    function(aws_use_package package_name)
        set(DEP_AWS_LIBS ${DEP_AWS_LIBS} ${TOP_CMAKE_DIR}/third_party/aws-crt-cpp/lib/mr527/lib${package_name}.so PARENT_SCOPE)
    endfunction()
endif()

aws_use_package(s2n)
aws_use_package(aws-c-http)
aws_use_package(aws-c-mqtt)
aws_use_package(aws-c-cal)
aws_use_package(aws-c-auth)
aws_use_package(aws-c-common)
aws_use_package(aws-c-compression)
aws_use_package(aws-c-sdkutils)
aws_use_package(aws-c-io)
aws_use_package(aws-crt-cpp)

########################################
# 第三方 curl + OpenSSL 3（与 setup_curl.sh / setup_openssl.sh 输出一致）
# mr527 交叉编译时优先使用，避免工具链内旧版 OpenSSL 与 curl 8 不兼容
########################################
set(CURL_INSTALL_DIR "${TOP_CMAKE_DIR}/third_party/curl-8.18.0/curl-8.18.0/output/mr527")
set(OPENSSL_INSTALL_DIR "${TOP_CMAKE_DIR}/third_party/openssl/openssl-3.0.19/output/mr527")
if(PLATFORM_NAME STREQUAL "mr527")
    if(EXISTS "${CURL_INSTALL_DIR}/include" AND EXISTS "${CURL_INSTALL_DIR}/lib")
        message(STATUS "Using third_party curl: ${CURL_INSTALL_DIR}")
        set(USE_THIRD_PARTY_CURL 1)
    endif()
    if(EXISTS "${OPENSSL_INSTALL_DIR}/include" AND EXISTS "${OPENSSL_INSTALL_DIR}/lib")
        message(STATUS "Using third_party OpenSSL: ${OPENSSL_INSTALL_DIR}")
        set(USE_THIRD_PARTY_OPENSSL 1)
    endif()
endif()

FILE(GLOB_RECURSE SRC_LIST
    "${TOP_CMAKE_DIR}/network/src/interface/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/http/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/mqtt/*.cpp"
    # "${TOP_CMAKE_DIR}/network/src/common/ble/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/4G/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/shm/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/path/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/map/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/protocol/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/rtk/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/paltform/aws/aws_iot/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/paltform/aws/aws_s3/*.cpp"

    # TODO。 要包含iRobot相关代码 这里要研究要不要新建一个cmakelists
    "${TOP_CMAKE_DIR}/network/src/paltform/iRobot/irobotsdkipc/src/*.c"
    "${TOP_CMAKE_DIR}/network/src/paltform/iRobot/*.cpp"

    "${TOP_CMAKE_DIR}/network/src/service/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/business_service/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/business_service/handle/distribution_network/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/business_service/handle/param_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/business_service/handle/ctrl_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/business_service/handle/task_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/business_service/handle/map_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/status_manager/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/status_manager_service/data/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/log_cloud_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/map_cloud_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/record_cloud_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/data_point_cloud_handle/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/interface/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/service/event_service/*.cpp"
    "${TOP_CMAKE_DIR}/network/src/main.cpp"
)

#对蓝牙平台进行判断
IF(NOT DEFINED PLATFORM_rk3576)
    option (PLATFORM_rk3576       "Use Pockchip  rk3576 Platform"       OFF)
ENDIF()
IF(NOT DEFINED PLATFORM_mr527)
    option (PLATFORM_mr527        "Use SigmaStar mr527 Platform"        OFF)
ENDIF()
if(PLATFORM_rk3576)
    FILE(GLOB BLE_SRC_LIST 
        "${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/*.cpp"
        "${TOP_CMAKE_DIR}/network/src/common/ble/*.cpp"
    )
    MESSAGE(STATUS "============== Building with PLATFORM_rk3576")
elseif(PLATFORM_mr527)
    ###########
    # aws-crt-cpp
    ###########
    function(aws_use_package package_name)
        set(DEP_AWS_LIBS ${DEP_AWS_LIBS} ${TOP_CMAKE_DIR}/third_party/aws-crt-cpp/lib/mr527/lib${package_name}.so PARENT_SCOPE)
    endfunction()

    FILE(GLOB BLE_SRC_LIST 
        "${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/mr527/*.cpp"
        "${TOP_CMAKE_DIR}/network/src/common/ble/*.cpp"
    )
    MESSAGE(STATUS "============== Building with PLATFORM_mr527")
endif()

ADD_EXECUTABLE(${PROJECT_NAME} ${SRC_LIST} ${BLE_SRC_LIST})

if(PLATFORM_rk3576)
    TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PUBLIC
        ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/include/
        ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/)
    # link_directories(${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/lib/lib64)
    target_link_directories(${PROJECT_NAME} PRIVATE ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/lib/lib64)
    set(LIB_SOURCES rkwifibt)
elseif(PLATFORM_mr527)
    TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PUBLIC
        ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/mr527/include/
        ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/mr527/)
    SET(BTMG_LIB z m gcc_s  c asound gio-2.0 glib-2.0.so.0 gobject-2.0.so.0 gmodule-2.0.so.0 ffi.so.7 json-c bluetooth dbus-1 wirelesscom resolv btmg)
    SET(BTMG_LIB_A libshared-mainloop.a bluetooth-internal.a)

    set(LIB_SOURCES ${BTMG_LIB} ${BTMG_LIB_A})
endif()

# 添加IoT平台编译定义
TARGET_COMPILE_DEFINITIONS(${PROJECT_NAME} PRIVATE IOT_PLATFORM_NAME=${IOT_PLATFORM_NAME})

# rk3576 启用链路层 AES-CCM 加密，默认走 SECURE_LINK（应用层 AES/CRC 关闭），首包探测后可兼容旧 App
if(PLATFORM_rk3576)
    TARGET_COMPILE_DEFINITIONS(${PROJECT_NAME} PRIVATE BLE_DISABLE_APP_ENCRYPT=1)
    MESSAGE(STATUS "BLE app-layer AES-128: DISABLED default (link-layer AES-CCM); dual-stack runtime per-connection")
    MESSAGE(STATUS "BLE TX format: runtime per-connection (LEGACY_AES=AES+pad+CRC / SECURE_LINK=plaintext), RX tolerant")
else()
    MESSAGE(STATUS "BLE app-layer AES-128: ENABLED (AES-128 ECB)")
endif()

# 使用 third_party curl/OpenSSL 时加入头文件与库路径
if(USE_THIRD_PARTY_CURL)
    TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PRIVATE ${CURL_INSTALL_DIR}/include)
    TARGET_LINK_DIRECTORIES(${PROJECT_NAME} PRIVATE ${CURL_INSTALL_DIR}/lib)
endif()
if(USE_THIRD_PARTY_OPENSSL)
    TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PRIVATE ${OPENSSL_INSTALL_DIR}/include)
    TARGET_LINK_DIRECTORIES(${PROJECT_NAME} PRIVATE ${OPENSSL_INSTALL_DIR}/lib)
endif()

TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PUBLIC 
    ${TOP_CMAKE_DIR}/third_party/aws-crt-cpp/include/
    ${TOP_CMAKE_DIR}/network/src/utils/
    ${TOP_CMAKE_DIR}/network/src/utils/nlohmann_json/include/
    ${TOP_CMAKE_DIR}/network/src/interface/
    ${TOP_CMAKE_DIR}/network/src/common/http/
    ${TOP_CMAKE_DIR}/network/src/common/mqtt/
    ${TOP_CMAKE_DIR}/network/src/common/ble/
    ${TOP_CMAKE_DIR}/network/src/common/4G/
    ${TOP_CMAKE_DIR}/network/src/common/shm/
    ${TOP_CMAKE_DIR}/network/src/common/path/
    ${TOP_CMAKE_DIR}/network/src/common/map/
    ${TOP_CMAKE_DIR}/network/src/common/protocol/
    ${TOP_CMAKE_DIR}/network/src/common/protocol/define/
    ${TOP_CMAKE_DIR}/network/src/common/rtk/
    ${TOP_CMAKE_DIR}/network/src/paltform/aws/aws_iot/
    ${TOP_CMAKE_DIR}/network/src/paltform/aws/aws_s3/

    # TODO。 要包含iRobot相关代码 这里要研究要不要新建一个cmakelists
    ${TOP_CMAKE_DIR}/network/src/paltform/iRobot/irobotsdkipc/inc/
    ${TOP_CMAKE_DIR}/network/src/paltform/iRobot/

    ${TOP_CMAKE_DIR}/network/src/service/
    ${TOP_CMAKE_DIR}/network/src/service/business_service/
    ${TOP_CMAKE_DIR}/network/src/service/business_service/handle/distribution_network/
    ${TOP_CMAKE_DIR}/network/src/service/business_service/handle/param_handle/
    ${TOP_CMAKE_DIR}/network/src/service/business_service/handle/ctrl_handle/
    ${TOP_CMAKE_DIR}/network/src/service/business_service/handle/task_handle/
    ${TOP_CMAKE_DIR}/network/src/service/business_service/handle/map_handle/
    ${TOP_CMAKE_DIR}/network/src/service/status_manager_service/
    ${TOP_CMAKE_DIR}/network/src/service/status_manager_service/data/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/log_cloud_handle/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/map_cloud_handle/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/record_cloud_handle/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/data_point_cloud_handle/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/handle/rtk_cloud_handle/
    ${TOP_CMAKE_DIR}/network/src/service/cloud_file_service/interface/
    ${TOP_CMAKE_DIR}/network/src/service/event_service/
)


TARGET_LINK_LIBRARIES(${PROJECT_NAME} mpc curl ssl crypto nghttp2 wolfssl ${COMMON_LIB} ${LIB_SOURCES} ${DEP_AWS_LIBS} )

if(BUILD_TEST)
#################################################
##     TEST_MQTT
##################################################
FILE(GLOB_RECURSE TEST_SRC_LIST
    "${TOP_CMAKE_DIR}/network/src/common/test/test_mqtt.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/mqtt/*.cpp"
)

ADD_EXECUTABLE(${PROJECT_NAME}_test_mqtt ${TEST_SRC_LIST})


TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME}_test_mqtt PUBLIC 
    ${TOP_CMAKE_DIR}/third_party/aws-crt-cpp/include/
    ${TOP_CMAKE_DIR}/network/src/common/mqtt/
)
if(USE_THIRD_PARTY_CURL)
    TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME}_test_mqtt PRIVATE ${CURL_INSTALL_DIR}/include)
    TARGET_LINK_DIRECTORIES(${PROJECT_NAME}_test_mqtt PRIVATE ${CURL_INSTALL_DIR}/lib)
endif()
if(USE_THIRD_PARTY_OPENSSL)
    TARGET_LINK_DIRECTORIES(${PROJECT_NAME}_test_mqtt PRIVATE ${OPENSSL_INSTALL_DIR}/lib)
endif()
TARGET_LINK_LIBRARIES(${PROJECT_NAME}_test_mqtt mpc curl ${COMMON_LIB} ${LIB_SOURCES} ${DEP_AWS_LIBS})

##################################################
### TEST_HTTP
##################################################
FILE(GLOB_RECURSE TEST_HTTP_SRC_LIST
    "${TOP_CMAKE_DIR}/network/src/common/test/test_http.cpp"
    "${TOP_CMAKE_DIR}/network/src/common/http/*.cpp"
)

ADD_EXECUTABLE(${PROJECT_NAME}_test_http ${TEST_HTTP_SRC_LIST})


TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME}_test_http PUBLIC 
    ${TOP_CMAKE_DIR}/network/src/utils/nlohmann_json/include/
    ${TOP_CMAKE_DIR}/network/src/common/http/
)
if(USE_THIRD_PARTY_CURL)
    TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME}_test_http PRIVATE ${CURL_INSTALL_DIR}/include)
    TARGET_LINK_DIRECTORIES(${PROJECT_NAME}_test_http PRIVATE ${CURL_INSTALL_DIR}/lib)
endif()
if(USE_THIRD_PARTY_OPENSSL)
    TARGET_LINK_DIRECTORIES(${PROJECT_NAME}_test_http PRIVATE ${OPENSSL_INSTALL_DIR}/lib)
endif()
TARGET_LINK_LIBRARIES(${PROJECT_NAME}_test_http mpc curl ${COMMON_LIB} ${LIB_SOURCES})

endif()

##################################################
## BLE NI Demo (rk3576 only)
##  BLE Notify/Indicate 共存测试，仅 rk3576 平台
##################################################
if(PLATFORM_rk3576)
    ADD_EXECUTABLE(ble_ni_demo
        ${TOP_CMAKE_DIR}/network/src/common/test/ble_ni_demo.c
    )
    TARGET_INCLUDE_DIRECTORIES(ble_ni_demo PRIVATE
        ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/include/
        ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/
    )
    TARGET_LINK_DIRECTORIES(ble_ni_demo PRIVATE
        ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/lib/lib64
    )
    TARGET_LINK_LIBRARIES(ble_ni_demo rkwifibt pthread)
    MESSAGE(STATUS "BLE NI Demo: ENABLED (ble_ni_demo target)")
else()
    MESSAGE(STATUS "BLE NI Demo: SKIPPED (rk3576 only)")
endif()

set(PROJECTNAME "iot")
IF (UNIX)
    if(BUILD_DEBUG)
        ADD_CUSTOM_COMMAND(TARGET ${PROJECTNAME}
            POST_BUILD
            # 原始文件保存为debug后缀文件
            COMMAND cp ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME} ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME}.debug
            # 压缩exe文件体积
            COMMAND ${CMAKE_STRIP} ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME}
        )
    endif(BUILD_DEBUG)
ENDIF (UNIX)