#include "ui/editor/annotationeditor.h"

#include "ui/common/theme.h"
#include "ui/common/toolbaricons.h"

#include <QCoreApplication>
#include <QCursor>
#include <QDialog>
#include <QEvent>
#include <QFocusEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QGridLayout>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPlainTextEdit>
#include <QPolygonF>
#include <QPushButton>
#include <QScreen>
#include <QStringList>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {
constexpr int kMargin = 12;
constexpr int kFrame = 3;
constexpr int kEdge = 1;
constexpr int kGap = 8;
constexpr int kButton = 34;
constexpr int kButtonGap = 4;
constexpr int kPad = 6;
constexpr int kColumns = 2;
constexpr int kMaxUndo = 40;
constexpr qint64 kCanvasUpdateIntervalMs = 16; // 约 60fps，合并过密的鼠标移动重绘
constexpr qreal kMinZoom = 0.1;
constexpr qreal kMaxZoom = 8.0;
constexpr qreal kMaxWidthRatio = 0.68;
constexpr qreal kMaxHeightRatio = 0.82;
constexpr qreal kCropHandleSize = 9.0;
constexpr qreal kCropEdgeHit = 7.0;
constexpr qreal kCropCornerHit = 10.0;

int toolButtonCount(bool cropEnabled)
{
    return cropEnabled ? static_cast<int>(AnnotationEditor::ToolButton::Crop) + 1
                       : static_cast<int>(AnnotationEditor::ToolButton::Width) + 1;
}

int leftToolbarWidth()
{
    return kPad * 2 + kColumns * kButton + (kColumns - 1) * kButtonGap;
}

int leftToolbarHeight(bool cropEnabled)
{
    const int rows = (toolButtonCount(cropEnabled) + kColumns - 1) / kColumns;
    return kPad * 2 + rows * kButton + (rows - 1) * kButtonGap;
}

int actionToolbarWidth()
{
    return kPad * 2 + kButton;
}

int actionToolbarHeight()
{
    return kPad * 2 + 4 * kButton + 3 * kButtonGap;
}

bool isActiveToolButton(AnnotationEditor::ToolButton button, AnnotationEditor::Tool tool)
{
    using Button = AnnotationEditor::ToolButton;
    using Tool = AnnotationEditor::Tool;
    switch (button) {
    case Button::Select:
        return tool == Tool::Select;
    case Button::Pen:
        return tool == Tool::Pen;
    case Button::Highlighter:
        return tool == Tool::Highlighter;
    case Button::Line:
        return tool == Tool::Line;
    case Button::Arrow:
        return tool == Tool::Arrow;
    case Button::Rectangle:
        return tool == Tool::Rectangle;
    case Button::Ellipse:
        return tool == Tool::Ellipse;
    case Button::Text:
        return tool == Tool::Text;
    case Button::Mosaic:
        return tool == Tool::Mosaic;
    case Button::Blur:
        return tool == Tool::Blur;
    case Button::Solid:
        return tool == Tool::Solid;
    case Button::Crop:
        return false;
    default:
        return false;
    }
}

QRectF normalizedRect(const QVector<QPointF>& points)
{
    if (points.size() < 2)
        return {};
    return QRectF(points.first(), points.at(1)).normalized();
}

qreal distanceToSegment(const QPointF& point, const QPointF& a, const QPointF& b)
{
    const qreal dx = b.x() - a.x();
    const qreal dy = b.y() - a.y();
    const qreal lengthSquared = dx * dx + dy * dy;
    if (lengthSquared < 1e-9)
        return std::hypot(point.x() - a.x(), point.y() - a.y());

    const qreal px = point.x() - a.x();
    const qreal py = point.y() - a.y();
    const qreal ratio = qBound(0.0, (px * dx + py * dy) / lengthSquared, 1.0);
    const QPointF closest = a + QPointF(dx * ratio, dy * ratio);
    return std::hypot(point.x() - closest.x(), point.y() - closest.y());
}

QImage boxBlurPass(const QImage& source, int radius, bool horizontal)
{
    const int width = source.width();
    const int height = source.height();
    QImage result(width, height, QImage::Format_ARGB32_Premultiplied);
    const int length = horizontal ? width : height;
    const int lines = horizontal ? height : width;

    for (int line = 0; line < lines; ++line) {
        int count = 0;
        int sumR = 0;
        int sumG = 0;
        int sumB = 0;
        int sumA = 0;
        auto add = [&](int index) {
            const QRgb color = horizontal ? source.pixel(index, line) : source.pixel(line, index);
            sumR += qRed(color);
            sumG += qGreen(color);
            sumB += qBlue(color);
            sumA += qAlpha(color);
            ++count;
        };
        auto remove = [&](int index) {
            const QRgb color = horizontal ? source.pixel(index, line) : source.pixel(line, index);
            sumR -= qRed(color);
            sumG -= qGreen(color);
            sumB -= qBlue(color);
            sumA -= qAlpha(color);
            --count;
        };

        for (int i = 0; i <= qMin(radius, length - 1); ++i)
            add(i);

        for (int i = 0; i < length; ++i) {
            const QRgb blurred = qRgba(sumR / count, sumG / count, sumB / count, sumA / count);
            if (horizontal)
                result.setPixel(i, line, blurred);
            else
                result.setPixel(line, i, blurred);

            if (i - radius >= 0)
                remove(i - radius);
            if (i + radius + 1 < length)
                add(i + radius + 1);
        }
    }
    return result;
}

QImage boxBlur(const QImage& source, int radius)
{
    if (radius <= 0 || source.isNull())
        return source;
    return boxBlurPass(boxBlurPass(source, radius, true), radius, false);
}

class ColorPalettePopup : public QDialog {
public:
    explicit ColorPalettePopup(const QColor& current)
        : QDialog(nullptr, Qt::Dialog | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                              | Qt::X11BypassWindowManagerHint)
        , m_current(current)
    {
        setWindowModality(Qt::ApplicationModal);
        setFocusPolicy(Qt::StrongFocus);

        m_palette = {
            QColor("#ff4d4f"), QColor("#ff9f40"), QColor("#ffd84d"), QColor("#66d36e"),
            QColor("#4dd0e1"), QColor("#3daeff"), QColor("#7a6cff"), QColor("#d16cff"),
            QColor("#ffffff"), QColor("#b8bdc9"), QColor("#6b7280"), QColor("#000000")
        };

        auto* grid = new QGridLayout(this);
        grid->setContentsMargins(8, kPaletteTitleHeight + 6, 8, 8);
        grid->setSpacing(6);
        for (int i = 0; i < m_palette.size(); ++i) {
            auto* button = new QPushButton;
            button->setFixedSize(QSize(26, 26));
            button->setCursor(Qt::PointingHandCursor);
            const QColor color = m_palette.at(i);
            const QString border = color.name() == m_current.name() ? QStringLiteral("#ffffff")
                                                                    : QStringLiteral("#3a3d48");
            button->setStyleSheet(
                QStringLiteral("QPushButton { background: %1; border: 2px solid %2; border-radius: 5px; }")
                    .arg(color.name(), border));
            grid->addWidget(button, i / 2, i % 2);
            connect(button, &QPushButton::clicked, this, [this, color] {
                m_selected = color;
                accept();
            });
        }
    }

    QColor color() const { return m_selected.isValid() ? m_selected : m_current; }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(24, 25, 32, 248));
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 10, 10);
        painter.setBrush(QColor(31, 33, 42, 255));
        painter.drawRoundedRect(QRect(1, 1, width() - 2, kPaletteTitleHeight), 10, 10);
        painter.fillRect(QRect(1, kPaletteTitleHeight - 8, width() - 2, 8), QColor(31, 33, 42));
        painter.setPen(theme::textPrimary());
        painter.drawText(QRect(8, 0, width() - 16, kPaletteTitleHeight), Qt::AlignCenter,
                         QStringLiteral("颜色"));
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton
            && QRect(0, 0, width(), kPaletteTitleHeight).contains(event->position().toPoint())) {
            m_dragging = true;
            m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
            return;
        }
        QDialog::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (m_dragging) {
            move(event->globalPosition().toPoint() - m_dragOffset);
            return;
        }
        QDialog::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (m_dragging) {
            m_dragging = false;
            return;
        }
        QDialog::mouseReleaseEvent(event);
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        if (event->key() == Qt::Key_Escape) {
            reject();
            return;
        }
        QDialog::keyPressEvent(event);
    }

    void showEvent(QShowEvent* event) override
    {
        QDialog::showEvent(event);
        if (QCoreApplication* app = QCoreApplication::instance())
            app->installEventFilter(this);
        raise();
        activateWindow();
    }

    void hideEvent(QHideEvent* event) override
    {
        if (QCoreApplication* app = QCoreApplication::instance())
            app->removeEventFilter(this);
        QDialog::hideEvent(event);
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::MouseButtonPress) {
            const QPoint global = static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
            if (!frameGeometry().contains(global)) {
                reject();
                return true;
            }
        }
        return QDialog::eventFilter(watched, event);
    }

private:
    static constexpr int kPaletteTitleHeight = 20;

    QVector<QColor> m_palette;
    QColor m_current;
    QColor m_selected;
    bool m_dragging = false;
    QPoint m_dragOffset;
};

void placeDialogNearCursor(QDialog* dialog)
{
    dialog->adjustSize();
    const QPoint anchor = QCursor::pos();
    QRect available;
    if (QScreen* screen = QGuiApplication::screenAt(anchor))
        available = screen->availableGeometry();
    else if (QScreen* screen = QGuiApplication::primaryScreen())
        available = screen->availableGeometry();

    QPoint pos = anchor + QPoint(18, 18);
    if (!available.isEmpty()) {
        if (pos.x() + dialog->width() > available.right() - 4)
            pos.setX(anchor.x() - dialog->width() - 18);
        if (pos.y() + dialog->height() > available.bottom() - 4)
            pos.setY(anchor.y() - dialog->height() - 18);
        pos.setX(qBound(available.left() + 4, pos.x(),
                        qMax(available.left() + 4, available.right() - dialog->width() - 4)));
        pos.setY(qBound(available.top() + 4, pos.y(),
                        qMax(available.top() + 4, available.bottom() - dialog->height() - 4)));
    }
    dialog->move(pos);
}

bool promptAnnotationColor(const QColor& current, QColor* result)
{
    ColorPalettePopup dialog(current);
    placeDialogNearCursor(&dialog);
    if (dialog.exec() != QDialog::Accepted)
        return false;
    *result = dialog.color();
    return true;
}

void drawToolIcon(QPainter& painter, const QRect& area, AnnotationEditor::ToolButton button,
                  const QColor& color)
{
    toolbaricons::prepareIconPen(painter, color);
    const QPointF center = area.center();

    switch (button) {
    case AnnotationEditor::ToolButton::Select: {
        QPolygonF cursor;
        cursor << center + QPointF(-6, -8) << center + QPointF(5, 0)
               << center + QPointF(0, 2) << center + QPointF(3, 8)
               << center + QPointF(-1, 9) << center + QPointF(-4, 3)
               << center + QPointF(-7, 6);
        painter.setBrush(QColor(color.red(), color.green(), color.blue(), 45));
        painter.drawPolygon(cursor);
        break;
    }
    case AnnotationEditor::ToolButton::Pen:
        painter.drawLine(center + QPointF(-7, 6), center + QPointF(6, -7));
        painter.drawLine(center + QPointF(4, -8), center + QPointF(8, -4));
        break;
    case AnnotationEditor::ToolButton::Highlighter: {
        QPen pen = painter.pen();
        pen.setWidthF(7);
        pen.setColor(QColor(color.red(), color.green(), color.blue(), 120));
        painter.setPen(pen);
        painter.drawLine(center + QPointF(-7, 5), center + QPointF(6, -6));
        break;
    }
    case AnnotationEditor::ToolButton::Line:
        painter.drawLine(center + QPointF(-8, 7), center + QPointF(8, -7));
        break;
    case AnnotationEditor::ToolButton::Arrow:
        painter.drawLine(center + QPointF(-8, 7), center + QPointF(7, -8));
        painter.drawLine(center + QPointF(1, -8), center + QPointF(7, -8));
        painter.drawLine(center + QPointF(7, -8), center + QPointF(7, -2));
        break;
    case AnnotationEditor::ToolButton::Rectangle:
        painter.drawRect(QRectF(center.x() - 7, center.y() - 6, 14, 12));
        break;
    case AnnotationEditor::ToolButton::Ellipse:
        painter.drawEllipse(center, 7, 6);
        break;
    case AnnotationEditor::ToolButton::Text: {
        QFont font = painter.font();
        font.setPixelSize(16);
        font.setBold(true);
        painter.setFont(font);
        painter.drawText(area, Qt::AlignCenter, QStringLiteral("T"));
        break;
    }
    case AnnotationEditor::ToolButton::Mosaic:
        painter.setBrush(color);
        painter.drawRect(QRectF(center.x() - 8, center.y() - 7, 7, 6));
        painter.drawRect(QRectF(center.x() + 1, center.y() - 7, 7, 6));
        painter.drawRect(QRectF(center.x() - 8, center.y() + 1, 7, 6));
        painter.drawRect(QRectF(center.x() + 1, center.y() + 1, 7, 6));
        break;
    case AnnotationEditor::ToolButton::Blur:
        painter.drawEllipse(center, 2, 2);
        painter.drawEllipse(center, 5, 5);
        painter.drawEllipse(center, 8, 8);
        break;
    case AnnotationEditor::ToolButton::Solid:
        painter.setBrush(color);
        painter.drawRect(QRectF(center.x() - 7, center.y() - 6, 14, 12));
        break;
    case AnnotationEditor::ToolButton::Undo:
        painter.drawArc(QRectF(center.x() - 8, center.y() - 8, 16, 16), 60 * 16, 280 * 16);
        painter.drawLine(center + QPointF(-8, -2), center + QPointF(-8, -8));
        painter.drawLine(center + QPointF(-8, -8), center + QPointF(-2, -8));
        break;
    case AnnotationEditor::ToolButton::Redo:
        painter.drawArc(QRectF(center.x() - 8, center.y() - 8, 16, 16), 20 * 16, 280 * 16);
        painter.drawLine(center + QPointF(8, -2), center + QPointF(8, -8));
        painter.drawLine(center + QPointF(8, -8), center + QPointF(2, -8));
        break;
    case AnnotationEditor::ToolButton::Delete:
        painter.drawRect(QRectF(center.x() - 6, center.y() - 3, 12, 10));
        painter.drawLine(center + QPointF(-8, -3), center + QPointF(8, -3));
        painter.drawLine(center + QPointF(-3, -6), center + QPointF(3, -6));
        break;
    case AnnotationEditor::ToolButton::Color:
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(center, 7, 7);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(255, 255, 255, 90), 1));
        painter.drawEllipse(center, 7, 7);
        break;
    case AnnotationEditor::ToolButton::Width: {
        QPen pen = painter.pen();
        pen.setCapStyle(Qt::RoundCap);
        for (int i = 0; i < 3; ++i) {
            pen.setWidthF(1.0 + i * 2.0);
            painter.setPen(pen);
            const qreal y = center.y() - 6 + i * 6;
            painter.drawLine(center + QPointF(-8, y), center + QPointF(8, y));
        }
        break;
    }
    case AnnotationEditor::ToolButton::Crop:
        toolbaricons::drawCropIcon(painter, area, color);
        break;
    }
}

constexpr qreal kTextPadXRatio = 0.375;
constexpr qreal kTextPadYRatio = 0.25;
constexpr qreal kInlineTextLeftPad = 6.0;
constexpr qreal kInlineTextTopPad = 4.0;

QFont textAnnotationFont(int fontSize, qreal devicePixelRatio)
{
    QFont font;
    font.setPixelSize(qMax(1, qRound(fontSize * devicePixelRatio)));
    font.setWeight(QFont::DemiBold);
    return font;
}

qreal textAnnotationPadX(const QFont& font)
{
    return qMax(2.0, font.pixelSize() * kTextPadXRatio);
}

qreal textAnnotationPadY(const QFont& font)
{
    return qMax(1.5, font.pixelSize() * kTextPadYRatio);
}

QSizeF textAnnotationContentSize(const QFont& font, const QStringList& lines)
{
    const QFontMetricsF metrics(font);
    qreal width = 0;
    for (const QString& line : lines)
        width = qMax(width, metrics.horizontalAdvance(line));
    const qreal height = metrics.ascent() + metrics.descent()
                         + (qMax(1, lines.size()) - 1) * metrics.lineSpacing();
    return QSizeF(width, height);
}

} // namespace

class InlineTextEdit : public QPlainTextEdit {
public:
    explicit InlineTextEdit(QWidget* parent = nullptr)
        : QPlainTextEdit(parent)
    {
        setPlaceholderText(QStringLiteral("输入文字，Enter 完成"));
        setFixedSize(QSize(230, 62));
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setAttribute(Qt::WA_InputMethodEnabled, true);
        QFont textFont = font();
        textFont.setPixelSize(16);
        textFont.setWeight(QFont::DemiBold);
        setFont(textFont);
        setTextColor(QColor(0xf2, 0xf4, 0xf8));
    }

    void setTextColor(const QColor& color)
    {
        setStyleSheet(QStringLiteral(
            "QPlainTextEdit {"
            "  background: rgba(8, 9, 12, 190);"
            "  color: %1;"
            "  border: 1px solid #3daeff;"
            "  border-radius: 4px;"
            "  padding: 3px 5px;"
            "  selection-background-color: #2a7fc4;"
            "  selection-color: #ffffff;"
            "}").arg(color.name()));
    }

    std::function<void()> commitRequested;
    std::function<void()> cancelRequested;

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if (event->key() == Qt::Key_Escape) {
            if (cancelRequested)
                cancelRequested();
            return;
        }
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            && !(event->modifiers() & Qt::ShiftModifier)) {
            if (commitRequested)
                commitRequested();
            return;
        }
        QPlainTextEdit::keyPressEvent(event);
    }

    void focusOutEvent(QFocusEvent* event) override
    {
        QPlainTextEdit::focusOutEvent(event);
        if (commitRequested)
            commitRequested();
    }
};

AnnotationEditor::AnnotationEditor(const QPixmap& source, const QRect& available,
                                   QWidget* parent, bool cropEnabled)
    : QWidget(parent)
    , m_source(source)
    , m_image(source.isNull() ? QImage(1, 1, QImage::Format_ARGB32_Premultiplied)
                              : source.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied))
{
    m_devicePixelRatio = source.devicePixelRatio() > 0.0 ? source.devicePixelRatio() : 1.0;
    m_image.setDevicePixelRatio(m_devicePixelRatio);
    m_cropEnabled = cropEnabled;
    m_available = available;
    m_crop = CropRect(m_image.size());
    m_cropAtPress = m_crop;

    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool
                   | Qt::X11BypassWindowManagerHint);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    m_tooltip = new HoverTooltip(this);
    m_textEditor = new InlineTextEdit(this);
    m_textEditor->hide();
    m_textEditor->commitRequested = [this] { finishTextAnnotation(true); };
    m_textEditor->cancelRequested = [this] { finishTextAnnotation(false); };

    resetViewForImage(false);
}

void AnnotationEditor::resetViewForImage(bool recenter)
{
    const QRect previousGeometry = geometry();
    QRect available = m_available;
    if (recenter) {
        QScreen* screen = QGuiApplication::screenAt(previousGeometry.center());
        if (!screen)
            screen = QGuiApplication::screenAt(m_available.center());
        if (screen)
            available = screen->availableGeometry();
    }

    const QSize logical(qMax(1, qRound(m_image.width() / m_devicePixelRatio)),
                        qMax(1, qRound(m_image.height() / m_devicePixelRatio)));
    const int usableWidth = qMax(160, available.width() - leftToolbarWidth() - actionToolbarWidth()
                                          - 2 * kMargin - 2 * kFrame - 2 * kGap);
    const int usableHeight = qMax(160, available.height() - 2 * kMargin - 2 * kFrame);
    const qreal fit = qMin(
        1.0, qMin(usableWidth / qreal(qMax(1, logical.width())),
                  usableHeight / qreal(qMax(1, logical.height()))));
    m_baseSize = (QSizeF(logical) * fit).toSize();
    m_baseSize.setWidth(qMax(1, m_baseSize.width()));
    m_baseSize.setHeight(qMax(1, m_baseSize.height()));
    m_displaySize = m_baseSize;
    m_zoom = 1.0;
    applyDisplaySize();
    rebuildDisplayCache();

    if (!recenter)
        return;

    QRect target(QPoint(0, 0), size());
    target.moveCenter(previousGeometry.center());
    if (!available.isEmpty()) {
        target.setLeft(qBound(available.left(), target.left(),
                              qMax(available.left(), available.right() - target.width() + 1)));
        target.setTop(qBound(available.top(), target.top(),
                             qMax(available.top(), available.bottom() - target.height() + 1)));
    }
    move(target.topLeft());
}

void AnnotationEditor::applyDisplaySize()
{
    const int width = 2 * kMargin + 2 * kFrame + leftToolbarWidth() + 2 * kGap
                      + m_displaySize.width() + actionToolbarWidth();
    const int contentHeight = qMax(m_displaySize.height() + 2 * kFrame,
                                   qMax(leftToolbarHeight(m_cropEnabled), actionToolbarHeight()));
    setFixedSize(width, contentHeight + 2 * kMargin);
}

void AnnotationEditor::rebuildDisplayCache()
{
    m_displayCache = QPixmap(m_displaySize);
    m_displayCache.fill(Qt::transparent);

    QPainter painter(&m_displayCache);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(QRect(QPoint(0, 0), m_displaySize), m_source,
                       QRectF(0, 0, m_image.width(), m_image.height()));
    painter.end();
}

void AnnotationEditor::requestCanvasUpdate()
{
    if (!m_updateThrottle.isValid() || m_updateThrottle.hasExpired(kCanvasUpdateIntervalMs)) {
        update(imageRect());
        m_updateThrottle.restart();
    }
}

QPixmap AnnotationEditor::result() const
{
    QImage output = m_image.copy();
    QPainter painter(&output);
    painter.setRenderHint(QPainter::Antialiasing);
    drawAnnotations(painter, false, false);
    painter.end();

    QPixmap pixmap = QPixmap::fromImage(output);
    pixmap.setDevicePixelRatio(m_devicePixelRatio);
    return pixmap;
}

QRect AnnotationEditor::imageRect() const
{
    const QPoint topLeft(kMargin + kFrame + leftToolbarWidth() + kGap, kMargin + kFrame);
    return QRect(topLeft, m_displaySize);
}

QRect AnnotationEditor::leftToolbarRect() const
{
    return QRect(kMargin, kMargin, leftToolbarWidth(), leftToolbarHeight(m_cropEnabled));
}

QRect AnnotationEditor::actionToolbarRect() const
{
    const QRect image = imageRect();
    const int x = image.right() + kFrame + kGap;
    const int y = qBound(kMargin, image.center().y() - actionToolbarHeight() / 2,
                         height() - actionToolbarHeight() - kMargin);
    return QRect(x, y, actionToolbarWidth(), actionToolbarHeight());
}

QRect AnnotationEditor::toolButtonRect(ToolButton button) const
{
    const QRect bar = leftToolbarRect();
    const int index = static_cast<int>(button);
    const int column = index % kColumns;
    const int row = index / kColumns;
    return QRect(bar.x() + kPad + column * (kButton + kButtonGap),
                 bar.y() + kPad + row * (kButton + kButtonGap), kButton, kButton);
}

QRect AnnotationEditor::actionButtonRect(ActionButton button) const
{
    const QRect bar = actionToolbarRect();
    int slot = static_cast<int>(button);
    if (button == ActionButton::ApplyCrop)
        slot = 1;
    else if (button == ActionButton::CancelCrop)
        slot = 2;
    const int offset = kPad + slot * (kButton + kButtonGap);
    return QRect(bar.x() + kPad, bar.y() + offset, kButton, kButton);
}

AnnotationEditor::ToolButton AnnotationEditor::toolButtonAt(const QPoint& position) const
{
    for (int i = 0; i < toolButtonCount(m_cropEnabled); ++i) {
        const auto button = static_cast<ToolButton>(i);
        if (toolButtonRect(button).contains(position))
            return button;
    }
    return ToolButton::Select;
}

AnnotationEditor::ActionButton AnnotationEditor::actionButtonAt(const QPoint& position) const
{
    if (m_cropMode) {
        for (ActionButton button : {ActionButton::ApplyCrop, ActionButton::CancelCrop}) {
            if (actionButtonRect(button).contains(position))
                return button;
        }
        return ActionButton::None;
    }
    for (ActionButton button : {ActionButton::Confirm, ActionButton::Save, ActionButton::Pin,
                                ActionButton::Cancel}) {
        if (actionButtonRect(button).contains(position))
            return button;
    }
    return ActionButton::None;
}

QString AnnotationEditor::toolButtonTooltip(ToolButton button) const
{
    switch (button) {
    case ToolButton::Select:
        return QStringLiteral("选择：点选标注后可拖动移动，按 Delete 删除");
    case ToolButton::Pen:
        return QStringLiteral("画笔：自由绘制线条");
    case ToolButton::Highlighter:
        return QStringLiteral("荧光笔：绘制半透明高亮");
    case ToolButton::Line:
        return QStringLiteral("直线：绘制两点之间的连接线");
    case ToolButton::Arrow:
        return QStringLiteral("箭头：指向需要强调的位置");
    case ToolButton::Rectangle:
        return QStringLiteral("矩形框：框出矩形区域");
    case ToolButton::Ellipse:
        return QStringLiteral("椭圆框：圈出不规则重点区域");
    case ToolButton::Text:
        return QStringLiteral("文字：在点击位置添加文字说明");
    case ToolButton::Mosaic:
        return QStringLiteral("马赛克：像素化遮盖敏感信息");
    case ToolButton::Blur:
        return QStringLiteral("模糊：虚化遮盖敏感信息");
    case ToolButton::Solid:
        return QStringLiteral("纯色遮盖：用所选颜色完全遮挡区域");
    case ToolButton::Undo:
        return QStringLiteral("撤销：取消上一步标注（Ctrl+Z）");
    case ToolButton::Redo:
        return QStringLiteral("重做：恢复已撤销的标注（Ctrl+Shift+Z）");
    case ToolButton::Delete:
        return QStringLiteral("删除：移除当前选中的标注（Delete）");
    case ToolButton::Color:
        return QStringLiteral("颜色：选择画笔、文字和遮盖的颜色");
    case ToolButton::Width:
        return QStringLiteral("粗细：切换标注线条宽度");
    case ToolButton::Crop:
        return QStringLiteral("裁剪：拖动边缘或角调整保留区域，Enter 应用，Esc 取消");
    }
    return {};
}

QString AnnotationEditor::actionButtonTooltip(ActionButton button) const
{
    switch (button) {
    case ActionButton::Confirm:
        return QStringLiteral("确认：完成标注并按设置复制/保存");
    case ActionButton::Save:
        return QStringLiteral("保存：选择目录并保存标注后的 PNG");
    case ActionButton::Pin:
        return QStringLiteral("钉图：把标注后的截图固定在桌面顶层");
    case ActionButton::Cancel:
        return QStringLiteral("取消：丢弃标注并关闭窗口");
    case ActionButton::ApplyCrop:
        return QStringLiteral("应用裁剪：保留框内区域（Enter）");
    case ActionButton::CancelCrop:
        return QStringLiteral("取消裁剪：放弃本次裁剪调整（Esc）");
    default:
        return {};
    }
}

QPointF AnnotationEditor::displayToImage(const QPointF& position) const
{
    const QRect image = imageRect();
    const qreal x = (position.x() - image.left()) * m_image.width() / qreal(qMax(1, image.width()));
    const qreal y = (position.y() - image.top()) * m_image.height() / qreal(qMax(1, image.height()));
    return QPointF(qBound(0.0, x, qreal(qMax(0, m_image.width() - 1))),
                   qBound(0.0, y, qreal(qMax(0, m_image.height() - 1))));
}

QPointF AnnotationEditor::displayToCropImage(const QPointF& position) const
{
    const QRect image = imageRect();
    const qreal x = (position.x() - image.left()) * m_image.width() / qreal(qMax(1, image.width()));
    const qreal y = (position.y() - image.top()) * m_image.height() / qreal(qMax(1, image.height()));
    return QPointF(x, y);
}

QRectF AnnotationEditor::cropDisplayRect() const
{
    const QRect image = imageRect();
    const QRect crop = m_crop.rect();
    const qreal scaleX = image.width() / qreal(qMax(1, m_image.width()));
    const qreal scaleY = image.height() / qreal(qMax(1, m_image.height()));
    return QRectF(image.left() + crop.x() * scaleX, image.top() + crop.y() * scaleY,
                  crop.width() * scaleX, crop.height() * scaleY);
}

QPointF AnnotationEditor::cropHandleCenter(CropRect::Handle handle) const
{
    const QRectF crop = cropDisplayRect();
    const qreal centerX = crop.left() + crop.width() / 2.0;
    const qreal centerY = crop.top() + crop.height() / 2.0;
    switch (handle) {
    case CropRect::Handle::TopLeft:
        return crop.topLeft();
    case CropRect::Handle::Top:
        return QPointF(centerX, crop.top());
    case CropRect::Handle::TopRight:
        return crop.topRight();
    case CropRect::Handle::Right:
        return QPointF(crop.right(), centerY);
    case CropRect::Handle::BottomRight:
        return crop.bottomRight();
    case CropRect::Handle::Bottom:
        return QPointF(centerX, crop.bottom());
    case CropRect::Handle::BottomLeft:
        return crop.bottomLeft();
    case CropRect::Handle::Left:
        return QPointF(crop.left(), centerY);
    case CropRect::Handle::Move:
        return QPointF(centerX, centerY);
    case CropRect::Handle::None:
        return {};
    }
    return {};
}

CropRect::Handle AnnotationEditor::cropHandleAt(const QPointF& position) const
{
    if (!m_cropMode || m_crop.rect().isEmpty())
        return CropRect::Handle::None;

    const QRectF crop = cropDisplayRect();
    for (CropRect::Handle handle : {CropRect::Handle::TopLeft, CropRect::Handle::TopRight,
                                    CropRect::Handle::BottomRight,
                                    CropRect::Handle::BottomLeft}) {
        const QPointF center = cropHandleCenter(handle);
        if (qAbs(position.x() - center.x()) <= kCropCornerHit
            && qAbs(position.y() - center.y()) <= kCropCornerHit) {
            return handle;
        }
    }

    const qreal x = position.x();
    const qreal y = position.y();
    const bool withinX = x >= crop.left() - kCropEdgeHit && x <= crop.right() + kCropEdgeHit;
    const bool withinY = y >= crop.top() - kCropEdgeHit && y <= crop.bottom() + kCropEdgeHit;
    if (withinX) {
        if (qAbs(y - crop.top()) <= kCropEdgeHit)
            return CropRect::Handle::Top;
        if (qAbs(y - crop.bottom()) <= kCropEdgeHit)
            return CropRect::Handle::Bottom;
    }
    if (withinY) {
        if (qAbs(x - crop.left()) <= kCropEdgeHit)
            return CropRect::Handle::Left;
        if (qAbs(x - crop.right()) <= kCropEdgeHit)
            return CropRect::Handle::Right;
    }
    if (crop.contains(position))
        return CropRect::Handle::Move;
    return CropRect::Handle::None;
}

Qt::CursorShape AnnotationEditor::cropCursorAt(const QPoint& position,
                                               CropRect::Handle handle) const
{
    switch (handle) {
    case CropRect::Handle::TopLeft:
    case CropRect::Handle::BottomRight:
        return Qt::SizeFDiagCursor;
    case CropRect::Handle::TopRight:
    case CropRect::Handle::BottomLeft:
        return Qt::SizeBDiagCursor;
    case CropRect::Handle::Top:
    case CropRect::Handle::Bottom:
        return Qt::SizeVerCursor;
    case CropRect::Handle::Left:
    case CropRect::Handle::Right:
        return Qt::SizeHorCursor;
    case CropRect::Handle::Move:
        return Qt::SizeAllCursor;
    case CropRect::Handle::None:
        break;
    }
    if (leftToolbarRect().contains(position) || actionToolbarRect().contains(position)
        || imageRect().contains(position)) {
        return Qt::ArrowCursor;
    }
    return Qt::OpenHandCursor;
}

void AnnotationEditor::updateCropHover(const QPoint& position, const QPoint& globalPos)
{
    if (!m_cropMode)
        return;

    const ActionButton hoveredAction = actionToolbarRect().contains(position)
                                           ? actionButtonAt(position)
                                           : ActionButton::None;
    const CropRect::Handle hoveredHandle = m_cropDragging ? m_cropDragHandle
                                                          : cropHandleAt(position);
    const bool handleChanged = hoveredHandle != m_cropHoveredHandle;
    const bool actionChanged = hoveredAction != m_hoveredAction;
    m_cropHoveredHandle = hoveredHandle;
    m_hoveredAction = hoveredAction;
    setCursor(hoveredAction != ActionButton::None
                  ? Qt::PointingHandCursor
                  : cropCursorAt(position, hoveredHandle));

    if (hoveredAction != ActionButton::None)
        m_tooltip->showText(globalPos, actionButtonTooltip(hoveredAction));
    else
        m_tooltip->hideText();

    if (handleChanged)
        update(imageRect());
    if (actionChanged)
        update(actionToolbarRect());
}

void AnnotationEditor::drawCropOverlay(QPainter& painter)
{
    const QRect image = imageRect();
    const QRectF imageBounds(image);
    const QRectF crop = cropDisplayRect();
    const QColor shade(0, 0, 0, 125);

    // 外侧暗化只覆盖图像区域，不压暗工具栏。
    painter.save();
    painter.setClipRect(imageBounds);
    painter.fillRect(QRectF(imageBounds.left(), imageBounds.top(), imageBounds.width(),
                            crop.top() - imageBounds.top()), shade);
    painter.fillRect(QRectF(imageBounds.left(), crop.bottom(), imageBounds.width(),
                            imageBounds.bottom() - crop.bottom()), shade);
    painter.fillRect(QRectF(imageBounds.left(), crop.top(), crop.left() - imageBounds.left(),
                            crop.height()), shade);
    painter.fillRect(QRectF(crop.right(), crop.top(), imageBounds.right() - crop.right(),
                            crop.height()), shade);
    painter.restore();

    painter.save();
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 150), 3.0));
    painter.drawRect(crop);
    painter.setPen(QPen(theme::accent(), 1.5));
    painter.drawRect(crop);

    const qreal half = kCropHandleSize / 2.0;
    for (CropRect::Handle handle : {CropRect::Handle::TopLeft, CropRect::Handle::Top,
                                    CropRect::Handle::TopRight, CropRect::Handle::Right,
                                    CropRect::Handle::BottomRight, CropRect::Handle::Bottom,
                                    CropRect::Handle::BottomLeft, CropRect::Handle::Left}) {
        const QPointF center = cropHandleCenter(handle);
        const QRectF face(center.x() - half, center.y() - half, kCropHandleSize,
                          kCropHandleSize);
        const bool active = m_cropDragging ? handle == m_cropDragHandle
                                           : handle == m_cropHoveredHandle;
        painter.setPen(QPen(theme::accent(), 1.5));
        painter.setBrush(active ? theme::accent() : QColor(245, 247, 250, 245));
        painter.drawRoundedRect(face, 2.5, 2.5);
    }

    const QRect cropRect = m_crop.rect();
    auto toLogical = [this](int pixels) {
        return qMax(1, qRound(pixels / m_devicePixelRatio));
    };
    const QString sizeText = QStringLiteral("%1 × %2")
                                 .arg(toLogical(cropRect.width()))
                                 .arg(toLogical(cropRect.height()));
    QStringList trimmed;
    const int top = cropRect.top();
    const int bottom = m_image.height() - cropRect.bottom() - 1;
    const int left = cropRect.left();
    const int right = m_image.width() - cropRect.right() - 1;
    if (top > 0)
        trimmed << QStringLiteral("上 %1").arg(toLogical(top));
    if (bottom > 0)
        trimmed << QStringLiteral("下 %1").arg(toLogical(bottom));
    if (left > 0)
        trimmed << QStringLiteral("左 %1").arg(toLogical(left));
    if (right > 0)
        trimmed << QStringLiteral("右 %1").arg(toLogical(right));
    const QString trimText = trimmed.isEmpty()
                                 ? QString()
                                 : QStringLiteral("裁去 ") + trimmed.join(QStringLiteral("  "));

    QFont font = painter.font();
    font.setPointSizeF(9.5);
    font.setWeight(QFont::DemiBold);
    painter.setFont(font);
    const QFontMetricsF metrics(font);

    // 长图缩得很小时优先折成两行；标签可借用图像与两侧工具栏之间的间隙。
    const qreal safeInset = 8.0;
    const qreal maxLabelWidth = qMax(80.0, imageBounds.width() + 2.0 * safeInset);
    QString singleLine = sizeText;
    if (!trimText.isEmpty())
        singleLine += QStringLiteral("  ·  ") + trimText;
    QStringList lines;
    qreal contentWidth = metrics.horizontalAdvance(singleLine);
    if (trimText.isEmpty() || contentWidth + 18.0 <= maxLabelWidth) {
        lines << singleLine;
    } else {
        lines << sizeText << trimText;
        contentWidth = qMax(metrics.horizontalAdvance(sizeText),
                            metrics.horizontalAdvance(trimText));
    }
    const qreal lineHeight = qCeil(metrics.height());
    const qreal labelWidth = qCeil(contentWidth) + 18.0;
    const qreal labelHeight = lines.size() * lineHeight + 10.0;

    qreal labelY = crop.top() - labelHeight - 8.0;
    if (labelY < imageBounds.top() + 2.0)
        labelY = crop.bottom() + 8.0;
    if (labelY + labelHeight > imageBounds.bottom() - 2.0)
        labelY = crop.top() + 8.0;
    labelY = qBound(imageBounds.top() + 2.0, labelY,
                    qMax(imageBounds.top() + 2.0, imageBounds.bottom() - 2.0 - labelHeight));
    const qreal safeLeft = imageBounds.left() - safeInset;
    const qreal safeRight = imageBounds.right() + safeInset;
    const qreal labelX = qBound(safeLeft, crop.left(),
                                qMax(safeLeft, safeRight - labelWidth));
    const QRectF label(labelX, labelY, labelWidth, labelHeight);

    theme::paintSoftShadow(painter, label, 7, 6, 80);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(14, 15, 20, 215));
    painter.drawRoundedRect(label, 7, 7);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 34), 1));
    painter.drawRoundedRect(label.adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
    painter.setPen(theme::textPrimary());
    for (int i = 0; i < lines.size(); ++i) {
        const QRectF lineRect(label.left(), label.top() + 5.0 + i * lineHeight,
                              label.width(), lineHeight);
        painter.drawText(lineRect, Qt::AlignCenter, lines.at(i));
    }
    painter.restore();
}

void AnnotationEditor::enterCropMode()
{
    if (!m_cropEnabled || m_cropMode)
        return;
    if (m_textEditing)
        finishTextAnnotation(true);

    m_cropMode = true;
    m_crop = CropRect(m_image.size());
    m_cropAtPress = m_crop;
    m_cropDragging = false;
    m_cropDragHandle = CropRect::Handle::None;
    m_cropHoveredHandle = CropRect::Handle::None;
    m_cropDragStart = QPointF();

    m_draft = Annotation();
    m_drawing = false;
    m_moving = false;
    m_moved = false;
    m_selectedIndex = -1;
    m_hasPressedTool = false;
    m_hasHoveredTool = false;
    m_hasPressedAction = false;
    m_hoveredAction = ActionButton::None;
    m_pressedAction = ActionButton::None;
    m_tooltip->hideText();
    setCursor(Qt::ArrowCursor);
    update();
}

void AnnotationEditor::exitCropMode()
{
    if (!m_cropMode)
        return;

    m_cropMode = false;
    m_cropDragging = false;
    m_cropDragHandle = CropRect::Handle::None;
    m_cropHoveredHandle = CropRect::Handle::None;
    m_hasPressedAction = false;
    m_pressedAction = ActionButton::None;
    m_hoveredAction = ActionButton::None;
    m_tooltip->hideText();
    setCursor(Qt::CrossCursor);
    update();
}

void AnnotationEditor::transformAnnotationsForCrop(QVector<Annotation>& annotations,
                                                   const QRect& cropRect)
{
    const QPointF offset(cropRect.topLeft());
    const QRectF newBounds(QPointF(0, 0), QSizeF(m_image.width(), m_image.height()));
    for (int i = annotations.size() - 1; i >= 0; --i) {
        Annotation& annotation = annotations[i];
        for (QPointF& point : annotation.points)
            point -= offset;
        if (annotation.points.isEmpty() || !annotationBounds(annotation).intersects(newBounds))
            annotations.removeAt(i);
    }
}

void AnnotationEditor::applyCrop()
{
    if (!m_cropMode)
        return;
    if (m_crop.isFullImage()) {
        exitCropMode();
        return;
    }

    const QRect cropRect = m_crop.rect();
    const QImage cropped = cropImage(m_image, cropRect);
    if (cropped.isNull()) {
        exitCropMode();
        return;
    }

    m_image = cropped;
    m_image.setDevicePixelRatio(m_devicePixelRatio);
    m_source = QPixmap::fromImage(m_image);
    m_source.setDevicePixelRatio(m_devicePixelRatio);
    m_effectCache.clear();

    // 标注坐标与撤销/重做快照统一迁移到裁剪后的坐标系，完全在框外的标注移除。
    transformAnnotationsForCrop(m_annotations, cropRect);
    for (QVector<Annotation>& snapshot : m_undoStack)
        transformAnnotationsForCrop(snapshot, cropRect);
    for (QVector<Annotation>& snapshot : m_redoStack)
        transformAnnotationsForCrop(snapshot, cropRect);

    // 框外标注被移除后，相邻快照可能变成同一状态，压缩掉无意义的撤销步骤。
    auto sameAnnotation = [](const Annotation& left, const Annotation& right) {
        return left.tool == right.tool && left.color == right.color
               && left.width == right.width && left.fontSize == right.fontSize
               && left.points == right.points && left.text == right.text
               && left.id == right.id;
    };
    auto sameSnapshot = [&sameAnnotation](const QVector<Annotation>& left,
                                          const QVector<Annotation>& right) {
        if (left.size() != right.size())
            return false;
        for (int i = 0; i < left.size(); ++i) {
            if (!sameAnnotation(left.at(i), right.at(i)))
                return false;
        }
        return true;
    };
    auto pruneDuplicates = [&sameSnapshot](QVector<QVector<Annotation>>& snapshots) {
        QVector<QVector<Annotation>> unique;
        for (const QVector<Annotation>& snapshot : snapshots) {
            if (unique.isEmpty() || !sameSnapshot(unique.last(), snapshot))
                unique.append(snapshot);
        }
        snapshots = unique;
    };
    pruneDuplicates(m_undoStack);
    pruneDuplicates(m_redoStack);
    while (!m_undoStack.isEmpty() && sameSnapshot(m_undoStack.last(), m_annotations))
        m_undoStack.removeLast();
    while (!m_redoStack.isEmpty() && sameSnapshot(m_redoStack.last(), m_annotations))
        m_redoStack.removeLast();

    m_beforeChange.clear();
    m_draft = Annotation();
    m_selectedIndex = -1;
    m_drawing = false;
    m_moving = false;
    m_moved = false;

    exitCropMode();
    resetViewForImage(true);
    update();
    if (isVisible())
        setFocus(Qt::OtherFocusReason);
}

QRect AnnotationEditor::inlineEditorRect(const QPointF& imagePos) const
{
    const QRect image = imageRect();
    const QPointF display(
        image.left() + imagePos.x() * image.width() / qreal(qMax(1, m_image.width()))
            - kInlineTextLeftPad,
        image.top() + imagePos.y() * image.height() / qreal(qMax(1, m_image.height()))
            - kInlineTextTopPad);
    const QSize size(230, 62);
    const QRect bounds = image.adjusted(-kFrame, -kFrame, kFrame, kFrame);
    const int x = qBound(bounds.left(), qRound(display.x()),
                         qMax(bounds.left(), bounds.right() - size.width() + 1));
    const int y = qBound(bounds.top(), qRound(display.y()),
                         qMax(bounds.top(), bounds.bottom() - size.height() + 1));
    return QRect(QPoint(x, y), size);
}

void AnnotationEditor::beginTextAnnotation(const QPointF& imagePos)
{
    if (m_textEditing)
        finishTextAnnotation(true);

    m_textDraft = Annotation();
    m_textDraft.tool = Tool::Text;
    m_textDraft.color = m_color;
    m_textDraft.width = m_widths.at(m_widthIndex);
    const qreal logicalWidth = qreal(qMax(1, m_image.width())) / m_devicePixelRatio;
    const qreal displayScale = qreal(imageRect().width()) / qMax(1.0, logicalWidth);
    m_textDraft.fontSize = qBound(1, qRound(16.0 / qMax(0.05, displayScale)), 2000);
    m_textDraft.points.append(imagePos);

    m_textEditor->clear();
    m_textEditor->setTextColor(m_color);
    m_textEditor->setGeometry(inlineEditorRect(imagePos));
    m_textEditing = true;
    m_textEditor->show();
    m_textEditor->raise();
    activateWindow();
    m_textEditor->setFocus(Qt::MouseFocusReason);
    m_tooltip->hideText();
    update(imageRect());
}

void AnnotationEditor::finishTextAnnotation(bool commit)
{
    if (!m_textEditing || m_finishingText)
        return;
    m_finishingText = true;
    m_textEditing = false;

    const QString text = m_textEditor->toPlainText();
    m_textEditor->hide();
    m_textEditor->clear();

    Annotation annotation = m_textDraft;
    m_textDraft = Annotation();
    if (commit && !text.trimmed().isEmpty()) {
        annotation.text = text;
        annotation.id = m_nextId++;
        pushUndo();
        m_annotations.append(annotation);
        m_selectedIndex = m_annotations.size() - 1;
    }

    m_finishingText = false;
    update(leftToolbarRect());
    update(imageRect());
    if (isVisible())
        setFocus(Qt::OtherFocusReason);
}

QRectF AnnotationEditor::annotationBounds(const Annotation& annotation) const
{
    if (annotation.points.isEmpty())
        return {};

    if (annotation.tool == Tool::Text) {
        const QFont font = textAnnotationFont(annotation.fontSize, m_devicePixelRatio);
        const QStringList lines = annotation.text.split(QLatin1Char('\n'));
        const QRectF content(annotation.points.first(), textAnnotationContentSize(font, lines));
        const QRectF box = content.adjusted(-textAnnotationPadX(font), -textAnnotationPadY(font),
                                            textAnnotationPadX(font), textAnnotationPadY(font));
        return box.adjusted(-1, -1, 1, 1);
    }

    QRectF bounds;
    if (annotation.points.size() == 1) {
        bounds = QRectF(annotation.points.first(), QSizeF(0, 0));
    } else if (annotation.points.size() == 2) {
        bounds = QRectF(annotation.points.first(), annotation.points.at(1)).normalized();
    } else {
        for (const QPointF& point : annotation.points)
            bounds |= QRectF(point, QSizeF(0, 0));
    }
    const qreal margin = annotation.width * m_devicePixelRatio;
    return bounds.adjusted(-margin, -margin, margin, margin);
}

bool AnnotationEditor::hitTest(const Annotation& annotation, const QPointF& position) const
{
    if (annotation.points.isEmpty())
        return false;

    const qreal stroke = qMax(1.0, annotation.width * m_devicePixelRatio);
    const qreal tolerance = annotation.tool == Tool::Highlighter
                                ? qMax(12.0, stroke * 4.0)
                                : qMax(7.0, stroke * 1.8);
    switch (annotation.tool) {
    case Tool::Select:
        return false;
    case Tool::Pen:
    case Tool::Highlighter:
    case Tool::Line:
    case Tool::Arrow:
        for (int i = 1; i < annotation.points.size(); ++i) {
            if (distanceToSegment(position, annotation.points.at(i - 1), annotation.points.at(i))
                <= tolerance)
                return true;
        }
        if (annotation.points.size() == 1) {
            return std::hypot(position.x() - annotation.points.first().x(),
                              position.y() - annotation.points.first().y())
                   <= tolerance;
        }
        return false;
    case Tool::Text:
        return annotationBounds(annotation).contains(position);
    case Tool::Mosaic:
    case Tool::Blur:
    case Tool::Solid:
    case Tool::Rectangle:
    case Tool::Ellipse:
        return annotationBounds(annotation).adjusted(-tolerance, -tolerance, tolerance, tolerance)
            .contains(position);
    }
    return false;
}

void AnnotationEditor::drawOneAnnotation(QPainter& painter, const Annotation& annotation) const
{
    if (annotation.points.isEmpty())
        return;

    const qreal stroke = qMax(1.0, annotation.width * m_devicePixelRatio);
    QPen pen(annotation.color, stroke);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    switch (annotation.tool) {
    case Tool::Select:
        break;
    case Tool::Pen:
        if (annotation.points.size() > 1)
            painter.drawPolyline(annotation.points.constData(), annotation.points.size());
        else
            painter.drawPoint(annotation.points.first());
        break;
    case Tool::Highlighter: {
        QColor highlighter = annotation.color;
        highlighter.setAlpha(100);
        QPen highlightPen(highlighter, stroke * 4.0);
        highlightPen.setCapStyle(Qt::RoundCap);
        highlightPen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(highlightPen);
        if (annotation.points.size() > 1)
            painter.drawPolyline(annotation.points.constData(), annotation.points.size());
        else
            painter.drawPoint(annotation.points.first());
        break;
    }
    case Tool::Line:
        if (annotation.points.size() >= 2)
            painter.drawLine(annotation.points.first(), annotation.points.at(1));
        break;
    case Tool::Arrow: {
        if (annotation.points.size() < 2)
            break;
        const QPointF start = annotation.points.first();
        const QPointF end = annotation.points.at(1);
        const QLineF line(start, end);
        painter.drawLine(line);
        const qreal angle = std::atan2(line.dy(), line.dx());
        const qreal head = qMax(10.0, stroke * 4.0);
        const QPointF wing1 = end - QPointF(std::cos(angle - 0.5) * head,
                                            std::sin(angle - 0.5) * head);
        const QPointF wing2 = end - QPointF(std::cos(angle + 0.5) * head,
                                            std::sin(angle + 0.5) * head);
        QPolygonF arrowHead;
        arrowHead << end << wing1 << wing2;
        painter.setBrush(annotation.color);
        painter.drawPolygon(arrowHead);
        break;
    }
    case Tool::Rectangle:
        if (annotation.points.size() >= 2)
            painter.drawRect(normalizedRect(annotation.points));
        break;
    case Tool::Ellipse:
        if (annotation.points.size() >= 2)
            painter.drawEllipse(normalizedRect(annotation.points));
        break;
    case Tool::Text: {
        const QFont font = textAnnotationFont(annotation.fontSize, m_devicePixelRatio);
        const QFontMetricsF metrics(font);
        const QStringList lines = annotation.text.split(QLatin1Char('\n'));
        const QPointF origin = annotation.points.first();
        const QSizeF contentSize = textAnnotationContentSize(font, lines);
        const QRectF boxRect = QRectF(origin, contentSize)
                                   .adjusted(-textAnnotationPadX(font), -textAnnotationPadY(font),
                                             textAnnotationPadX(font), textAnnotationPadY(font));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(8, 9, 12, 190));
        painter.drawRoundedRect(boxRect, qMax(2.0, font.pixelSize() * 0.25),
                                qMax(2.0, font.pixelSize() * 0.25));
        painter.setPen(annotation.color);
        painter.setBrush(Qt::NoBrush);
        painter.setFont(font);
        for (int i = 0; i < lines.size(); ++i) {
            const qreal baseline = origin.y() + metrics.ascent() + i * metrics.lineSpacing();
            painter.drawText(QPointF(origin.x(), baseline), lines.at(i));
        }
        break;
    }
    case Tool::Mosaic:
    case Tool::Blur: {
        if (annotation.points.size() < 2)
            break;
        const QRectF rect = normalizedRect(annotation.points);
        if (annotation.id < 0) {
            // 草稿阶段只画廉价预览，松手提交后再做真正的像素级遮盖。
            painter.setPen(QPen(QColor(255, 255, 255, 170), 2, Qt::DashLine));
            painter.setBrush(QColor(120, 120, 120, 130));
            painter.drawRect(rect);
            break;
        }
        const QImage effect = buildRedaction(annotation);
        if (!effect.isNull())
            painter.drawImage(rect, effect, QRectF(0, 0, effect.width(), effect.height()));
        break;
    }
    case Tool::Solid:
        if (annotation.points.size() >= 2) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(annotation.color);
            painter.drawRect(normalizedRect(annotation.points));
        }
        break;
    }
}

void AnnotationEditor::drawAnnotations(QPainter& painter, bool includeSelection,
                                       bool includeDraft) const
{
    for (const Annotation& annotation : m_annotations)
        drawOneAnnotation(painter, annotation);

    if (includeDraft && !m_draft.points.isEmpty()
        && !(m_draft.tool == Tool::Text && m_draft.text.isEmpty()))
        drawOneAnnotation(painter, m_draft);

    if (includeSelection && m_selectedIndex >= 0 && m_selectedIndex < m_annotations.size()) {
        const QRectF bounds = annotationBounds(m_annotations.at(m_selectedIndex));
        QPen pen(theme::accent(), 2.0, Qt::DashLine);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(bounds);
    }
}

QImage AnnotationEditor::buildRedaction(const Annotation& annotation) const
{
    if (annotation.points.size() < 2)
        return {};
    if (m_effectCache.contains(annotation.id))
        return m_effectCache.value(annotation.id);

    const QRect rect = normalizedRect(annotation.points).toAlignedRect().intersected(m_image.rect());
    if (rect.isEmpty())
        return {};

    const QImage source = m_image.copy(rect);
    QImage effect;
    if (annotation.tool == Tool::Mosaic) {
        const int block = qMax(4, qRound(annotation.width * m_devicePixelRatio * 3));
        const QSize small(qMax(1, source.width() / block), qMax(1, source.height() / block));
        effect = source.scaled(small, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                     .scaled(source.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
    } else {
        const int radius = qMax(2, qRound(annotation.width * m_devicePixelRatio * 2));
        effect = boxBlur(source, radius);
    }

    m_effectCache.insert(annotation.id, effect);
    return effect;
}

void AnnotationEditor::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    const QRect image = imageRect();
    const QRect frame = image.adjusted(-kFrame, -kFrame, kFrame, kFrame);
    theme::paintSoftShadow(painter, QRectF(frame), kFrame + 2, kMargin, 140);
    painter.fillRect(frame, QColor(8, 9, 12, 190));
    painter.fillRect(frame.adjusted(kEdge, kEdge, -kEdge, -kEdge), theme::accent());
    painter.drawPixmap(image.topLeft(), m_displayCache);

    painter.save();
    painter.translate(image.topLeft());
    painter.scale(image.width() / qreal(qMax(1, m_image.width())),
                  image.height() / qreal(qMax(1, m_image.height())));
    painter.setClipRect(QRectF(m_image.rect()));
    drawAnnotations(painter, true, true);
    painter.restore();

    if (m_cropMode)
        drawCropOverlay(painter);

    const QRect leftBar = leftToolbarRect();
    theme::paintSoftShadow(painter, QRectF(leftBar), 12, 10);
    theme::paintGlassPanel(painter, QRectF(leftBar), 12);

    for (int i = 0; i < toolButtonCount(m_cropEnabled); ++i) {
        const auto button = static_cast<ToolButton>(i);
        const QRect area = toolButtonRect(button);
        const QRectF face = QRectF(area).adjusted(1, 1, -1, -1);
        const bool active = m_cropMode ? button == ToolButton::Crop
                                       : isActiveToolButton(button, m_tool);
        const bool hovered = !m_cropMode && m_hasHoveredTool && m_hoveredTool == button;
        const bool pressed = !m_cropMode && m_hasPressedTool && m_pressedTool == button;
        if (active) {
            theme::paintButtonHover(painter, face, 10, false);
            painter.setPen(QPen(theme::accent(), 1.5));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(face.adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
        } else if (hovered || pressed) {
            theme::paintButtonHover(painter, face, 10, pressed);
        }

        QColor color = theme::textPrimary();
        if (button == ToolButton::Select && m_tool == Tool::Select)
            color = theme::accent();
        if (button == ToolButton::Crop && m_cropMode)
            color = theme::accent();
        if (button == ToolButton::Color)
            color = m_color;
        if (m_cropMode && button != ToolButton::Crop) {
            color.setAlpha(70);
        } else if (!m_cropMode
                   && ((button == ToolButton::Undo && m_undoStack.isEmpty())
                       || (button == ToolButton::Redo && m_redoStack.isEmpty())
                       || (button == ToolButton::Delete && m_selectedIndex < 0))) {
            color.setAlpha(80);
        }
        drawToolIcon(painter, area, button, color);
    }

    const QRect actionBar = actionToolbarRect();
    theme::paintSoftShadow(painter, QRectF(actionBar), 12, 10);
    theme::paintGlassPanel(painter, QRectF(actionBar), 12);

    const ActionButton normalButtons[] = {ActionButton::Confirm, ActionButton::Save,
                                          ActionButton::Pin, ActionButton::Cancel};
    const ActionButton cropButtons[] = {ActionButton::ApplyCrop, ActionButton::CancelCrop};
    const ActionButton* buttons = m_cropMode ? cropButtons : normalButtons;
    const int buttonCount = m_cropMode ? 2 : 4;
    for (int i = 0; i < buttonCount; ++i) {
        const ActionButton button = buttons[i];
        const QRect area = actionButtonRect(button);
        const QRectF face = QRectF(area).adjusted(1, 1, -1, -1);
        const bool pressed = m_hasPressedAction && m_pressedAction == button;
        const bool primary = button == ActionButton::Confirm || button == ActionButton::ApplyCrop;
        const bool danger = button == ActionButton::Cancel || button == ActionButton::CancelCrop;
        if (primary) {
            theme::paintPrimaryButton(painter, face, 10);
        } else if (button == m_hoveredAction || pressed) {
            if (danger) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(255, 107, 107, pressed ? 58 : 34));
                painter.drawRoundedRect(face, 10, 10);
            } else {
                theme::paintButtonHover(painter, face, 10, pressed);
            }
        }

        QColor color = theme::textPrimary();
        switch (button) {
        case ActionButton::Confirm:
        case ActionButton::ApplyCrop:
            color = Qt::white;
            break;
        case ActionButton::Pin:
            color = theme::accent();
            break;
        case ActionButton::Cancel:
        case ActionButton::CancelCrop:
            color = theme::danger();
            break;
        default:
            break;
        }

        switch (button) {
        case ActionButton::Confirm:
        case ActionButton::ApplyCrop:
            toolbaricons::drawCheckIcon(painter, area, color);
            break;
        case ActionButton::Save:
            toolbaricons::drawSaveIcon(painter, area, color);
            break;
        case ActionButton::Pin:
            toolbaricons::drawPinIcon(painter, area, color);
            break;
        case ActionButton::Cancel:
        case ActionButton::CancelCrop:
            toolbaricons::drawCrossIcon(painter, area, color);
            break;
        default:
            break;
        }
    }
}

void AnnotationEditor::keyPressEvent(QKeyEvent* event)
{
    if (m_cropMode) {
        switch (event->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            triggerActionButton(ActionButton::ApplyCrop);
            return;
        case Qt::Key_Escape:
            triggerActionButton(ActionButton::CancelCrop);
            return;
        default:
            QWidget::keyPressEvent(event);
            return;
        }
    }
    if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_Z) {
        if (event->modifiers() & Qt::ShiftModifier)
            redo();
        else
            undo();
        return;
    }
    if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_Y) {
        redo();
        return;
    }
    switch (event->key()) {
    case Qt::Key_Delete:
    case Qt::Key_Backspace:
        deleteSelected();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        triggerActionButton(ActionButton::Confirm);
        return;
    case Qt::Key_Escape:
        triggerActionButton(ActionButton::Cancel);
        return;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

void AnnotationEditor::mousePressEvent(QMouseEvent* event)
{
    const QPoint position = event->position().toPoint();
    if (m_textEditing)
        finishTextAnnotation(true);

    if (event->button() == Qt::RightButton) {
        if (m_cropMode) {
            exitCropMode();
            return;
        }
        if (m_drawing) {
            m_drawing = false;
            m_draft = Annotation();
            update(imageRect());
        } else {
            emit canceled();
            close();
        }
        return;
    }

    const ToolButton toolCandidate = toolButtonAt(position);
    const bool onDisabledToolbar = m_cropMode && leftToolbarRect().contains(position);
    const bool onUiChrome = onDisabledToolbar
                            || (m_cropMode && actionToolbarRect().contains(position));
    const bool onToolButton = !m_cropMode && leftToolbarRect().contains(position)
                              && toolButtonRect(toolCandidate).contains(position);
    const ActionButton actionCandidate = actionButtonAt(position);
    const bool onActionButton = actionCandidate != ActionButton::None;
    const CropRect::Handle cropHandle = m_cropMode ? cropHandleAt(event->position())
                                                   : CropRect::Handle::None;

    if (!onUiChrome
        && (event->button() == Qt::MiddleButton
            || (event->button() == Qt::LeftButton
                && ((event->modifiers() & Qt::AltModifier)
                    || (!onToolButton && !onActionButton && cropHandle == CropRect::Handle::None
                        && !imageRect().contains(position)))))) {
        m_windowDragging = true;
        m_windowDragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    if (event->button() != Qt::LeftButton)
        return;

    if (onActionButton) {
        m_hasPressedAction = true;
        m_pressedAction = actionCandidate;
        update(actionToolbarRect());
        return;
    }
    if (m_cropMode) {
        if (onUiChrome || cropHandle == CropRect::Handle::None)
            return;
        m_cropDragging = true;
        m_cropDragHandle = cropHandle;
        m_cropHoveredHandle = cropHandle;
        m_cropAtPress = m_crop;
        m_cropDragStart = displayToCropImage(event->position());
        m_tooltip->hideText();
        setCursor(cropCursorAt(position, cropHandle));
        update(imageRect());
        return;
    }
    if (onToolButton) {
        m_hasPressedTool = true;
        m_pressedTool = toolCandidate;
        update(leftToolbarRect());
        return;
    }
    if (!imageRect().contains(position))
        return;

    const QPointF imagePos = displayToImage(position);
    if (m_tool == Tool::Select) {
        m_selectedIndex = -1;
        for (int i = m_annotations.size() - 1; i >= 0; --i) {
            if (hitTest(m_annotations.at(i), imagePos)) {
                m_selectedIndex = i;
                break;
            }
        }
        if (m_selectedIndex >= 0) {
            m_moving = true;
            m_moved = false;
            m_beforeChange = m_annotations;
            m_lastImagePos = imagePos;
        }
        update(imageRect());
        return;
    }

    Annotation draft;
    draft.tool = m_tool;
    draft.color = m_color;
    draft.width = m_widths.at(m_widthIndex);
    draft.fontSize = qMax(14, qRound(draft.width * 5));
    draft.points.append(imagePos);
    if (m_tool != Tool::Text)
        draft.points.append(imagePos);
    m_draft = draft;
    m_drawing = true;
    m_updateThrottle.restart();
    update(imageRect());
}

void AnnotationEditor::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint position = event->position().toPoint();

    if (m_windowDragging) {
        m_tooltip->hideText();
        move(event->globalPosition().toPoint() - m_windowDragOffset);
        return;
    }

    if (m_cropMode) {
        if (m_cropDragging) {
            m_tooltip->hideText();
            const QPointF current = displayToCropImage(event->position());
            const QPoint delta(qRound(current.x() - m_cropDragStart.x()),
                               qRound(current.y() - m_cropDragStart.y()));
            CropRect candidate = m_cropAtPress;
            if (candidate.resize(m_cropDragHandle, delta)
                && candidate.rect() != m_crop.rect()) {
                m_crop = candidate;
                update(imageRect());
            }
            return;
        }
        updateCropHover(position, event->globalPosition().toPoint());
        return;
    }

    if ((m_moving || m_drawing) && imageRect().contains(position)) {
        m_tooltip->hideText();
        const QPointF imagePos = displayToImage(position);
        if (m_moving && m_selectedIndex >= 0) {
            const QPointF delta = imagePos - m_lastImagePos;
            if (!qFuzzyIsNull(delta.x()) || !qFuzzyIsNull(delta.y())) {
                Annotation& selected = m_annotations[m_selectedIndex];
                for (QPointF& point : selected.points)
                    point += delta;
                m_lastImagePos = imagePos;
                m_moved = true;
                requestCanvasUpdate();
            }
            return;
        }
        if (m_drawing) {
            if (m_tool == Tool::Pen || m_tool == Tool::Highlighter) {
                const QPointF last = m_draft.points.last();
                const qreal displayScale =
                    qreal(imageRect().width()) / qreal(qMax(1, m_image.width()));
                const qreal step = qMax(1.0, 1.5 / qMax(0.0001, displayScale));
                if (std::hypot(imagePos.x() - last.x(), imagePos.y() - last.y()) >= step) {
                    m_draft.points.append(imagePos);
                    requestCanvasUpdate();
                }
            } else if (m_draft.points.size() >= 2) {
                m_draft.points[1] = imagePos;
                requestCanvasUpdate();
            }
        }
        return;
    }

    const bool insideLeftToolbar = leftToolbarRect().contains(position);
    const ToolButton hoveredTool = toolButtonAt(position);
    const bool overToolButton = insideLeftToolbar && toolButtonRect(hoveredTool).contains(position);
    const ActionButton hoveredAction = actionToolbarRect().contains(position)
                                           ? actionButtonAt(position)
                                           : ActionButton::None;
    const bool overActionButton = hoveredAction != ActionButton::None;
    if (overToolButton != m_hasHoveredTool || (overToolButton && hoveredTool != m_hoveredTool)
        || hoveredAction != m_hoveredAction) {
        m_hasHoveredTool = overToolButton;
        m_hoveredTool = hoveredTool;
        m_hoveredAction = hoveredAction;
        const bool overButton = overToolButton || overActionButton;
        setCursor(overButton ? Qt::PointingHandCursor
                             : (imageRect().contains(position) ? Qt::CrossCursor
                                                               : Qt::OpenHandCursor));
        update(leftToolbarRect());
        update(actionToolbarRect());
    }

    const QPoint globalPos = event->globalPosition().toPoint();
    if (overToolButton)
        m_tooltip->showText(globalPos, toolButtonTooltip(hoveredTool));
    else if (overActionButton)
        m_tooltip->showText(globalPos, actionButtonTooltip(hoveredAction));
    else
        m_tooltip->hideText();
}

void AnnotationEditor::mouseReleaseEvent(QMouseEvent* event)
{
    const QPoint position = event->position().toPoint();

    if (m_windowDragging) {
        m_windowDragging = false;
        setCursor(Qt::OpenHandCursor);
        return;
    }

    if (m_hasPressedTool) {
        const ToolButton pressed = m_pressedTool;
        m_hasPressedTool = false;
        if (toolButtonAt(position) == pressed && leftToolbarRect().contains(position))
            triggerToolButton(pressed);
        else
            update(leftToolbarRect());
        return;
    }

    if (m_hasPressedAction) {
        const ActionButton pressed = m_pressedAction;
        m_hasPressedAction = false;
        if (actionButtonAt(position) == pressed && actionToolbarRect().contains(position))
            triggerActionButton(pressed);
        else
            update(actionToolbarRect());
        return;
    }

    if (m_cropMode) {
        if (m_cropDragging) {
            m_cropDragging = false;
            m_cropDragHandle = CropRect::Handle::None;
            m_cropHoveredHandle = cropHandleAt(event->position());
            setCursor(cropCursorAt(position, m_cropHoveredHandle));
            update(imageRect());
            update(actionToolbarRect());
        }
        return;
    }

    if (m_moving) {
        m_moving = false;
        if (m_moved) {
            pushUndoSnapshot(m_beforeChange);
            m_effectCache.clear();
        }
        m_beforeChange.clear();
        return;
    }

    if (!m_drawing)
        return;

    m_drawing = false;
    Annotation annotation = m_draft;
    m_draft = Annotation();

    if (annotation.tool == Tool::Text) {
        beginTextAnnotation(annotation.points.first());
        return;
    } else if (annotation.points.size() >= 2) {
        const QPointF start = annotation.points.first();
        const QPointF end = annotation.points.last();
        if (std::hypot(end.x() - start.x(), end.y() - start.y())
            < 3.0 * m_devicePixelRatio) {
            update(imageRect());
            return;
        }
    } else {
        update(imageRect());
        return;
    }

    annotation.id = m_nextId++;
    pushUndo();
    m_annotations.append(annotation);
    m_selectedIndex = m_annotations.size() - 1;
    m_effectCache.remove(annotation.id);
    update(imageRect());
}

void AnnotationEditor::wheelEvent(QWheelEvent* event)
{
    const int delta = event->angleDelta().y();
    if (delta == 0 || !imageRect().contains(event->position().toPoint())) {
        event->ignore();
        return;
    }
    if (m_textEditing)
        finishTextAnnotation(true);

    const qreal target = qBound(kMinZoom, m_zoom * std::pow(1.1, delta / 120.0), kMaxZoom);
    if (qFuzzyCompare(target, m_zoom)) {
        event->accept();
        return;
    }

    const QPoint globalPos = event->globalPosition().toPoint();
    const QPoint local = mapFromGlobal(globalPos);
    const QRect image = imageRect();
    const qreal anchorX = qreal(local.x() - image.left()) / qreal(qMax(1, image.width()));
    const qreal anchorY = qreal(local.y() - image.top()) / qreal(qMax(1, image.height()));

    m_zoom = target;
    m_displaySize = (QSizeF(m_baseSize) * m_zoom).toSize();
    m_displaySize.setWidth(qMax(1, m_displaySize.width()));
    m_displaySize.setHeight(qMax(1, m_displaySize.height()));
    applyDisplaySize();
    rebuildDisplayCache();

    const QPointF newLocal(image.left() + anchorX * m_displaySize.width(),
                           image.top() + anchorY * m_displaySize.height());
    move(pos() + (globalPos - mapToGlobal(newLocal.toPoint())));
    if (m_cropMode)
        updateCropHover(mapFromGlobal(globalPos), globalPos);
    event->accept();
}

void AnnotationEditor::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    raise();
    activateWindow();
    setFocus(Qt::OtherFocusReason);
}

void AnnotationEditor::leaveEvent(QEvent* event)
{
    m_tooltip->hideText();
    if (m_cropMode && !m_cropDragging
        && m_cropHoveredHandle != CropRect::Handle::None) {
        m_cropHoveredHandle = CropRect::Handle::None;
        update(imageRect());
    }
    QWidget::leaveEvent(event);
}

void AnnotationEditor::pushUndo()
{
    pushUndoSnapshot(m_annotations);
}

void AnnotationEditor::pushUndoSnapshot(const QVector<Annotation>& snapshot)
{
    m_undoStack.append(snapshot);
    if (m_undoStack.size() > kMaxUndo)
        m_undoStack.remove(0, m_undoStack.size() - kMaxUndo);
    m_redoStack.clear();
    update(leftToolbarRect());
    update(imageRect());
}

void AnnotationEditor::undo()
{
    if (m_undoStack.isEmpty())
        return;
    m_redoStack.append(m_annotations);
    m_annotations = m_undoStack.takeLast();
    m_effectCache.clear();
    m_selectedIndex = -1;
    update(leftToolbarRect());
    update(imageRect());
}

void AnnotationEditor::redo()
{
    if (m_redoStack.isEmpty())
        return;
    m_undoStack.append(m_annotations);
    m_annotations = m_redoStack.takeLast();
    m_effectCache.clear();
    m_selectedIndex = -1;
    update(leftToolbarRect());
    update(imageRect());
}

void AnnotationEditor::deleteSelected()
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_annotations.size())
        return;
    pushUndo();
    m_annotations.removeAt(m_selectedIndex);
    m_effectCache.clear();
    m_selectedIndex = -1;
    update(leftToolbarRect());
    update(imageRect());
}

void AnnotationEditor::triggerToolButton(ToolButton button)
{
    if (m_textEditing)
        finishTextAnnotation(true);

    switch (button) {
    case ToolButton::Select:
    case ToolButton::Pen:
    case ToolButton::Highlighter:
    case ToolButton::Line:
    case ToolButton::Arrow:
    case ToolButton::Rectangle:
    case ToolButton::Ellipse:
    case ToolButton::Text:
    case ToolButton::Mosaic:
    case ToolButton::Blur:
    case ToolButton::Solid:
        m_tool = button == ToolButton::Select ? Tool::Select : static_cast<Tool>(button);
        m_selectedIndex = -1;
        break;
    case ToolButton::Undo:
        undo();
        return;
    case ToolButton::Redo:
        redo();
        return;
    case ToolButton::Delete:
        deleteSelected();
        return;
    case ToolButton::Crop:
        enterCropMode();
        return;
    case ToolButton::Color: {
        QColor chosen;
        if (promptAnnotationColor(m_color, &chosen))
            m_color = chosen;
        break;
    }
    case ToolButton::Width:
        m_widthIndex = (m_widthIndex + 1) % m_widths.size();
        break;
    }
    update(leftToolbarRect());
    update(imageRect());
}

void AnnotationEditor::triggerActionButton(ActionButton button)
{
    if (m_textEditing && button != ActionButton::None)
        finishTextAnnotation(button != ActionButton::Cancel);

    switch (button) {
    case ActionButton::Confirm:
        emit accepted(result());
        break;
    case ActionButton::Save:
        emit saveRequested(result());
        break;
    case ActionButton::Pin:
        emit pinRequested(result());
        break;
    case ActionButton::Cancel:
        emit canceled();
        break;
    case ActionButton::ApplyCrop:
        applyCrop();
        return;
    case ActionButton::CancelCrop:
        exitCropMode();
        return;
    default:
        return;
    }
    close();
}
