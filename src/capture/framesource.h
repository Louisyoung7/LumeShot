// 模块 capture：抓屏源抽象——controller 只依赖接口，便于替换 X11 Shm 等实现。
#pragma once

#include <QImage>
#include <QRect>

class FrameSource {
public:
    virtual ~FrameSource() = default;

    // region 使用虚拟桌面的 Qt 逻辑坐标
    virtual QImage grab(const QRect& region) = 0;
};
