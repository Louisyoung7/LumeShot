#include "ui/longcapture/longcapturesidebar.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
constexpr int kPreviewWidth = 140;   // 预览区尺寸
constexpr int kPreviewHeight = 260;
} // namespace

// 固定比例、底部跟随的预览：只显示最近一屏缩略图，新内容从底部推进、旧内容上移
class SidebarThumbnailLabel : public QLabel {
public:
    explicit SidebarThumbnailLabel(QWidget* parent = nullptr)
        : QLabel(parent)
    {
    }

    void setThumbnail(const QImage& image, int rows)
    {
        m_image = image;
        m_rows = rows;
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.fillRect(rect(), QColor(0, 0, 0, 90));

        if (m_image.isNull() || m_rows <= 0)
            return;
        const int rows = qMin(m_rows, m_image.height());
        if (rows <= 0)
            return;

        // 不做整体缩放：始终按 1:1 显示缓冲尾部最近的一屏，视觉上平滑向上滚动
        const int visibleRows = qMin(rows, height());
        const QRect source(0, rows - visibleRows, m_image.width(), visibleRows);
        const QRect target(0, height() - visibleRows, width(), visibleRows);
        painter.drawImage(target, m_image, source);
    }

private:
    QImage m_image;
    int m_rows = 0;
};

LongCaptureSidebar::LongCaptureSidebar(QWidget* parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::StrongFocus);
    setFixedWidth(kPreviewWidth + 32);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(8);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    m_preview = new SidebarThumbnailLabel(this);
    m_preview->setFixedSize(kPreviewWidth, kPreviewHeight);
    layout->addWidget(m_preview);

    m_sizeLabel = new QLabel(QStringLiteral("已截取 0 px"), this);
    m_sizeLabel->setStyleSheet(QStringLiteral("color: white;"));
    m_sizeLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_sizeLabel);

    auto* hint = new QLabel(QStringLiteral("请滚动页面继续截取"), this);
    hint->setStyleSheet(QStringLiteral("color: #aaaaaa;"));
    hint->setAlignment(Qt::AlignCenter);
    layout->addWidget(hint);

    auto* buttonRow = new QHBoxLayout;
    buttonRow->setSpacing(8);
    auto* finishButton = new QPushButton(QStringLiteral("完成"), this);
    auto* cancelButton = new QPushButton(QStringLiteral("取消"), this);
    finishButton->setToolTip(QStringLiteral("Enter"));
    cancelButton->setToolTip(QStringLiteral("Esc"));
    buttonRow->addWidget(finishButton);
    buttonRow->addWidget(cancelButton);
    layout->addLayout(buttonRow);

    connect(finishButton, &QPushButton::clicked, this, &LongCaptureSidebar::finishRequested);
    connect(cancelButton, &QPushButton::clicked, this, &LongCaptureSidebar::cancelRequested);
}

void LongCaptureSidebar::setCapture(const QImage& thumbnail, int thumbnailRows,
                                    int logicalHeight)
{
    m_preview->setThumbnail(thumbnail, thumbnailRows);
    m_sizeLabel->setText(QStringLiteral("已截取 %1 px").arg(logicalHeight));
}

void LongCaptureSidebar::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(24, 24, 24, 235));
    painter.drawRoundedRect(rect(), 8, 8);
}

void LongCaptureSidebar::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        emit finishRequested();
        return;
    case Qt::Key_Escape:
        emit cancelRequested();
        return;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}
