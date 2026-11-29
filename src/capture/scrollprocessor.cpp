#include "capture/scrollprocessor.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QPainter>

namespace {
constexpr int kPreviewWidth = 140; // 侧边栏预览缩略图的宽度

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

ScrollProcessor::ScrollProcessor(QObject* parent)
    : QObject(parent)
{
}

ScrollProcessor::~ScrollProcessor()
{
    closeDebugFiles();
}

void ScrollProcessor::begin()
{
    resetInternal();
    openDebugDump();
}

void ScrollProcessor::processFrame(QImage frame)
{
    if (frame.isNull())
        return;

    const bool timing = !qEnvironmentVariableIsEmpty("LUMESHOT_SCROLL_TIMING");
    QElapsedTimer workerTimer;
    if (timing)
        workerTimer.start();

    if (!m_debugDir.isEmpty())
        dumpFrame(frame);

    const ScrollSession::Result result = m_session.addFrame(frame);
    if (timing)
        qInfo().noquote() << "[scroll-timing] process" << workerTimer.nsecsElapsed() / 1e6
                          << "ms";

    if (!m_debugDir.isEmpty()) {
        const QString line =
            QStringLiteral("frame=%1 outcome=%2 overlap=%3 misses=%4 size=%5x%6 total=%7")
                .arg(m_debugIndex)
                .arg(QLatin1String(outcomeName(result.outcome)))
                .arg(result.overlap)
                .arg(m_session.consecutiveMisses())
                .arg(frame.width())
                .arg(frame.height())
                .arg(m_session.totalHeight());
        writeDebugLine(line);
        qInfo().noquote() << "scroll" << line;
    }

    if (result.outcome == ScrollSession::Outcome::Appended)
        appendThumbnail(result.piece);

    emit frameProcessed(int(result.outcome), result.overlap, m_session.consecutiveMisses(),
                        frame.size(), result.piece, m_thumbnailBuffer, m_thumbnailRows,
                        qRound(m_session.totalHeight() / m_session.devicePixelRatio()));
}

void ScrollProcessor::compose()
{
    QImage result;
    if (!m_session.isEmpty())
        result = m_session.compose();

    closeDebugDump(result, result.isNull() ? QStringLiteral("empty") : QStringLiteral("finished"));
    emit compositionDone(result);
}

void ScrollProcessor::cancel()
{
    closeDebugDump(QImage(), QStringLiteral("canceled"));
    resetInternal();
}

void ScrollProcessor::resetInternal()
{
    m_session.reset();
    m_thumbnailBuffer = QImage();
    m_thumbnailRows = 0;
    closeDebugFiles();
}

// 缩略图写入带容量的缓冲，追加时只画新增片段，不重建已累计部分
void ScrollProcessor::appendThumbnail(const QImage& piece)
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
void ScrollProcessor::openDebugDump()
{
    closeDebugFiles();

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

    m_debugLog = new QFile(dir + QStringLiteral("/scroll.log"));
    if (!m_debugLog->open(QIODevice::WriteOnly | QIODevice::Text)) {
        delete m_debugLog;
        m_debugLog = nullptr;
        return;
    }

    m_debugDir = dir;
    qInfo().noquote() << "scroll debug dump:" << m_debugDir;
}

void ScrollProcessor::dumpFrame(const QImage& frame)
{
    ++m_debugIndex;
    const QString name =
        QStringLiteral("frame_%1.png").arg(m_debugIndex, 4, 10, QLatin1Char('0'));
    frame.save(m_debugDir + QStringLiteral("/frames/") + name, "PNG");
}

void ScrollProcessor::writeDebugLine(const QString& line)
{
    if (!m_debugLog)
        return;

    m_debugLog->write(line.toUtf8());
    m_debugLog->write("\n");
    m_debugLog->flush();
}

void ScrollProcessor::closeDebugDump(const QImage& result, const QString& status)
{
    if (m_debugDir.isEmpty())
        return;

    if (!result.isNull())
        result.save(m_debugDir + QStringLiteral("/result.png"), "PNG");

    writeDebugLine(QStringLiteral("status=%1 frames=%2 total=%3")
                       .arg(status)
                       .arg(m_debugIndex)
                       .arg(m_session.totalHeight()));
    closeDebugFiles();
}

void ScrollProcessor::closeDebugFiles()
{
    if (m_debugLog) {
        m_debugLog->close();
        delete m_debugLog;
        m_debugLog = nullptr;
    }
    m_debugDir.clear();
}
