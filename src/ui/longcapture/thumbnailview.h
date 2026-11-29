// 模块 ui：缩略图视图——只负责 1:1 绘制模型缓存。
#pragma once

#include <QWidget>

class ThumbnailModel;

class ThumbnailView : public QWidget {
    Q_OBJECT

public:
    explicit ThumbnailView(QWidget* parent = nullptr);

    void setModel(ThumbnailModel* model);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ThumbnailModel* m_model = nullptr;
};
