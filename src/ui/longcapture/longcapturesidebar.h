// 模块 ui：长截图侧边栏——显示缩略预览、已截高度与完成/取消按钮。
#pragma once

#include <QImage>
#include <QWidget>

class QLabel;
class ThumbnailModel;
class ThumbnailView;

class LongCaptureSidebar : public QWidget {
    Q_OBJECT

public:
    explicit LongCaptureSidebar(QWidget* parent = nullptr);

    // thumbnail 为缩略图缓冲，thumbnailRows 为其中有效行数，logicalHeight 为已截取的逻辑高度
    void setCapture(const QImage& thumbnail, int thumbnailRows, int logicalHeight);

signals:
    void finishRequested();
    void cancelRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    ThumbnailModel* m_thumbnailModel = nullptr;
    ThumbnailView* m_preview = nullptr;
    QLabel* m_sizeLabel = nullptr;
};
