project(iot CXX)

# 如果没有指定IOT_PLATFORM，默认为aws
IF(NOT DEFINED IOT_PLATFORM)
    SET(IOT_PLATFORM "aws")
ENDIF()

# 转换为大写用于匹配
STRING(TOUPPER ${IOT_PLATFORM} IOT_PLATFORM_UPPER)

IF("${IOT_PLATFORM_UPPER}" MATCHES "AWS")
    SET(IOT_PLATFORM_NAME 1)
    SET(IOT_PLATFORM_STRING "AWS_IOT")
    MESSAGE(STATUS "Using AWS IoT platform - product directory: network/product/aws")
    add_subdirectory(${TOP_CMAKE_DIR}/network/product/aws)
ELSEIF("${IOT_PLATFORM_UPPER}" MATCHES "IROBOT")
    SET(IOT_PLATFORM_NAME 2)
    SET(IOT_PLATFORM_STRING "IROBOT_IOT")
    MESSAGE(STATUS "Using iRobot IoT platform - product directory: network/product/iRobot")
    add_subdirectory(${TOP_CMAKE_DIR}/network/product/iRobot)
ELSE()
    MESSAGE(FATAL_ERROR "Unsupported IoT platform: ${IOT_PLATFORM}. Supported platforms: aws, irobot")
    SET(IOT_PLATFORM_NAME 1)
    SET(IOT_PLATFORM_STRING "AWS_IOT")
    MESSAGE(STATUS "Using AWS IoT platform - product directory: network/product/aws")
    add_subdirectory(${TOP_CMAKE_DIR}/network/product/aws)
ENDIF()

#对平台进行判断
# IF(NOT DEFINED PLATFORM_rk3576)
#     option (PLATFORM_rk3576       "Use Pockchip  rk3576 Platform"       OFF)
# ENDIF()
# IF(NOT DEFINED PLATFORM_mr527)
#     option (PLATFORM_mr527        "Use SigmaStar mr527 Platform"        OFF)
# ENDIF()
# if(PLATFORM_rk3576)
#     TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PUBLIC
#     ${TOP_CMAKE_DIR}/network/src/common/ble/ble_sdk/rk3576/include/)
#     MESSAGE(STATUS "============== Building with PLATFORM_rk3576")
# elseif(PLATFORM_mr527)
#     TARGET_INCLUDE_DIRECTORIES(${PROJECT_NAME} PUBLIC
#     ${TOP_CMAKE_DIR}/network/src/component/ble/ble_sdk/mr527/include/
#     ${TOP_CMAKE_DIR}/network/src/component/ble/ble_sdk/mr527/)
#     MESSAGE(STATUS "============== Building with PLATFORM_mr527")
# endif()

MESSAGE(STATUS "Building with IoT platform: ${IOT_PLATFORM} (${IOT_PLATFORM_NAME})")

