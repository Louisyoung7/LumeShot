#include "ui/editor/cropgeometry.h"

CropRect::CropRect(const QSize& imageSize)
    : m_imageSize(imageSize.width() > 0 ? imageSize.width() : 0,
                  imageSize.height() > 0 ? imageSize.height() : 0)
{
    if (!m_imageSize.isEmpty())
        m_rect = QRect(QPoint(0, 0), m_imageSize);
}

QRect CropRect::imageRect() const
{
    if (m_imageSize.isEmpty())
        return {};
    return QRect(QPoint(0, 0), m_imageSize);
}

bool CropRect::moveBy(const QPoint& delta)
{
    if (m_rect.isEmpty())
        return false;

    const int dx = qBound(-m_rect.left(), delta.x(),
                          m_imageSize.width() - 1 - m_rect.right());
    const int dy = qBound(-m_rect.top(), delta.y(),
                          m_imageSize.height() - 1 - m_rect.bottom());
    return applyRect(m_rect.translated(dx, dy));
}

bool CropRect::resize(Handle handle, const QPoint& delta)
{
    if (m_rect.isEmpty() || handle == Handle::None)
        return false;
    if (handle == Handle::Move)
        return moveBy(delta);

    int left = m_rect.left();
    int top = m_rect.top();
    int right = m_rect.right();
    int bottom = m_rect.bottom();
    const int maxX = m_imageSize.width() - 1;
    const int maxY = m_imageSize.height() - 1;

    // 各边独立收束到原图范围，并保留至少 kMinSize，拖过头时不会翻转。
    switch (handle) {
    case Handle::TopLeft:
        left = qBound(0, left + delta.x(), right - kMinSize + 1);
        top = qBound(0, top + delta.y(), bottom - kMinSize + 1);
        break;
    case Handle::Top:
        top = qBound(0, top + delta.y(), bottom - kMinSize + 1);
        break;
    case Handle::TopRight:
        top = qBound(0, top + delta.y(), bottom - kMinSize + 1);
        right = qBound(left + kMinSize - 1, right + delta.x(), maxX);
        break;
    case Handle::Right:
        right = qBound(left + kMinSize - 1, right + delta.x(), maxX);
        break;
    case Handle::BottomRight:
        right = qBound(left + kMinSize - 1, right + delta.x(), maxX);
        bottom = qBound(top + kMinSize - 1, bottom + delta.y(), maxY);
        break;
    case Handle::Bottom:
        bottom = qBound(top + kMinSize - 1, bottom + delta.y(), maxY);
        break;
    case Handle::BottomLeft:
        left = qBound(0, left + delta.x(), right - kMinSize + 1);
        bottom = qBound(top + kMinSize - 1, bottom + delta.y(), maxY);
        break;
    case Handle::Left:
        left = qBound(0, left + delta.x(), right - kMinSize + 1);
        break;
    case Handle::Move:
    case Handle::None:
        return false;
    }

    return applyRect(QRect(QPoint(left, top), QPoint(right, bottom)));
}

bool CropRect::isFullImage() const
{
    return !m_rect.isEmpty() && m_rect == imageRect();
}

bool CropRect::applyRect(const QRect& rect)
{
    if (rect.isEmpty() || rect == m_rect)
        return false;
    m_rect = rect;
    return true;
}

QImage cropImage(const QImage& image, const QRect& physicalRect)
{
    const QRect normalized = physicalRect.normalized();
    if (image.isNull() || normalized.isEmpty())
        return {};

    const QRect target = normalized.intersected(image.rect());
    if (target.isEmpty())
        return {};

    QImage cropped = image.copy(target);
    if (cropped.isNull())
        return {};

    // QImage::copy 不一定保留 DPR，裁剪后显式恢复，避免逻辑尺寸变化。
    cropped.setDevicePixelRatio(image.devicePixelRatio());
    return cropped;
}
