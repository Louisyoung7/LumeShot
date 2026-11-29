#include "capture/qtframesource.h"

#include "capture/screencapture.h"

QImage QtFrameSource::grab(const QRect& region)
{
    return ScreenCapture::grabRegion(region).toImage();
}
