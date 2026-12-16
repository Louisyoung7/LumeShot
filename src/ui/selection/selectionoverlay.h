// 模块 ui：界面层——全屏透明框选遮罩，选区旁带工具栏（确认 / 标注 / 保存 / 钉图 / 长截图 / 取消）。
#pragma once

#include "ui/common/hovertooltip.h"

#include <QPixmap>
#include <QRect>
#include <QString>
#include <QWidget>

class QEvent;
class QKeyEvent;
class QMouseEvent;
class QShowEvent;
class QHideEvent;
class QPaintEvent;

class SelectionOverlay : public QWidget {
    Q_OBJECT

public:
    SelectionOverlay(const QPixmap& desktop, const QRect& virtualGeometry,
                     QWidget* parent = nullptr);

signals:
    // 确认截图，capture 已裁剪好
    void regionSelected(const QPixmap& capture);
    // 进入标注编辑器，capture 已裁剪好
    void annotationRequested(const QPixmap& capture);
    // 钉图：capture 与它在桌面上的左上角位置
    void pinRequested(const QPixmap& capture, const QPoint& globalTopLeft);
    // 长截图：用户选中的桌面区域
    void longCaptureRequested(const QRect& globalRegion);
    // 一次性保存到用户选择的目录，capture 已裁剪好
    void saveRequested(const QPixmap& capture);
    void canceled();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    enum class ToolButton {
        None = -1,
        Confirm = 0,
        Annotate = 1,
        Save = 2,
        Pin = 3,
        LongShot = 4,
        Cancel = 5
    };

    QRect currentSelection() const;
    QRect toolbarRect() const;
    QRect buttonRect(ToolButton button) const;
    ToolButton buttonAt(const QPoint& position) const;
    QString buttonTooltip(ToolButton button) const;
    void triggerButton(ToolButton button);
    void confirmSelection();

    HoverTooltip* m_tooltip = nullptr;
    QPixmap m_desktop;
    QRect m_virtualGeometry;
    QPoint m_origin;
    QRect m_selection;
    ToolButton m_hoveredButton = ToolButton::None;
    ToolButton m_pressedButton = ToolButton::None;
    bool m_dragging = false;
};
