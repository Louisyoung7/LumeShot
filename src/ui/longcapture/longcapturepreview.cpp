#include "ui/longcapture/longcapturepreview.h"

LongCapturePreview::LongCapturePreview(const QImage& image, const QRect& available, QWidget* parent)
    : AnnotationEditor(QPixmap::fromImage(image), available, parent, true)
{
}
