// 模块 ui：裁剪几何——物理像素裁剪矩形的移动、边角缩放与图像裁剪，不依赖界面。
#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QSize>

class CropRect {
public:
    enum class Handle {
        None,
        TopLeft,
        Top,
        TopRight,
        Right,
        BottomRight,
        Bottom,
        BottomLeft,
        Left,
        Move
    };

    static constexpr int kMinSize = 1;

    explicit CropRect(const QSize& imageSize);

    QSize imageSize() const { return m_imageSize; }
    QRect rect() const { return m_rect; }
    QRect imageRect() const;

    // 返回矩形是否发生变化；结果始终限制在原图范围内，不允许翻转或小于最小尺寸。
    bool moveBy(const QPoint& delta);
    bool resize(Handle handle, const QPoint& delta);

    bool isFullImage() const;

private:
    bool applyRect(const QRect& rect);

    QSize m_imageSize;
    QRect m_rect;
};

// 按物理像素矩形裁剪图像，保留原图 DPR；矩形会先规范化并与图像求交。
QImage cropImage(const QImage& image, const QRect& physicalRect);
