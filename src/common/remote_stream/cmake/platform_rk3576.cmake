# platform_rk3576.cmake — RK3576 平台：MPP 硬编码 + RGA 旋转 + ALSA 音频 + OpenCV 双摄

list(APPEND RS_CORE_SRC
    ${RS_ROOT}/src/video/rk3576/mpp_video_encoder.cpp
    ${RS_ROOT}/src/audio/rk3576/alsa_audio_player.cpp
    ${RS_ROOT}/src/pipeline/cam_aligner.cpp)

set(PLATFORM_ENCODER_LIBS rockchip_mpp rga)
set(PLATFORM_AUDIO_LIBS asound)

# OpenCV（L2 双摄差分门控融合）—— CMAKE_SOURCE_DIR 始终指向项目根
set(OPENCV_DIR ${CMAKE_SOURCE_DIR}/third_party/opencv-4.8.0)
link_directories(${OPENCV_DIR}/lib/${PLATFORM_NAME})
set(PLATFORM_OPENCV_LIBS
    ${OPENCV_DIR}/lib/${PLATFORM_NAME}/libopencv_core.so
    ${OPENCV_DIR}/lib/${PLATFORM_NAME}/libopencv_imgproc.so
    ${OPENCV_DIR}/lib/${PLATFORM_NAME}/libopencv_features2d.so
    ${OPENCV_DIR}/lib/${PLATFORM_NAME}/libopencv_calib3d.so
    ${OPENCV_DIR}/lib/${PLATFORM_NAME}/libopencv_flann.so)

# 导出给父级 CMake（链接用全路径，POST_BUILD 用文件名）
set(RS_OPENCV_NEEDED TRUE PARENT_SCOPE)
set(OPENCV_DIR ${OPENCV_DIR} PARENT_SCOPE)
# POST_BUILD 拷贝用：仅文件名
set(RS_OPENCV_SO_NAMES libopencv_core.so libopencv_imgproc.so libopencv_features2d.so
    libopencv_calib3d.so libopencv_flann.so PARENT_SCOPE)
