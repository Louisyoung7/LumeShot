#include "ui/longcapture/thumbnailmodel.h"

#include <QPainter>

namespace {
constexpr qreal kMinimumScale = 0.05;
}

ThumbnailModel::ThumbnailModel(const QSize& viewSize, qreal compressionStep, QObject* parent)
    : QObject(parent)
    , m_viewSize(qMax(1, viewSize.width()), qMax(1, viewSize.height()))
    , m_compressionStep(compressionStep > 0.0 && compressionStep < 1.0 ? compressionStep : 0.8)
{
    m_cache = QImage(m_viewSize, QImage::Format_RGB32);
    m_cache.fill(Qt::black);
}

void ThumbnailModel::setThumbnail(const QImage& source, int rows)
{
    if (source.isNull() || rows <= 0) {
        reset();
        return;
    }
    if (rows < m_sourceRows)
        reset();

    m_source = source;
    m_sourceRows = qMin(rows, source.height());
    if (m_cache.isNull()) {
        m_cache = QImage(m_viewSize, QImage::Format_RGB32);
        m_cache.fill(Qt::black);
    }

    ensureFits();
    appendNewRows();
    emit changed();
}

void ThumbnailModel::reset()
{
    m_source = QImage();
    m_sourceRows = 0;
    m_cachedRows = 0;
    m_scale = 1.0;
    m_cache = QImage(m_viewSize, QImage::Format_RGB32);
    m_cache.fill(Qt::black);
    emit changed();
}

void ThumbnailModel::ensureFits()
{
    while (m_sourceRows * m_scale > m_viewSize.height() && m_scale > kMinimumScale) {
        m_scale *= m_compressionStep;
        rebuildCache();
    }
}

void ThumbnailModel::rebuildCache()
{
    m_cache.fill(Qt::black);
    QPainter painter(&m_cache);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRect source(0, 0, m_source.width(), m_sourceRows);
    const QRect target(0, 0, m_viewSize.width(),
                       qMax(1, qRound(m_sourceRows * m_scale)));
    painter.drawImage(target, m_source, source);
    painter.end();
    m_cachedRows = m_sourceRows;
}

void ThumbnailModel::appendNewRows()
{
    if (m_sourceRows <= m_cachedRows)
        return;

    QPainter painter(&m_cache);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const int y0 = qRound(m_cachedRows * m_scale);
    if (y0 >= m_viewSize.height()) {
        m_cachedRows = m_sourceRows;
        painter.end();
        return;
    }
    const int y1 = qMax(y0 + 1, qMin(m_viewSize.height(), qRound(m_sourceRows * m_scale)));
    const QRect source(0, m_cachedRows, m_source.width(), m_sourceRows - m_cachedRows);
    painter.drawImage(QRect(0, y0, m_viewSize.width(), y1 - y0), m_source, source);
    painter.end();
    m_cachedRows = m_sourceRows;
}
