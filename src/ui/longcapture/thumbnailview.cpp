#include "ui/longcapture/thumbnailview.h"

#include "ui/longcapture/thumbnailmodel.h"

#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>

ThumbnailView::ThumbnailView(QWidget* parent)
    : QWidget(parent)
{
}

void ThumbnailView::setModel(ThumbnailModel* model)
{
    if (m_model)
        QObject::disconnect(m_model, nullptr, this, nullptr);
    m_model = model;
    if (m_model) {
        QObject::connect(m_model, &ThumbnailModel::changed, this, [this] { update(); });
    }
    update();
}

void ThumbnailView::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath clip;
    clip.addRoundedRect(frame, 10, 10);

    painter.save();
    painter.setClipPath(clip);
    painter.fillRect(rect(), QColor(10, 11, 15, 160));
    if (m_model && !m_model->cache().isNull())
        painter.drawImage(0, 0, m_model->cache());
    painter.restore();

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 30), 1));
    painter.drawRoundedRect(frame, 10, 10);
}
