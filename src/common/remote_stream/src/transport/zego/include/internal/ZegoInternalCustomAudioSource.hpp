#pragma once

#include "../ZegoExpressDefines.h"
#include "../ZegoExpressEventHandler.h"
#include "../ZegoExpressInterface.h"

#include "ZegoInternalBase.h"
#include "ZegoInternalBridge.h"

ZEGO_DISABLE_DEPRECATION_WARNINGS

namespace ZEGO {
namespace EXPRESS {

class ZegoExpressCustomAudioSourceImpl : public IZegoCustomAudioSource {
  public:
    ZegoExpressCustomAudioSourceImpl(ZegoExpressEngineBridge *internal_origin_bradge, int index)
        : internal_origin_bradge_(internal_origin_bradge), audioSourceIndex_(index) {}
    ~ZegoExpressCustomAudioSourceImpl() {}

    // IZegoCustomAudioSource
    virtual int getIndex() override { return audioSourceIndex_; }

    virtual int startCapture() override {
        return internal_origin_bradge_->customAudioSourceStartCapture(audioSourceIndex_);
    }

    virtual int stopCapture() override {
        return internal_origin_bradge_->customAudioSourceStopCapture(audioSourceIndex_);
    }

    virtual int enableAEC(bool enable) override {
        return internal_origin_bradge_->customAudioSourceEnableAEC(audioSourceIndex_, enable);
    }

    virtual int setVolume(int volume) override {
        return internal_origin_bradge_->customAudioSourceSetVolume(audioSourceIndex_, volume);
    }

    virtual int mute(bool mute) override {
        return internal_origin_bradge_->customAudioSourceMute(audioSourceIndex_, mute);
    }

    virtual int pushAudioFrame(unsigned char *data, unsigned int dataLength,
                               ZegoAudioFrameParam param) override {
        zego_audio_frame_param _param;
        _param.channel = static_cast<zego_audio_channel>(param.channel);
        _param.sample_rate = static_cast<zego_audio_sample_rate>(param.sampleRate);
        return internal_origin_bradge_->customAudioSourcePushAudioFrame(audioSourceIndex_, data,
                                                                        dataLength, _param);
    }

  private:
    ZegoExpressEngineBridge *internal_origin_bradge_ = nullptr;
    int audioSourceIndex_ = -1;
};

} // namespace EXPRESS
} // namespace ZEGO
