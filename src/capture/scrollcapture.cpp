#include "capture/scrollcapture.h"

#include "capture/qtframesource.h"
#include "capture/scrollprocessor.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QTimer>

namespace {
constexpr int kWatchdogIntervalMs = 400; // 无滚动事件时的兜底巡检间隔
} // namespace

ScrollCapture::ScrollCapture(QObject* parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
    , m_frameSource(std::make_unique<QtFrameSource>())
{
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &ScrollCapture::captureFrame);

    m_processor = new ScrollProcessor; // 无 parent：线程归属由显式管理
    m_processor->moveToThread(&m_workerThread);

    connect(this, &ScrollCapture::sessionBegin, m_processor, &ScrollProcessor::begin,
            Qt::QueuedConnection);
    connect(this, &ScrollCapture::frameReady, m_processor, &ScrollProcessor::processFrame,
            Qt::QueuedConnection);
    connect(this, &ScrollCapture::composeRequested, m_processor, &ScrollProcessor::compose,
            Qt::QueuedConnection);
    connect(this, &ScrollCapture::sessionCancel, m_processor, &ScrollProcessor::cancel,
            Qt::QueuedConnection);
    connect(m_processor, &ScrollProcessor::frameProcessed, this,
            &ScrollCapture::onFrameProcessed, Qt::AutoConnection);
    connect(m_processor, &ScrollProcessor::compositionDone, this,
            &ScrollCapture::onCompositionDone, Qt::AutoConnection);
}

ScrollCapture::~ScrollCapture()
{
    m_timer->stop();
    m_running = false;

    QObject::disconnect(this, nullptr, m_processor, nullptr);
    QObject::disconnect(m_processor, nullptr, this, nullptr);
    if (m_workerThread.isRunning()) {
        m_workerThread.quit();
        m_workerThread.wait();
    }
    delete m_processor;
    m_processor = nullptr;
}

void ScrollCapture::resetState()
{
    m_busy = false;
    m_composing = false;
    m_pendingFinish = false;
    m_pendingCancel = false;
}

void ScrollCapture::start(const QRect& region, int firstDelayMs)
{
    if (m_running)
        return;

    if (!m_workerThread.isRunning())
        m_workerThread.start();

    m_region = region;
    resetState();
    m_running = true;

    emit sessionBegin();
    m_timer->start(firstDelayMs);
}

void ScrollCapture::finish()
{
    if (!m_running || m_pendingCancel || m_composing)
        return;

    m_timer->stop();
    if (m_busy) {
        m_pendingFinish = true;
        return;
    }

    m_composing = true;
    emit composeRequested();
}

void ScrollCapture::cancelNow()
{
    m_running = false;
    m_timer->stop();
    emit sessionCancel();
    resetState();
    emit canceled();
}

void ScrollCapture::cancel()
{
    if (!m_running)
        return;

    m_timer->stop();
    if (m_busy || m_composing) {
        m_pendingCancel = true;
        m_pendingFinish = false;
        return;
    }
    cancelNow();
}

void ScrollCapture::scheduleNext()
{
    if (m_running && !m_busy && !m_composing && !m_pendingFinish && !m_pendingCancel)
        m_timer->start(kWatchdogIntervalMs);
}

void ScrollCapture::requestCapture()
{
    if (!m_running || m_composing || m_pendingFinish || m_pendingCancel)
        return;

    // 有滚动事件就把 watchdog 往后挪，避免事件流里再插入一次轮询抓帧
    m_timer->start(kWatchdogIntervalMs);
    if (m_busy)
        return;

    if (!qEnvironmentVariableIsEmpty("LUMESHOT_SCROLL_TIMING"))
        qInfo().noquote() << "[scroll-timing] scroll-event";
    captureFrame();
}

void ScrollCapture::captureFrame()
{
    if (!m_running || m_busy || m_composing || m_pendingFinish || m_pendingCancel) {
        scheduleNext();
        return;
    }

    const bool timing = !qEnvironmentVariableIsEmpty("LUMESHOT_SCROLL_TIMING");
    QElapsedTimer guiTimer;
    if (timing)
        guiTimer.start();

    QImage frame = m_frameSource->grab(m_region);
    if (timing)
        qInfo().noquote() << "[scroll-timing] grab" << guiTimer.nsecsElapsed() / 1e6 << "ms";
    if (frame.isNull()) {
        scheduleNext();
        return;
    }

    m_busy = true;
    m_timer->stop();
    emit frameReady(frame);
}

void ScrollCapture::onFrameProcessed(int outcome, int overlap, int misses, QSize frameSize,
                                     QImage piece, QImage thumbnail, int thumbnailRows,
                                     int logicalHeight)
{
    Q_UNUSED(overlap)
    Q_UNUSED(misses)
    Q_UNUSED(frameSize)
    Q_UNUSED(piece)

    const bool timing = !qEnvironmentVariableIsEmpty("LUMESHOT_SCROLL_TIMING");
    QElapsedTimer callbackTimer;
    if (timing)
        callbackTimer.start();

    m_busy = false;

    if (m_pendingCancel) {
        m_pendingCancel = false;
        cancelNow();
        return;
    }
    if (!m_running)
        return;

    if (outcome == int(ScrollSession::Outcome::Appended))
        emit previewChanged(thumbnail, thumbnailRows, logicalHeight);

    if (timing)
        qInfo().noquote() << "[scroll-timing] callback" << callbackTimer.nsecsElapsed() / 1e6
                          << "ms";

    if (m_pendingFinish) {
        m_pendingFinish = false;
        m_composing = true;
        emit composeRequested();
        return;
    }
    scheduleNext();
}

void ScrollCapture::onCompositionDone(QImage image)
{
    const bool wasCanceled = m_pendingCancel;
    m_composing = false;
    m_running = false;
    m_pendingCancel = false;

    if (wasCanceled) {
        emit sessionCancel();
        resetState();
        emit canceled();
        return;
    }

    resetState();
    emit finished(image);
}
