// 模块 ui：自绘工具栏按钮使用的常驻悬浮说明，避免 QToolTip 自动超时隐藏。
#pragma once

#include <QApplication>
#include <QGuiApplication>
#include <QLabel>
#include <QPoint>
#include <QRect>
#include <QScreen>
#include <QString>

class HoverTooltip : public QLabel {
public:
    explicit HoverTooltip(QWidget* parent = nullptr)
        : QLabel(parent,
                 Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                     | Qt::X11BypassWindowManagerHint)
    {
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFocusPolicy(Qt::NoFocus);
        setWordWrap(true);
        setTextInteractionFlags(Qt::NoTextInteraction);
        setStyleSheet(QStringLiteral(
            "QLabel {"
            "  background: rgba(20, 21, 27, 238);"
            "  color: #f2f4f8;"
            "  border: 1px solid rgba(255, 255, 255, 42);"
            "  border-radius: 6px;"
            "  padding: 6px 9px;"
            "  font-size: 12px;"
            "}"));
        hide();
    }

    void showText(const QPoint& globalPos, const QString& text)
    {
        if (text.isEmpty()) {
            hideText();
            return;
        }

        setText(text);
        adjustSize();

        QRect screenRect;
        if (QScreen* screen = QGuiApplication::screenAt(globalPos))
            screenRect = screen->availableGeometry();
        else if (QScreen* screen = QGuiApplication::primaryScreen())
            screenRect = screen->availableGeometry();

        QPoint pos = globalPos + QPoint(16, 18);
        if (!screenRect.isEmpty()) {
            if (pos.x() + width() > screenRect.right() - 4)
                pos.setX(globalPos.x() - width() - 16);
            if (pos.y() + height() > screenRect.bottom() - 4)
                pos.setY(globalPos.y() - height() - 16);
            pos.setX(qBound(screenRect.left() + 4, pos.x(),
                            qMax(screenRect.left() + 4, screenRect.right() - width() - 4)));
            pos.setY(qBound(screenRect.top() + 4, pos.y(),
                            qMax(screenRect.top() + 4, screenRect.bottom() - height() - 4)));
        }

        move(pos);
        show();
        raise();
    }

    void hideText() { hide(); }
};
