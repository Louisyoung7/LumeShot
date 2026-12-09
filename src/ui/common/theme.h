// 模块 ui：统一视觉主题——集中管理配色、全局样式表与自绘 HUD 的公用绘制。
#pragma once

#include <QColor>
#include <QString>

class QApplication;
class QPainter;
class QRectF;

namespace theme {

inline QColor accent() { return QColor(0x3d, 0xae, 0xff); }
inline QColor accentDeep() { return QColor(0x1f, 0x8d, 0xe6); }
inline QColor warning() { return QColor(0xff, 0xb3, 0x40); }
inline QColor danger() { return QColor(0xff, 0x6b, 0x6b); }
inline QColor textPrimary() { return QColor(0xf2, 0xf4, 0xf8); }

// 深色玻璃 HUD 面板背景
inline QColor hudPanel() { return QColor(20, 21, 27, 216); }

// 应用 Fusion 深色调色板与全局样式表，需在创建 QApplication 之后调用一次
void applyTo(QApplication& app);
QString styleSheet();

// 在 rect 外侧画一圈逐渐淡出的柔和阴影，用于自绘 HUD 工具栏
void paintSoftShadow(QPainter& painter, const QRectF& rect, qreal radius, int spread,
                     int strength = 110);

// 玻璃面板：半透明深色底 + 顶部高光 + 细描边
void paintGlassPanel(QPainter& painter, const QRectF& rect, qreal radius);

// 图标按钮的悬停 / 按下底色
void paintButtonHover(QPainter& painter, const QRectF& rect, qreal radius, bool pressed);

// 主操作按钮的强调色填充
void paintPrimaryButton(QPainter& painter, const QRectF& rect, qreal radius);

} // namespace theme
