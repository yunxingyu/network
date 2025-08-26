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

MESSAGE(STATUS "Building with IoT platform: ${IOT_PLATFORM} (${IOT_PLATFORM_NAME})")

