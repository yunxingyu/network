
# message("BUILD_DBUS_BLE:${BUILD_DBUS_BLE}")

SET(BLE_TOP_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ble")
if(BUILD_DBUS_BLE)
    # set(BLE_DIR "dbus")
    include("${BLE_TOP_SOURCE_DIR}/dbus/dbus_ble_build.cmake")
else()
    # set(BLE_DIR "btmg")
    # set(BLE_DIR "dbus")
    include("${BLE_TOP_SOURCE_DIR}/btmg/btmg_ble_build.cmake")
endif()





