

SET(BLE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ble/btmg")
message("BLE_SOURCE_DIR:${BLE_SOURCE_DIR}")

file(GLOB_RECURSE BLE_SRC_LIST
    "${BLE_SOURCE_DIR}/*.cpp"
    "${BLE_SOURCE_DIR}/*.c"
)

message("BLE_SRC_LIST:${BLE_SRC_LIST}")
# 使用 file(GLOB ...) 获取路径下的所有文件  
file(GLOB_RECURSE BLE_INC_LISTS "${BLE_SOURCE_DIR}/*.h")  
#message("BLE_INC_LISTS:${BLE_INC_LISTS}")
# 遍历所有文件，并添加它们的路径到编译器的 include 路径中  
foreach(BLE_INC_LIST ${BLE_INC_LISTS})  
  # 获取文件的相对路径  
  get_filename_component(RELATIVE_PATH "${BLE_INC_LIST}" PATH)  
  message("RELATIVE_PATH:${RELATIVE_PATH}")
  # 将相对路径添加到 include 路径中  
  include_directories("${RELATIVE_PATH}")  
endforeach()

# get_filename_component(PARENT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)  
# get_filename_component(GRANDPARENT_DIR "${PARENT_DIR}/.." ABSOLUTE)
# # message(${PARENT_DIR})
# set(LIB_SOURCES
#     ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libglib-2.0.a
#     ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libbluetooth.a
#     ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libdbus-1.so
#     ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libgdbus-internal.a
#     ${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/libiconv-stub/lib/libiconv.a
# )

# INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/include/dbus-1.0/)
# INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/dbus-1.0/include/)
# INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/include/glib-2.0/)
# INCLUDE_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/include/glib-2.0/glib/)

#LINK_DIRECTORIES(${PARENT_DIR}/toolchains/mr527-aarch64-gcc-12.3/usr/lib/)

SET(BTMG_LIB z m gcc_s  c asound gio-2.0 glib-2.0.so.0 gobject-2.0.so.0 gmodule-2.0.so.0 ffi.so.7 json-c bluetooth dbus-1 wirelesscom resolv btmg)
SET(BTMG_LIB_A libshared-mainloop.a bluetooth-internal.a)

set(LIB_SOURCES ${BTMG_LIB} ${BTMG_LIB_A})

message("LIB_SOURCES:${LIB_SOURCES}")
