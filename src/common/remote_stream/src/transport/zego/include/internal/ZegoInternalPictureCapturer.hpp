#pragma once

#include "../ZegoExpressDefines.h"
#include "../ZegoExpressEventHandler.h"
#include "../ZegoExpressInterface.h"

#include "ZegoInternalBase.h"
#include "ZegoInternalBridge.h"

ZEGO_DISABLE_DEPRECATION_WARNINGS

namespace ZEGO {
namespace EXPRESS {

class ZegoExpressPictureCapturerImpl : public IZegoPictureCapturer {
  public:
    ZegoExpressPictureCapturerImpl(ZegoExpressEngineBridge *internal_origin_bradge, int index)
        : internal_origin_bradge_(internal_origin_bradge), index_(index) {}
    ~ZegoExpressPictureCapturerImpl() {}

    // IZegoPictureCapturer
    virtual int getIndex() override { return index_; }

    virtual void setPath(const std::string &path) override {
        oInternalOriginBridge->setPictureCapturerPath(index_, path);
    }

  private:
    ZegoExpressEngineBridge *internal_origin_bradge_ = nullptr;
    int index_ = -1;
};

} // namespace EXPRESS
} // namespace ZEGO
