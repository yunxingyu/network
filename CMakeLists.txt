project(iot CXX)

SET(IOT_PLATFORM "AWS_IOT")

IF("${IOT_PLATFORM}" MATCHES "AWS_IOT")
    add_subdirectory(${TOP_CMAKE_DIR}/network/product/aws)
ENDIF()

