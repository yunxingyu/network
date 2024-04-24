project(mower_iot)

file(GLOB_RECURSE SRC_LIST
    "${CMAKE_CURRENT_SOURCE_DIR}/src/aws_iot/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/aws_iot/aws_v4/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ble/ble_client.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ble/application_frame.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ble/ble_sdk/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/wifi/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)
get_filename_component(PARENT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)  
get_filename_component(GRANDPARENT_DIR "${PARENT_DIR}/.." ABSOLUTE)
# message(${PARENT_DIR})
set(LIB_SOURCES
    ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libglib-2.0.a
    ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libbluetooth.a
    ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libdbus-1.so
    ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libgdbus-internal.a
    ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libiconv-stub/lib/libiconv.a
)
INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/include/)
INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/include/dbus-1.0/)
INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/dbus-1.0/include/)
INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/include/glib-2.0/)
INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/include/glib-2.0/glib/)
INCLUDE_DIRECTORIES(${CMAKE_CURRENT_SOURCE_DIR}/src/ble/ble_sdk/)
INCLUDE_DIRECTORIES(${CMAKE_CURRENT_SOURCE_DIR}/src/ble/)
INCLUDE_DIRECTORIES(${CMAKE_CURRENT_SOURCE_DIR}/src/)
INCLUDE_DIRECTORIES(${CMAKE_CURRENT_SOURCE_DIR}/src/wifi/)
INCLUDE_DIRECTORIES(${CMAKE_CURRENT_SOURCE_DIR}/src/aws_iot/)
INCLUDE_DIRECTORIES(${CMAKE_CURRENT_SOURCE_DIR}/src/aws_iot/aws_v4/)
MAKE_BINARY_OBJECT(iot.json)

ADD_EXECUTABLE(iot ${SRC_LIST} ${CMAKE_BINARY_DIR}/iot.json.o)
TARGET_LINK_LIBRARIES(iot mpc curl mqttc ssl crypto nghttp2 wolfssl ${COMMON_LIB} ${LIB_SOURCES})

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