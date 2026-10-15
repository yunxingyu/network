# platform_mr527.cmake — MR527 平台：cedar/x264 编码 + ALSA 音频 + OpenCV 双摄

list(APPEND RS_CORE_SRC
    ${RS_ROOT}/src/audio/mr527/mr527_audio_player.cpp
    ${RS_ROOT}/src/pipeline/cam_aligner.cpp)

set(PLATFORM_AUDIO_LIBS asound)

# cedar 硬件编码（默认）或 x264 软件兜底
set(CEDAR_DIR ${RS_ROOT}/src/video/mr527/cedar)
if(MR527_USE_CEDAR_ENCODER)
    list(APPEND RS_CORE_SRC
        ${RS_ROOT}/src/video/mr527/mr527_video_encoder.cpp)
    link_directories(${CEDAR_DIR}/lib)
    set(PLATFORM_ENCODER_LIBS ${CEDAR_DIR}/lib/libvencoder.so m)
else()
    list(APPEND RS_CORE_SRC
        ${RS_ROOT}/src/video/mr527/mr527_video_encoder_x264.cpp)
    link_directories(${RS_ROOT}/src/video/mr527/x264/lib)
    set(PLATFORM_ENCODER_LIBS x264 m)
endif()

# OpenCV（L2 双摄差分门控融合）
set(OPENCV_DIR ${CMAKE_SOURCE_DIR}/third_party/opencv-4.8.0)
link_directories(${OPENCV_DIR}/lib/${PLATFORM_NAME})
set(PLATFORM_OPENCV_LIBS
    libopencv_core.so libopencv_imgproc.so libopencv_features2d.so
    libopencv_calib3d.so libopencv_flann.so)

# 导出 CEDAR_DIR 给父级 CMake
set(CEDAR_DIR ${CEDAR_DIR} PARENT_SCOPE)
