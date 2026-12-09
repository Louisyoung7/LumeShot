#include "ui/common/theme.h"

#include <QApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>

QString theme::styleSheet()
{
    return QStringLiteral(R"QSS(
QDialog {
    background-color: #17181d;
}

QLabel {
    background: transparent;
    color: #eceef3;
    font-size: 13px;
}
QLabel#appTitle {
    color: #f7f8fb;
    font-size: 21px;
    font-weight: 600;
}
QLabel#appSubtitle {
    color: #8d93a0;
    font-size: 12px;
}
QLabel#sectionTitle {
    color: #808696;
    font-size: 11px;
    font-weight: 600;
}
QLabel#hint {
    color: #8d93a0;
    font-size: 12px;
}
QLabel#accentLabel {
    color: #4db8ff;
    font-size: 13px;
    font-weight: 600;
}
QLabel#cardTitle {
    color: #f0f2f6;
    font-size: 13px;
    font-weight: 600;
}
QLabel#accentDot {
    background-color: #3daeff;
    border-radius: 4px;
}

QFrame#card {
    background-color: #1e1f26;
    border: 1px solid #2b2d37;
    border-radius: 14px;
}
QFrame#hudCard {
    background-color: rgba(22, 23, 29, 88%);
    border: 1px solid rgba(255, 255, 255, 9%);
    border-radius: 16px;
}
QFrame#divider {
    background-color: #2b2d37;
    border: none;
    max-height: 1px;
    min-height: 1px;
}

QLineEdit {
    background-color: #14151a;
    border: 1px solid #30323d;
    border-radius: 9px;
    padding: 8px 11px;
    color: #eceef3;
    selection-background-color: #2a7fc4;
    selection-color: #ffffff;
}
QLineEdit:hover {
    border-color: #3b3e4b;
}
QLineEdit:focus {
    border-color: #3daeff;
    background-color: #131419;
}
QLineEdit:disabled {
    background-color: #191a20;
    border-color: #262832;
    color: #646a76;
}

QPushButton {
    background-color: #292b34;
    border: 1px solid #353845;
    border-radius: 9px;
    padding: 8px 16px;
    color: #eceef3;
    font-size: 13px;
    min-height: 18px;
}
QPushButton:hover {
    background-color: #31343f;
    border-color: #42465a;
}
QPushButton:pressed {
    background-color: #23252d;
}
QPushButton:focus {
    border-color: #3daeff;
}
QPushButton:disabled {
    background-color: #1f2027;
    border-color: #292b34;
    color: #666c78;
}

QPushButton[role="primary"] {
    background-color: #2f9bf0;
    border: 1px solid #2f9bf0;
    color: #ffffff;
    font-weight: 600;
    padding: 8px 22px;
}
QPushButton[role="primary"]:hover {
    background-color: #45a8f5;
    border-color: #45a8f5;
}
QPushButton[role="primary"]:pressed {
    background-color: #2689d8;
    border-color: #2689d8;
}
QPushButton[role="primary"]:focus {
    background-color: #2f9bf0;
    border-color: #6cc2ff;
}
QPushButton[role="primary"]:disabled {
    background-color: #2a3a48;
    border-color: #2a3a48;
    color: #8b98a5;
}

QPushButton[role="ghost"] {
    background-color: transparent;
    border: 1px solid #383b47;
    color: #cfd3dc;
}
QPushButton[role="ghost"]:hover {
    background-color: rgba(255, 255, 255, 7%);
    border-color: #4a4e5d;
}
QPushButton[role="ghost"]:pressed {
    background-color: rgba(255, 255, 255, 4%);
}

QPushButton[role="hotkey"] {
    background-color: #14151a;
    border: 1px solid #30323d;
    border-radius: 9px;
    padding: 9px 14px;
    color: #dfe3ea;
    font-size: 14px;
}
QPushButton[role="hotkey"]:hover {
    border-color: #3d4a5c;
}
QPushButton[role="hotkey"]:focus {
    border-color: #3daeff;
}
QPushButton[role="hotkey"][recording="true"] {
    background-color: #14222e;
    border-color: #3daeff;
    color: #8fd3ff;
}

QCheckBox {
    background: transparent;
    color: #eceef3;
    font-size: 13px;
    spacing: 9px;
}
QCheckBox:disabled {
    color: #666c78;
}
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border: 1px solid #3a3d4a;
    border-radius: 5px;
    background-color: #14151a;
}
QCheckBox::indicator:hover {
    border-color: #4d5162;
}
QCheckBox::indicator:checked {
    background-color: #2f9bf0;
    border-color: #2f9bf0;
    image: url(:/theme/check.png);
}
QCheckBox::indicator:checked:hover {
    background-color: #45a8f5;
    border-color: #45a8f5;
}
QCheckBox::indicator:disabled {
    background-color: #1b1c22;
    border-color: #2a2c36;
}
QCheckBox::indicator:checked:disabled {
    background-color: #2a3a48;
    border-color: #2a3a48;
}

QMenu {
    background-color: #202128;
    border: 1px solid #33353f;
    border-radius: 10px;
    padding: 6px;
}
QMenu::item {
    background: transparent;
    border-radius: 6px;
    color: #e6e8ee;
    padding: 7px 26px 7px 14px;
    font-size: 13px;
}
QMenu::item:selected {
    background-color: #2f9bf0;
    color: #ffffff;
}
QMenu::item:disabled {
    color: #6b7180;
}
QMenu::separator {
    background-color: #2f313b;
    height: 1px;
    margin: 5px 8px;
}

QToolTip {
    background-color: #262831;
    border: 1px solid #3a3d4a;
    border-radius: 6px;
    color: #f0f2f6;
    padding: 5px 9px;
    font-size: 12px;
}

QMessageBox {
    background-color: #17181d;
}
QMessageBox QLabel {
    color: #eceef3;
}

QProgressDialog {
    background-color: #17181d;
}
QProgressBar {
    background-color: #14151a;
    border: 1px solid #30323d;
    border-radius: 7px;
    color: #e6e8ee;
    font-size: 11px;
    min-height: 14px;
    max-height: 14px;
    text-align: center;
}
QProgressBar::chunk {
    background-color: #2f9bf0;
    border-radius: 6px;
}

QScrollBar:vertical {
    background: transparent;
    margin: 2px;
    width: 10px;
}
QScrollBar::handle:vertical {
    background-color: #3a3d49;
    border-radius: 3px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover {
    background-color: #4c5060;
}
QScrollBar::add-line:vertical,
QScrollBar::sub-line:vertical {
    height: 0;
}
QScrollBar::add-page:vertical,
QScrollBar::sub-page:vertical {
    background: transparent;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background-color: #3a3d49;
    border-radius: 3px;
    min-width: 28px;
}
QScrollBar::handle:horizontal:hover {
    background-color: #4c5060;
}
QScrollBar::add-line:horizontal,
QScrollBar::sub-line:horizontal {
    width: 0;
}
QScrollBar::add-page:horizontal,
QScrollBar::sub-page:horizontal {
    background: transparent;
}

QWidget#fallbackWindow {
    background-color: #17181d;
}
)QSS");
}

void theme::applyTo(QApplication& app)
{
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        app.setStyle(fusion);

    const QColor window(0x17, 0x18, 0x1d);
    const QColor text(0xec, 0xee, 0xf3);
    const QColor disabled(0x6b, 0x71, 0x80);

    QPalette palette;
    palette.setColor(QPalette::Window, window);
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, QColor(0x14, 0x15, 0x1a));
    palette.setColor(QPalette::AlternateBase, QColor(0x1e, 0x1f, 0x26));
    palette.setColor(QPalette::ToolTipBase, QColor(0x26, 0x28, 0x31));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::Button, QColor(0x29, 0x2b, 0x34));
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::BrightText, QColor(0xff, 0x6b, 0x6b));
    palette.setColor(QPalette::Highlight, QColor(0x2f, 0x9b, 0xf0));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::PlaceholderText, QColor(0x6c, 0x71, 0x80));
    palette.setColor(QPalette::Light, QColor(0x3a, 0x3d, 0x49));
    palette.setColor(QPalette::Midlight, QColor(0x2c, 0x2e, 0x38));
    palette.setColor(QPalette::Dark, QColor(0x10, 0x11, 0x15));
    palette.setColor(QPalette::Mid, QColor(0x22, 0x24, 0x2b));
    palette.setColor(QPalette::Shadow, QColor(0x08, 0x09, 0x0c));

    palette.setColor(QPalette::Disabled, QPalette::WindowText, disabled);
    palette.setColor(QPalette::Disabled, QPalette::Text, disabled);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabled);
    palette.setColor(QPalette::Disabled, QPalette::Button, QColor(0x1f, 0x20, 0x27));
    palette.setColor(QPalette::Disabled, QPalette::Base, QColor(0x19, 0x1a, 0x20));
    palette.setColor(QPalette::Disabled, QPalette::Highlight, QColor(0x2a, 0x3a, 0x48));

    app.setPalette(palette);
    app.setStyleSheet(styleSheet());
}

void theme::paintSoftShadow(QPainter& painter, const QRectF& rect, qreal radius, int spread,
                            int strength)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    for (int i = spread; i >= 1; --i) {
        const qreal t = qreal(i) / qreal(spread);
        const int alpha = int(strength * (1.0 - t) * (1.0 - t));
        if (alpha <= 0)
            continue;
        painter.setBrush(QColor(0, 0, 0, alpha));
        painter.drawRoundedRect(rect.adjusted(-i, -i * 0.6, i, i), radius + i, radius + i);
    }
    painter.restore();
}

void theme::paintGlassPanel(QPainter& painter, const QRectF& rect, qreal radius)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(hudPanel());
    painter.drawRoundedRect(rect, radius, radius);

    QLinearGradient sheen(rect.topLeft(), rect.bottomLeft());
    sheen.setColorAt(0.0, QColor(255, 255, 255, 30));
    sheen.setColorAt(0.35, QColor(255, 255, 255, 8));
    sheen.setColorAt(1.0, QColor(0, 0, 0, 30));
    painter.setBrush(sheen);
    painter.drawRoundedRect(rect, radius, radius);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 26), 1));
    painter.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter.restore();
}

void theme::paintButtonHover(QPainter& painter, const QRectF& rect, qreal radius, bool pressed)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, pressed ? 46 : 26));
    painter.drawRoundedRect(rect, radius, radius);
    painter.restore();
}

void theme::paintPrimaryButton(QPainter& painter, const QRectF& rect, qreal radius)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    QLinearGradient fill(rect.topLeft(), rect.bottomLeft());
    fill.setColorAt(0.0, accent());
    fill.setColorAt(1.0, accentDeep());
    painter.setBrush(fill);
    painter.drawRoundedRect(rect, radius, radius);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 46), 1));
    painter.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter.restore();
}
