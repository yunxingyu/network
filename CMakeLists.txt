project(mower_iot)

file(GLOB_RECURSE SRC_LIST
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

MAKE_BINARY_OBJECT(iot.json)

ADD_EXECUTABLE(iot ${SRC_LIST} ${CMAKE_BINARY_DIR}/iot.json.o)
TARGET_LINK_LIBRARIES(iot mpc curl mqttc ssl crypto ${COMMON_LIB})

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