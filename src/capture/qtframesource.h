// 模块 capture：基于 Qt6 QScreen::grabWindow 的抓屏源。
#pragma once

#include "capture/framesource.h"

class QtFrameSource final : public FrameSource {
public:
    QImage grab(const QRect& region) override;
};
