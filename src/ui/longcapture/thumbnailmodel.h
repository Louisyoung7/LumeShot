// 模块 ui：长截图缩略图模型——整图适配、按档压缩的缓存更新逻辑。
#pragma once

#include <QImage>
#include <QObject>
#include <QSize>

class ThumbnailModel : public QObject {
    Q_OBJECT

public:
    explicit ThumbnailModel(const QSize& viewSize, qreal compressionStep = 0.8,
                            QObject* parent = nullptr);

    void setThumbnail(const QImage& source, int rows);
    void reset();

    QImage cache() const { return m_cache; }
    qreal scale() const { return m_scale; }
    int cachedRows() const { return m_cachedRows; }
    int displayHeight() const
    {
        return m_sourceRows <= 0 ? 0 : qMin(m_viewSize.height(), qRound(m_sourceRows * m_scale));
    }
    QSize viewSize() const { return m_viewSize; }

signals:
    void changed();

private:
    void ensureFits();
    void rebuildCache();
    void appendNewRows();

    QSize m_viewSize;
    qreal m_compressionStep = 0.8;
    QImage m_source;
    int m_sourceRows = 0;
    QImage m_cache;
    int m_cachedRows = 0;
    qreal m_scale = 1.0;
};
