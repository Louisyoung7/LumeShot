#include "ui/pin/pinwindow.h"

#include "ui/common/theme.h"

#include <QContextMenuEvent>
#include <QCursor>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <cmath>

namespace {
constexpr int kBorderWidth = 2;                        // 亮色边框宽度
constexpr int kEdgeWidth = 1;                          // 边框外侧的深色描边
constexpr qreal kMinScale = 0.1;                       // 通常的缩小下限
constexpr qreal kMaxScale = 8.0;                       // 通常的放大上限
constexpr double kMaxScaledPixels = 40'000'000.0;      // 长图放大后的 pixmap 像素预算

// 长截图原图可能高达 20000 物理像素，直接放到 8 倍会申请数 GB 内存。
// 普通截图维持原有 8 倍上限，只有需要初始适配的长图按像素预算收紧。
qreal maxScaleFor(const QPixmap& pixmap, bool fitted)
{
    if (!fitted)
        return kMaxScale;
    const QSizeF base = pixmap.deviceIndependentSize();
    const qreal ratio = pixmap.devicePixelRatio() > 0.0 ? pixmap.devicePixelRatio() : 1.0;
    const double pixels = double(base.width() * ratio) * double(base.height() * ratio);
    if (pixels <= 0.0)
        return kMaxScale;
    return qMax(1.0, qMin(kMaxScale, std::sqrt(kMaxScaledPixels / pixels)));
}
} // namespace

PinWindow::PinWindow(const QPixmap& pixmap, qreal initialScale, QWidget* parent)
    : QWidget(parent)
    , m_sourcePixmap(pixmap)
    , m_minScale(qMin(kMinScale, initialScale > 0.0 ? initialScale : kMinScale))
    , m_maxScale(maxScaleFor(pixmap, initialScale < 1.0))
    , m_scale(qBound(m_minScale, initialScale, m_maxScale))
{
    m_maxScale = qMax(m_maxScale, m_scale);
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool
                   | Qt::X11BypassWindowManagerHint);
    setAttribute(Qt::WA_DeleteOnClose);
    setToolTip(QStringLiteral("拖动可移动，滚轮缩放，双击或右键可关闭钉图"));
    setCursor(Qt::OpenHandCursor);
    applyScale();
}

void PinWindow::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_dragging = true;
    m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
    setCursor(Qt::ClosedHandCursor);
}

void PinWindow::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_dragging)
        return;
    move(event->globalPosition().toPoint() - m_dragOffset);
}

void PinWindow::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_dragging = false;
    setCursor(Qt::OpenHandCursor);
}

void PinWindow::applyScale()
{
    // 边框画在图片外围，不遮挡钉图内容
    const QSizeF base = m_sourcePixmap.deviceIndependentSize();
    const QSize content(qMax(1, qRound(base.width() * m_scale)),
                        qMax(1, qRound(base.height() * m_scale)));
    const qreal ratio = m_sourcePixmap.devicePixelRatio();
    m_pixmap = m_sourcePixmap.scaled(QSize(qRound(content.width() * ratio),
                                           qRound(content.height() * ratio)),
                                     Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_pixmap.setDevicePixelRatio(ratio);

    const int frame = kBorderWidth + kEdgeWidth;
    setFixedSize(content + QSize(frame * 2, frame * 2));
}

void PinWindow::wheelEvent(QWheelEvent* event)
{
    const int delta = event->angleDelta().y();
    if (delta == 0) {
        event->ignore();
        return;
    }

    const qreal target =
        qBound(m_minScale, m_scale * std::pow(1.1, delta / 120.0), m_maxScale);
    if (qFuzzyCompare(target, m_scale)) {
        event->accept();
        return;
    }

    // 以光标位置为锚点缩放：让光标下的图像内容保持在原地
    const QPoint globalPos = event->globalPosition().toPoint();
    const QPoint local = mapFromGlobal(globalPos);
    const int frame = kBorderWidth + kEdgeWidth;
    const QPointF anchor = (QPointF(local) - QPointF(frame, frame)) / m_scale;

    m_scale = target;
    applyScale();

    const QPointF newLocal = anchor * m_scale + QPointF(frame, frame);
    move(pos() + (globalPos - mapToGlobal(newLocal.toPoint())));
    event->accept();
}

void PinWindow::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    QPainter painter(this);

    // 外沿一道深色描边，再向内画亮色边框，与图片之间补一条细高光
    const int frame = kBorderWidth + kEdgeWidth;
    painter.fillRect(rect(), QColor(8, 9, 12, 190));
    painter.fillRect(rect().adjusted(kEdgeWidth, kEdgeWidth, -kEdgeWidth, -kEdgeWidth),
                     theme::accent());
    painter.setPen(QPen(QColor(255, 255, 255, 40), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(rect()).adjusted(frame - 0.5, frame - 0.5,
                                             -(frame - 0.5), -(frame - 0.5)));

    painter.drawPixmap(QPoint(frame, frame), m_pixmap);
}

void PinWindow::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
        close();
}

void PinWindow::contextMenuEvent(QContextMenuEvent* event)
{
    QMenu menu(this);
    QAction* closeAction = menu.addAction(QStringLiteral("关闭"));
    if (menu.exec(event->globalPos()) == closeAction)
        close();
}
