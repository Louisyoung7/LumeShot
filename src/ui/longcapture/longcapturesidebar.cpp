#include "ui/longcapture/longcapturesidebar.h"

#include "ui/longcapture/thumbnailmodel.h"
#include "ui/longcapture/thumbnailview.h"

#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
constexpr int kPreviewWidth = 140;   // 预览区尺寸
constexpr int kPreviewHeight = 260;
constexpr int kShadowMargin = 16;    // 给面板投影留出的空间
} // namespace

LongCaptureSidebar::LongCaptureSidebar(QWidget* parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::StrongFocus);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(kShadowMargin, kShadowMargin, kShadowMargin, kShadowMargin);
    outer->setSizeConstraint(QLayout::SetFixedSize);

    auto* panel = new QFrame(this);
    panel->setObjectName(QStringLiteral("hudCard"));
    auto* shadow = new QGraphicsDropShadowEffect(panel);
    shadow->setBlurRadius(34);
    shadow->setOffset(0, 10);
    shadow->setColor(QColor(0, 0, 0, 165));
    panel->setGraphicsEffect(shadow);
    outer->addWidget(panel);

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    auto* titleDot = new QLabel(panel);
    titleDot->setObjectName(QStringLiteral("accentDot"));
    titleDot->setFixedSize(8, 8);
    auto* title = new QLabel(QStringLiteral("滚动长截图"), panel);
    title->setObjectName(QStringLiteral("cardTitle"));

    auto* header = new QHBoxLayout;
    header->setSpacing(7);
    header->addWidget(titleDot);
    header->addWidget(title);
    header->addStretch(1);
    layout->addLayout(header);

    m_thumbnailModel = new ThumbnailModel(QSize(kPreviewWidth, kPreviewHeight), 0.8, this);
    m_preview = new ThumbnailView(panel);
    m_preview->setFixedSize(kPreviewWidth, kPreviewHeight);
    m_preview->setModel(m_thumbnailModel);
    layout->addWidget(m_preview, 0, Qt::AlignHCenter);

    m_sizeLabel = new QLabel(QStringLiteral("已截取 0 px"), panel);
    m_sizeLabel->setObjectName(QStringLiteral("accentLabel"));
    m_sizeLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_sizeLabel);

    auto* hint = new QLabel(QStringLiteral("请滚动页面继续截取"), panel);
    hint->setObjectName(QStringLiteral("hint"));
    hint->setAlignment(Qt::AlignCenter);
    layout->addWidget(hint);

    auto* buttonRow = new QHBoxLayout;
    buttonRow->setSpacing(8);
    auto* finishButton = new QPushButton(QStringLiteral("完成"), panel);
    finishButton->setProperty("role", "primary");
    finishButton->setToolTip(QStringLiteral("Enter"));
    auto* cancelButton = new QPushButton(QStringLiteral("取消"), panel);
    cancelButton->setProperty("role", "ghost");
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
    m_thumbnailModel->setThumbnail(thumbnail, thumbnailRows);
    m_sizeLabel->setText(QStringLiteral("已截取 %1 px").arg(logicalHeight));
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
