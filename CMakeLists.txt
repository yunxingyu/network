project(iot_test CXX)

SET(IOT_PLATFORM "AWS_IOT")

IF("${IOT_PLATFORM}" MATCHES "AWS_IOT")
    add_subdirectory(product/aws)
ENDIF()

