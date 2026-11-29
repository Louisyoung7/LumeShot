#include "capture/scrollcapture.h"

#include "capture/screencapture.h"

#include <QtConcurrent/QtConcurrentRun>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFuture>
#include <QPainter>
#include <QTimer>

#include <utility>

namespace {
constexpr int kCaptureIntervalMs = 200; // 抓帧间隔
constexpr int kPreviewWidth = 140;      // 侧边栏预览缩略图的宽度

const char* outcomeName(ScrollSession::Outcome outcome)
{
    switch (outcome) {
    case ScrollSession::Outcome::Ignored:
        return "ignored";
    case ScrollSession::Outcome::NoScroll:
        return "no-scroll";
    case ScrollSession::Outcome::NoMatch:
        return "no-match";
    case ScrollSession::Outcome::HeightLimit:
        return "height-limit";
    case ScrollSession::Outcome::Appended:
        return "appended";
    }
    return "unknown";
}
} // namespace

ScrollCapture::ScrollCapture(QObject* parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &ScrollCapture::captureFrame);
    connect(&m_frameWatcher, &QFutureWatcher<FrameProcessResult>::finished,
            this, &ScrollCapture::onFrameProcessed);
    connect(&m_composeWatcher, &QFutureWatcher<QImage>::finished,
            this, &ScrollCapture::onCompositionDone);
}

ScrollCapture::~ScrollCapture()
{
    m_timer->stop();
    m_running = false;

    // 析构期间断开回调，避免后台结果触发信号访问已释放的成员
    QObject::disconnect(&m_frameWatcher, nullptr, this, nullptr);
    QObject::disconnect(&m_composeWatcher, nullptr, this, nullptr);
    if (m_frameWatcher.isRunning())
        m_frameWatcher.waitForFinished();
    if (m_composeWatcher.isRunning())
        m_composeWatcher.waitForFinished();
}

void ScrollCapture::resetState()
{
    m_session.reset();
    m_thumbnailBuffer = QImage();
    m_thumbnailRows = 0;
    m_busy = false;
    m_composing = false;
    m_pendingFinish = false;
    m_pendingCancel = false;
}

void ScrollCapture::start(const QRect& region, int firstDelayMs)
{
    if (m_running || m_frameWatcher.isRunning() || m_composeWatcher.isRunning())
        return;

    m_region = region;
    resetState();
    m_debugIndex = 0;
    openDebugDump();
    m_running = true;
    m_timer->start(firstDelayMs);
}

void ScrollCapture::finish()
{
    if (!m_running || m_pendingCancel || m_composing)
        return;

    m_timer->stop();
    if (m_busy || m_composing) {
        m_pendingFinish = true;
        return;
    }
    startComposition();
}

void ScrollCapture::cancelNow()
{
    m_running = false;
    m_timer->stop();
    closeDebugDump(QImage(), QStringLiteral("canceled"));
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
        m_timer->start(kCaptureIntervalMs);
}

void ScrollCapture::captureFrame()
{
    if (!m_running || m_busy || m_composing || m_pendingFinish || m_pendingCancel)
        return;

    const bool timing = !qEnvironmentVariableIsEmpty("LUMESHOT_SCROLL_TIMING");
    QElapsedTimer guiTimer;
    if (timing)
        guiTimer.start();

    // 抓屏必须在 GUI 线程；描述子生成和重叠判定交给后台线程
    QImage frame = ScreenCapture::grabRegion(m_region).toImage();
    if (timing)
        qInfo().noquote() << "[scroll-timing] grab" << guiTimer.nsecsElapsed() / 1e6 << "ms";
    if (frame.isNull()) {
        scheduleNext();
        return;
    }
    if (!m_debugDir.isEmpty())
        dumpFrame(frame);

    m_busy = true;
    m_timer->stop();
    const QSize frameSize = frame.size();
    ScrollSession session = m_session;
    QImage workerFrame = frame;

    const QFuture<FrameProcessResult> future = QtConcurrent::run(
        [session, workerFrame, frameSize, timing]() mutable {
            QElapsedTimer workerTimer;
            if (timing)
                workerTimer.start();
            const ScrollSession::Result result = session.addFrame(workerFrame);
            if (timing)
                qInfo().noquote() << "[scroll-timing] process"
                                  << workerTimer.nsecsElapsed() / 1e6 << "ms";
            FrameProcessResult payload;
            payload.session = std::move(session);
            payload.result = result;
            payload.frameSize = frameSize;
            return payload;
        });
    m_frameWatcher.setFuture(future);
}

void ScrollCapture::onFrameProcessed()
{
    if (!m_frameWatcher.future().isValid())
        return;

    const bool timing = !qEnvironmentVariableIsEmpty("LUMESHOT_SCROLL_TIMING");
    QElapsedTimer resultTimer;
    if (timing)
        resultTimer.start();

    FrameProcessResult payload = m_frameWatcher.result();
    m_session = std::move(payload.session);
    m_busy = false;
    if (timing)
        qInfo().noquote() << "[scroll-timing] result-copy" << resultTimer.nsecsElapsed() / 1e6
                          << "ms";

    if (m_pendingCancel) {
        m_pendingCancel = false;
        cancelNow();
        return;
    }
    if (!m_running)
        return;

    const ScrollSession::Result& result = payload.result;
    if (!m_debugDir.isEmpty()) {
        const QString line =
            QStringLiteral("frame=%1 outcome=%2 overlap=%3 misses=%4 size=%5x%6 total=%7")
                .arg(m_debugIndex)
                .arg(QLatin1String(outcomeName(result.outcome)))
                .arg(result.overlap)
                .arg(m_session.consecutiveMisses())
                .arg(payload.frameSize.width())
                .arg(payload.frameSize.height())
                .arg(m_session.totalHeight());
        writeDebugLine(line);
        qInfo().noquote() << "scroll" << line;
    }
    if (result.outcome == ScrollSession::Outcome::Appended) {
        QElapsedTimer thumbnailTimer;
        if (timing)
            thumbnailTimer.start();
        appendThumbnail(result.piece);
        if (timing)
            qInfo().noquote() << "[scroll-timing] thumbnail"
                              << thumbnailTimer.nsecsElapsed() / 1e6 << "ms";
        emit previewChanged(m_thumbnailBuffer, m_thumbnailRows,
                            qRound(m_session.totalHeight() / m_session.devicePixelRatio()));
    }

    if (timing)
        qInfo().noquote() << "[scroll-timing] callback" << resultTimer.nsecsElapsed() / 1e6
                          << "ms";
    if (m_pendingFinish) {
        m_pendingFinish = false;
        startComposition();
        return;
    }
    scheduleNext();
}

void ScrollCapture::startComposition()
{
    m_timer->stop();
    if (m_session.isEmpty()) {
        m_running = false;
        closeDebugDump(QImage(), QStringLiteral("empty"));
        resetState();
        emit canceled();
        return;
    }

    m_composing = true;
    ScrollSession session = m_session;
    const QFuture<QImage> future = QtConcurrent::run([session]() mutable {
        return session.compose();
    });
    m_composeWatcher.setFuture(future);
}

void ScrollCapture::onCompositionDone()
{
    if (!m_composeWatcher.future().isValid())
        return;

    const QImage result = m_composeWatcher.result();
    const bool wasCanceled = m_pendingCancel;
    m_composing = false;
    m_running = false;
    m_pendingCancel = false;

    if (wasCanceled) {
        closeDebugDump(QImage(), QStringLiteral("canceled"));
        resetState();
        emit canceled();
        return;
    }

    closeDebugDump(result, QStringLiteral("finished"));
    resetState();
    emit finished(result);
}

// 缩略图写入带容量的缓冲，追加时只画新增片段，不重建已累计部分
void ScrollCapture::appendThumbnail(const QImage& piece)
{
    if (piece.isNull() || piece.width() <= 0 || piece.height() <= 0)
        return;

    const int width = kPreviewWidth;
    const int height = qMax(1, qRound(qreal(piece.height()) * width / piece.width()));
    const int needed = m_thumbnailRows + height;

    if (m_thumbnailBuffer.width() != width || m_thumbnailBuffer.height() < needed) {
        const int capacity = qMax(needed, qMax(1, m_thumbnailRows * 2));
        QImage grown(width, capacity, QImage::Format_RGB32);
        grown.fill(Qt::black);
        if (!m_thumbnailBuffer.isNull() && m_thumbnailRows > 0) {
            QPainter painter(&grown);
            painter.drawImage(0, 0, m_thumbnailBuffer, 0, 0, width, m_thumbnailRows);
            painter.end();
        }
        m_thumbnailBuffer = grown;
    }

    const QImage scaled =
        piece.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&m_thumbnailBuffer);
    painter.drawImage(0, m_thumbnailRows, scaled);
    painter.end();
    m_thumbnailRows = needed;
}

// 开启方式：LUMESHOT_SCROLL_DEBUG=1（导出到临时目录）或 LUMESHOT_SCROLL_DEBUG=/某个目录。
// 每次会话单独建一个带时间戳的子目录，避免覆盖上一次的记录。
void ScrollCapture::openDebugDump()
{
    if (m_debugLog) {
        m_debugLog->close();
        delete m_debugLog;
        m_debugLog = nullptr;
    }
    m_debugDir.clear();

    const QString value = qEnvironmentVariable("LUMESHOT_SCROLL_DEBUG");
    if (value.isEmpty())
        return;

    const QString base = value == QLatin1String("1")
        ? QDir::tempPath() + QStringLiteral("/lumeshot-scroll")
        : value;

    const QString stamp =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-hhmmss"));
    QString dir = base + QLatin1Char('/') + stamp;
    for (int suffix = 2; QDir(dir).exists(); ++suffix) {
        dir = base + QLatin1Char('/') + stamp + QLatin1Char('-') + QString::number(suffix);
    }

    if (!QDir().mkpath(dir + QStringLiteral("/frames")))
        return;

    m_debugLog = new QFile(dir + QStringLiteral("/scroll.log"), this);
    if (!m_debugLog->open(QIODevice::WriteOnly | QIODevice::Text)) {
        delete m_debugLog;
        m_debugLog = nullptr;
        return;
    }

    m_debugDir = dir;
    qInfo().noquote() << "scroll debug dump:" << m_debugDir;
}

void ScrollCapture::dumpFrame(const QImage& frame)
{
    ++m_debugIndex;
    const QString name =
        QStringLiteral("frame_%1.png").arg(m_debugIndex, 4, 10, QLatin1Char('0'));
    frame.save(m_debugDir + QStringLiteral("/frames/") + name, "PNG");
}

void ScrollCapture::writeDebugLine(const QString& line)
{
    if (!m_debugLog)
        return;

    m_debugLog->write(line.toUtf8());
    m_debugLog->write("\n");
    m_debugLog->flush();
}

void ScrollCapture::closeDebugDump(const QImage& result, const QString& status)
{
    if (m_debugDir.isEmpty())
        return;

    if (!result.isNull())
        result.save(m_debugDir + QStringLiteral("/result.png"), "PNG");

    writeDebugLine(QStringLiteral("status=%1 frames=%2 total=%3")
                       .arg(status)
                       .arg(m_debugIndex)
                       .arg(m_session.totalHeight()));

    if (m_debugLog) {
        m_debugLog->close();
        delete m_debugLog;
        m_debugLog = nullptr;
    }
    m_debugDir.clear();
}
