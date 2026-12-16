#include "ui/selection/selectionoverlay.h"

#include "capture/screencapture.h"
#include "ui/common/selectionframe.h"
#include "ui/common/theme.h"
#include "ui/common/toolbaricons.h"

#include <QEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QToolTip>

namespace {
constexpr int kMinimumSelection = 4;   // 小于该尺寸视为单击
constexpr int kButtonSize = 38;
constexpr int kButtonGap = 6;
constexpr int kToolbarPadding = 6;
constexpr int kToolbarOffset = 10;     // 工具栏与选区的间距
constexpr int kScreenMargin = 10;
} // namespace

SelectionOverlay::SelectionOverlay(const QPixmap& desktop, const QRect& virtualGeometry,
                                   QWidget* parent)
    : QWidget(parent)
    , m_desktop(desktop)
    , m_virtualGeometry(virtualGeometry)
{
    // override-redirect 窗口：绕过窗口管理器，避免跨屏遮罩被 GNOME 缩放或挪位
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool
                   | Qt::X11BypassWindowManagerHint);
    // 透明背景避免全屏窗口 map/unmap 时合成器闪一帧黑屏
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setFocusPolicy(Qt::StrongFocus);
    setGeometry(m_virtualGeometry);
}

void SelectionOverlay::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(0, 0, 0, 120));

    const QRect selection = m_selection.normalized().intersected(rect());
    if (selection.isEmpty())
        return;

    // 擦掉选区内的暗化层，再画回进入截图时的快照，保持预览与裁剪结果一致
    painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    painter.fillRect(selection, QColor(0, 0, 0, 255));
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const qreal scale = m_desktop.devicePixelRatio();
    const QRectF source(selection.x() * scale, selection.y() * scale,
                        selection.width() * scale, selection.height() * scale);
    painter.drawPixmap(QRectF(selection), m_desktop, source);

    selectionframe::drawSelectionFrame(painter, selection);

    // 尺寸提示，做成贴边胶囊，贴着选区左上角显示
    const QString text = QStringLiteral("%1 × %2").arg(selection.width()).arg(selection.height());
    QFont font = painter.font();
    font.setPointSizeF(9.5);
    font.setWeight(QFont::DemiBold);
    painter.setFont(font);
    const QRect textRect = QFontMetrics(font).boundingRect(text);
    QRect labelRect(0, 0, textRect.width() + 18, textRect.height() + 10);
    QPoint labelPos = selection.topLeft() + QPoint(0, -labelRect.height() - 6);
    if (labelPos.y() < 0)
        labelPos = selection.topLeft() + QPoint(kToolbarOffset, kToolbarOffset);
    if (labelPos.x() + labelRect.width() > width())
        labelPos.setX(width() - labelRect.width() - kToolbarOffset);
    labelRect.moveTopLeft(labelPos);

    theme::paintSoftShadow(painter, QRectF(labelRect), 7, 6, 80);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(14, 15, 20, 205));
    painter.drawRoundedRect(QRectF(labelRect), 7, 7);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 34), 1));
    painter.drawRoundedRect(QRectF(labelRect).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
    painter.setPen(theme::textPrimary());
    painter.drawText(labelRect, Qt::AlignCenter, text);

    // 拖拽过程中不显示工具栏，松手后再出现
    if (m_dragging)
        return;

    const QRect bar = toolbarRect();
    theme::paintSoftShadow(painter, QRectF(bar), 12, 10);
    theme::paintGlassPanel(painter, QRectF(bar), 12);

    for (ToolButton button : {ToolButton::Confirm, ToolButton::Annotate, ToolButton::Save,
                              ToolButton::Pin, ToolButton::LongShot, ToolButton::Cancel}) {
        const QRect area = buttonRect(button);
        const QRectF face = QRectF(area).adjusted(1, 1, -1, -1);
        const bool pressed = m_pressedButton == button;
        if (button == ToolButton::Confirm) {
            theme::paintPrimaryButton(painter, face, 10);
        } else if (button == m_hoveredButton || pressed) {
            if (button == ToolButton::Cancel) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(255, 107, 107, pressed ? 58 : 34));
                painter.drawRoundedRect(face, 10, 10);
            } else {
                theme::paintButtonHover(painter, face, 10, pressed);
            }
        }

        QColor iconColor = theme::textPrimary();
        switch (button) {
        case ToolButton::Confirm:
            iconColor = Qt::white;
            break;
        case ToolButton::Annotate:
            iconColor = theme::accent();
            break;
        case ToolButton::Pin:
            iconColor = theme::accent();
            break;
        case ToolButton::LongShot:
            iconColor = theme::warning();
            break;
        case ToolButton::Cancel:
            iconColor = theme::danger();
            break;
        default:
            break;
        }

        switch (button) {
        case ToolButton::Confirm:
            toolbaricons::drawCheckIcon(painter, area, iconColor);
            break;
        case ToolButton::Annotate:
            toolbaricons::drawAnnotateIcon(painter, area, iconColor);
            break;
        case ToolButton::Save:
            toolbaricons::drawSaveIcon(painter, area, iconColor);
            break;
        case ToolButton::Pin:
            toolbaricons::drawPinIcon(painter, area, iconColor);
            break;
        case ToolButton::LongShot:
            toolbaricons::drawLongShotIcon(painter, area, iconColor);
            break;
        case ToolButton::Cancel:
            toolbaricons::drawCrossIcon(painter, area, iconColor);
            break;
        default:
            break;
        }
    }
}

void SelectionOverlay::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::RightButton) {
        emit canceled();
        close();
        return;
    }
    if (event->button() != Qt::LeftButton)
        return;

    const ToolButton button = buttonAt(event->position().toPoint());
    if (button != ToolButton::None) {
        m_pressedButton = button;
        update();
        return;
    }

    m_dragging = true;
    m_pressedButton = ToolButton::None;
    m_origin = event->position().toPoint();
    m_selection = QRect(m_origin, QSize());
    update();
}

void SelectionOverlay::mouseMoveEvent(QMouseEvent* event)
{
    if (m_dragging) {
        QToolTip::hideText();
        m_selection = QRect(m_origin, event->position().toPoint()).normalized().intersected(rect());
        update();
        return;
    }

    const ToolButton hovered = buttonAt(event->position().toPoint());
    if (hovered != m_hoveredButton) {
        m_hoveredButton = hovered;
        setCursor(hovered == ToolButton::None ? Qt::CrossCursor : Qt::PointingHandCursor);
        update();
    }

    if (hovered != ToolButton::None) {
        const QRect globalButton =
            buttonRect(hovered).translated(mapToGlobal(QPoint(0, 0)));
        QToolTip::showText(event->globalPosition().toPoint(), buttonTooltip(hovered), this,
                           globalButton);
    } else {
        QToolTip::hideText();
    }
}

void SelectionOverlay::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_pressedButton != ToolButton::None) {
        const ToolButton pressed = m_pressedButton;
        m_pressedButton = ToolButton::None;
        if (buttonAt(event->position().toPoint()) == pressed)
            triggerButton(pressed);
        else
            update();
        return;
    }

    if (!m_dragging)
        return;
    m_dragging = false;

    if (event->button() != Qt::LeftButton) {
        emit canceled();
        close();
        return;
    }

    // 单击时选中光标所在的整块屏幕，松手后同样保留选区等待确认
    const QRect selection = currentSelection();
    if (selection.width() < kMinimumSelection || selection.height() < kMinimumSelection) {
        QScreen* screen = QGuiApplication::screenAt(mapToGlobal(event->position().toPoint()));
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        if (!screen) {
            emit canceled();
            close();
            return;
        }
        m_selection =
            screen->geometry().translated(-m_virtualGeometry.topLeft()).intersected(rect());
    }
    update();
}

void SelectionOverlay::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        emit canceled();
        close();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        confirmSelection();
        return;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

void SelectionOverlay::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    raise();
    // 绕过窗口管理器后不会自动获得焦点，显式抓取键盘
    grabKeyboard();
    activateWindow();
    setFocus(Qt::ActiveWindowFocusReason);
}

void SelectionOverlay::hideEvent(QHideEvent* event)
{
    releaseKeyboard();
    QWidget::hideEvent(event);
}

void SelectionOverlay::leaveEvent(QEvent* event)
{
    QToolTip::hideText();
    QWidget::leaveEvent(event);
}

QRect SelectionOverlay::currentSelection() const
{
    return m_selection.normalized().intersected(rect());
}

QRect SelectionOverlay::toolbarRect() const
{
    const QRect selection = currentSelection();
    if (selection.isEmpty())
        return {};

    const int toolbarWidth = kButtonSize + kToolbarPadding * 2;
    const int toolbarHeight = kButtonSize * 6 + kButtonGap * 5 + kToolbarPadding * 2;

    // 优先放在选区右侧，右侧放不下就翻到左侧
    int x = selection.right() + kToolbarOffset;
    if (x + toolbarWidth > width() - kScreenMargin)
        x = selection.left() - kToolbarOffset - toolbarWidth;
    x = qBound(kScreenMargin, x, width() - toolbarWidth - kScreenMargin);

    int y = selection.center().y() - toolbarHeight / 2;
    y = qBound(kScreenMargin, y, height() - toolbarHeight - kScreenMargin);

    return QRect(x, y, toolbarWidth, toolbarHeight);
}

QRect SelectionOverlay::buttonRect(ToolButton button) const
{
    if (button == ToolButton::None)
        return {};
    const QRect bar = toolbarRect();
    if (bar.isEmpty())
        return {};
    const int offset = kToolbarPadding + int(button) * (kButtonSize + kButtonGap);
    return QRect(bar.x() + kToolbarPadding, bar.y() + offset, kButtonSize, kButtonSize);
}

SelectionOverlay::ToolButton SelectionOverlay::buttonAt(const QPoint& position) const
{
    if (m_dragging || currentSelection().isEmpty())
        return ToolButton::None;
    for (ToolButton button : {ToolButton::Confirm, ToolButton::Annotate, ToolButton::Save,
                              ToolButton::Pin, ToolButton::LongShot, ToolButton::Cancel}) {
        if (buttonRect(button).contains(position))
            return button;
    }
    return ToolButton::None;
}

QString SelectionOverlay::buttonTooltip(ToolButton button) const
{
    switch (button) {
    case ToolButton::Confirm:
        return QStringLiteral("确认：完成截图，按设置复制和保存");
    case ToolButton::Annotate:
        return QStringLiteral("标注：进入编辑器，添加文字、箭头、圈选或遮盖");
    case ToolButton::Save:
        return QStringLiteral("保存：选择目录并保存截图 PNG");
    case ToolButton::Pin:
        return QStringLiteral("钉图：把截图固定在桌面顶层");
    case ToolButton::LongShot:
        return QStringLiteral("长截图：滚动采集并拼接成长图");
    case ToolButton::Cancel:
        return QStringLiteral("取消：退出框选");
    default:
        return {};
    }
}

void SelectionOverlay::triggerButton(ToolButton button)
{
    switch (button) {
    case ToolButton::Confirm:
        confirmSelection();
        break;
    case ToolButton::Annotate: {
        const QRect selection = currentSelection();
        if (selection.isEmpty()) {
            emit canceled();
            close();
            break;
        }
        const QPixmap capture = ScreenCapture::crop(m_desktop, selection);
        close();
        emit annotationRequested(capture);
        break;
    }
    case ToolButton::Save: {
        const QRect selection = currentSelection();
        if (selection.isEmpty()) {
            emit canceled();
            close();
            break;
        }
        const QPixmap capture = ScreenCapture::crop(m_desktop, selection);
        close();
        emit saveRequested(capture);
        break;
    }
    case ToolButton::Pin: {
        const QRect selection = currentSelection();
        if (selection.isEmpty()) {
            emit canceled();
            close();
            break;
        }
        const QPixmap capture = ScreenCapture::crop(m_desktop, selection);
        const QPoint position = m_virtualGeometry.topLeft() + selection.topLeft();
        // 先收起遮罩，钉图窗口再出现，避免遮罩盖在钉图上方
        close();
        emit pinRequested(capture, position);
        break;
    }
    case ToolButton::LongShot: {
        const QRect selection = currentSelection();
        if (selection.isEmpty()) {
            emit canceled();
            close();
            break;
        }
        const QRect region(m_virtualGeometry.topLeft() + selection.topLeft(), selection.size());
        close();
        emit longCaptureRequested(region);
        break;
    }
    case ToolButton::Cancel:
        emit canceled();
        close();
        break;
    default:
        break;
    }
}

void SelectionOverlay::confirmSelection()
{
    const QRect selection = currentSelection();
    if (selection.isEmpty()) {
        emit canceled();
        close();
        return;
    }
    emit regionSelected(ScreenCapture::crop(m_desktop, selection));
    close();
}
