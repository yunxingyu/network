project(mower_iot)

set(CMAKE_BUILD_TYPE "Release")
SET(CMAKE_EXE_LINKER_FLAGS "-Wl,-gc-sections -z noexecstack ")

option (BUILD_DBUS_BLE      "BUILD DBUS BLE"      OFF)
message("BUILD_DBUS_BLE:${BUILD_DBUS_BLE}")

include("./ble/ble_build.cmake")

file(GLOB_RECURSE SRC_LIST
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
)


# 使用 file(GLOB ...) 获取路径下的所有文件  
file(GLOB_RECURSE IOT_INC_LISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")  
# message("IOT_INC_LISTS:${IOT_INC_LISTS}")
# 遍历所有文件，并添加它们的路径到编译器的 include 路径中  
foreach(IOT_INC_LIST ${IOT_INC_LISTS})  
  # 获取文件的相对路径  
  get_filename_component(RELATIVE_PATH "${IOT_INC_LIST}" PATH)  
  # message("RELATIVE_PATH:${RELATIVE_PATH}")
  # 将相对路径添加到 include 路径中  
  include_directories("${RELATIVE_PATH}")  
endforeach()

MAKE_BINARY_OBJECT(iot.json)

# message("COMMON_LIB:${COMMON_LIB}")
# message("LIB_SOURCES:${LIB_SOURCES}")

LIST(APPEND SRC_LIST ${BLE_SRC_LIST})
ADD_EXECUTABLE(iot ${SRC_LIST} ${CMAKE_BINARY_DIR}/iot.json.o)
TARGET_LINK_LIBRARIES(iot mpc curl mqttc ssl crypto nghttp2 wolfssl ${COMMON_LIB} ${LIB_SOURCES})

set(PROJECTNAME "iot")
# IF (UNIX)
#     if(BUILD_DEBUG)
#       ADD_CUSTOM_COMMAND(TARGET ${PROJECTNAME}
#               POST_BUILD
#               # 原始文件保存为debug后缀文件
#               COMMAND cp ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME} ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME}.debug
#               # 压缩exe文件体积
#               COMMAND ${CMAKE_STRIP} ${EXECUTABLE_OUTPUT_PATH}/${PROJECTNAME}
#       )
#     endif(BUILD_DEBUG)
# ENDIF (UNIX)