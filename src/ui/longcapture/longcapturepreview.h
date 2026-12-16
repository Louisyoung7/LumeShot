// 模块 ui：长截图结果预览——复用共用的标注编辑器承载拼接结果与确认/保存/钉图。
#pragma once

#include "ui/editor/annotationeditor.h"

#include <QImage>
#include <QRect>

class LongCapturePreview : public AnnotationEditor {
    Q_OBJECT

public:
    // available 用于计算预览的最大显示尺寸（通常是选区所在屏幕的可用区域）
    LongCapturePreview(const QImage& image, const QRect& available, QWidget* parent = nullptr);
};
