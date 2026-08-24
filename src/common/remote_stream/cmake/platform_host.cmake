# platform_host.cmake — Host 平台：stub 编码器 + stub 音频

list(APPEND RS_CORE_SRC
    ${RS_ROOT}/src/video/host/stub_video_encoder.cpp
    ${RS_ROOT}/src/audio/host/stub_audio_player.cpp)

set(PLATFORM_ENCODER_LIBS)
set(PLATFORM_AUDIO_LIBS)
