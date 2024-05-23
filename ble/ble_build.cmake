
message("BUILD_DBUS_BLE:${BUILD_DBUS_BLE}")

SET(BLE_TOP_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ble")
if(BUILD_DBUS_BLE)
    # set(BLE_DIR "dbus")
    include("${BLE_TOP_SOURCE_DIR}/dbus/dbus_ble_build.cmake")
else()
    # set(BLE_DIR "btmg")
    # set(BLE_DIR "dbus")
    include("${BLE_TOP_SOURCE_DIR}/btmg/btmg_ble_build.cmake")
endif()



# message("BLE_DIR:${BLE_DIR}")
# message("BLE_TOP_SOURCE_DIR:${BLE_TOP_SOURCE_DIR}")


# file(GLOB_RECURSE BLE_SRC_LIST
#     "${BLE_TOP_SOURCE_DIR}/${BLE_DIR}/*.cpp"
#     "${BLE_TOP_SOURCE_DIR}/${BLE_DIR}/*.c"
# )

# message("BLE_SRC_LIST:${BLE_SRC_LIST}")
# # 使用 file(GLOB ...) 获取路径下的所有文件  
# file(GLOB_RECURSE BLE_INC_LISTS "${BLE_TOP_SOURCE_DIR}/${BLE_DIR}/*.h")  
# message("BLE_INC_LISTS:${BLE_INC_LISTS}")
# # 遍历所有文件，并添加它们的路径到编译器的 include 路径中  
# foreach(BLE_INC_LIST ${BLE_INC_LISTS})  
#   # 获取文件的相对路径  
#   get_filename_component(RELATIVE_PATH "${BLE_INC_LIST}" PATH)  
#   message("RELATIVE_PATH:${RELATIVE_PATH}")
#   # 将相对路径添加到 include 路径中  
#   include_directories("${RELATIVE_PATH}")  
# endforeach()

