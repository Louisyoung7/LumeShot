// 模块 ui：截图标注编辑器——普通截图与长截图共用的绘制、查看和导出窗口。
#pragma once

#include "ui/common/hovertooltip.h"
#include "ui/editor/cropgeometry.h"

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QPixmap>
#include <QString>
#include <QVector>
#include <QWidget>

class InlineTextEdit;
class QEvent;
class QKeyEvent;
class QMouseEvent;
class QPainter;
class QPaintEvent;
class QWheelEvent;

class AnnotationEditor : public QWidget {
    Q_OBJECT

public:
    enum class Tool {
        Select,
        Pen,
        Highlighter,
        Line,
        Arrow,
        Rectangle,
        Ellipse,
        Text,
        Mosaic,
        Blur,
        Solid
    };

    enum class ToolButton {
        Select = 0,
        Pen,
        Highlighter,
        Line,
        Arrow,
        Rectangle,
        Ellipse,
        Text,
        Mosaic,
        Blur,
        Solid,
        Undo,
        Redo,
        Delete,
        Color,
        Width,
        Crop
    };

    AnnotationEditor(const QPixmap& source, const QRect& available,
                     QWidget* parent = nullptr, bool cropEnabled = false);

    // 返回标注合成后的图像，尺寸与输入截图一致。
    QPixmap result() const;

signals:
    void accepted(const QPixmap& image);
    void saveRequested(const QPixmap& image);
    void pinRequested(const QPixmap& image);
    void canceled();

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct Annotation {
        Tool tool = Tool::Pen;
        QColor color;
        qreal width = 3.0;  // 逻辑像素；导出时按截图 DPR 换算
        int fontSize = 16; // 逻辑像素
        QVector<QPointF> points;
        QString text;
        int id = -1;
    };

    enum class ActionButton {
        None = -1,
        Confirm = 0,
        Save = 1,
        Pin = 2,
        Cancel = 3,
        ApplyCrop = 4,
        CancelCrop = 5
    };

    void applyDisplaySize();
    void resetViewForImage(bool recenter);
    void rebuildDisplayCache();
    void requestCanvasUpdate();
    QRect imageRect() const;
    QRect leftToolbarRect() const;
    QRect actionToolbarRect() const;
    QRect toolButtonRect(ToolButton button) const;
    QRect actionButtonRect(ActionButton button) const;
    ToolButton toolButtonAt(const QPoint& position) const;
    ActionButton actionButtonAt(const QPoint& position) const;
    QString toolButtonTooltip(ToolButton button) const;
    QString actionButtonTooltip(ActionButton button) const;
    QPointF displayToImage(const QPointF& position) const;
    QPointF displayToCropImage(const QPointF& position) const;
    QRectF cropDisplayRect() const;
    QPointF cropHandleCenter(CropRect::Handle handle) const;
    CropRect::Handle cropHandleAt(const QPointF& position) const;
    Qt::CursorShape cropCursorAt(const QPoint& position, CropRect::Handle handle) const;
    void updateCropHover(const QPoint& position, const QPoint& globalPos);
    void drawCropOverlay(QPainter& painter);
    void enterCropMode();
    void exitCropMode();
    void applyCrop();
    void transformAnnotationsForCrop(QVector<Annotation>& annotations, const QRect& cropRect);
    QRect inlineEditorRect(const QPointF& imagePos) const;
    void beginTextAnnotation(const QPointF& imagePos);
    void finishTextAnnotation(bool commit);

    QRectF annotationBounds(const Annotation& annotation) const;
    bool hitTest(const Annotation& annotation, const QPointF& position) const;
    void drawAnnotations(QPainter& painter, bool includeSelection, bool includeDraft) const;
    void drawOneAnnotation(QPainter& painter, const Annotation& annotation) const;
    QImage buildRedaction(const Annotation& annotation) const;

    void pushUndo();
    void pushUndoSnapshot(const QVector<Annotation>& snapshot);
    void undo();
    void redo();
    void deleteSelected();
    void triggerToolButton(ToolButton button);
    void triggerActionButton(ActionButton button);

    HoverTooltip* m_tooltip = nullptr;
    InlineTextEdit* m_textEditor = nullptr;
    Annotation m_textDraft;
    bool m_textEditing = false;
    bool m_finishingText = false;
    QPixmap m_source;
    QPixmap m_displayCache;
    QImage m_image;
    QElapsedTimer m_updateThrottle;
    qreal m_devicePixelRatio = 1.0;

    QSize m_baseSize;
    QSize m_displaySize;
    qreal m_zoom = 1.0;
    QRect m_available;

    Tool m_tool = Tool::Pen;
    QColor m_color = QColor(0xff, 0x4d, 0x4f);
    QVector<int> m_widths {2, 3, 5, 8, 12};
    int m_widthIndex = 1;

    QVector<Annotation> m_annotations;
    Annotation m_draft;
    QVector<Annotation> m_beforeChange;
    QVector<QVector<Annotation>> m_undoStack;
    QVector<QVector<Annotation>> m_redoStack;
    mutable QHash<int, QImage> m_effectCache;
    int m_nextId = 1;
    int m_selectedIndex = -1;

    QPointF m_lastImagePos;
    QPoint m_windowDragOffset;
    ToolButton m_hoveredTool = ToolButton::Select;
    ToolButton m_pressedTool = ToolButton::Select;
    bool m_hasHoveredTool = false;
    ActionButton m_hoveredAction = ActionButton::None;
    ActionButton m_pressedAction = ActionButton::None;
    bool m_hasPressedTool = false;
    bool m_hasPressedAction = false;
    bool m_drawing = false;
    bool m_moving = false;
    bool m_moved = false;
    bool m_windowDragging = false;

    bool m_cropEnabled = false;
    bool m_cropMode = false;
    CropRect m_crop {QSize(1, 1)};
    CropRect m_cropAtPress {QSize(1, 1)};
    CropRect::Handle m_cropDragHandle = CropRect::Handle::None;
    CropRect::Handle m_cropHoveredHandle = CropRect::Handle::None;
    bool m_cropDragging = false;
    QPointF m_cropDragStart;
};
