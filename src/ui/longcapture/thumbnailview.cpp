#include "ui/longcapture/thumbnailview.h"

#include "ui/longcapture/thumbnailmodel.h"

#include <QPaintEvent>
#include <QPainter>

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
    painter.fillRect(rect(), QColor(0, 0, 0, 90));
    if (m_model && !m_model->cache().isNull())
        painter.drawImage(0, 0, m_model->cache());
}
