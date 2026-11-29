// 模块 capture：长截图——定时抓取固定区域，交给 ScrollSession 做重叠判定与拼接。
#pragma once

#include "capture/scrollsession.h"

#include <QFutureWatcher>
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>

class QFile;
class QTimer;

// 一帧在后台线程处理完的结果；session 回传后由 GUI 线程接管
struct FrameProcessResult {
    ScrollSession session;
    ScrollSession::Result result;
    QSize frameSize;
};

class ScrollCapture : public QObject {
    Q_OBJECT

public:
    explicit ScrollCapture(QObject* parent = nullptr);
    ~ScrollCapture() override;

    // 首帧延迟，等框选遮罩和边框窗口消失，避免把边框截进第一帧
    static constexpr int kFirstDelayMs = 160;

    void start(const QRect& region, int firstDelayMs = kFirstDelayMs);
    void finish(); // 停止抓取并输出拼接结果
    void cancel();

    bool isRunning() const { return m_running; }

signals:
    // 追加新内容后发出：缩略图缓冲、缓冲中有效行数、已截取的逻辑高度
    void previewChanged(const QImage& thumbnail, int thumbnailRows, int logicalHeight);
    void finished(const QImage& image);
    void canceled();

private slots:
    void captureFrame();
    void onFrameProcessed();
    void onCompositionDone();

private:
    void scheduleNext();
    void appendThumbnail(const QImage& piece);
    void startComposition();
    void resetState();
    void cancelNow();

    // 调试导出：设置 LUMESHOT_SCROLL_DEBUG 后，把每帧画面和判定结果写入磁盘，
    // 便于用 lumeshot-replay 离线复现，不需要反复手动滚动页面。
    void openDebugDump();
    void dumpFrame(const QImage& frame);
    void writeDebugLine(const QString& line);
    void closeDebugDump(const QImage& result, const QString& status);

    QTimer* m_timer = nullptr;
    QRect m_region;
    ScrollSession m_session;
    QImage m_thumbnailBuffer; // 增量追加的缩略图缓冲，宽度固定
    int m_thumbnailRows = 0;  // 缓冲中已经使用的行数
    bool m_running = false;
    bool m_busy = false;          // 当前帧正在后台处理
    bool m_composing = false;     // 最终长图正在后台合成
    bool m_pendingFinish = false; // 等待当前帧处理完后合成
    bool m_pendingCancel = false; // 等待后台任务结束后取消

    QFutureWatcher<FrameProcessResult> m_frameWatcher;
    QFutureWatcher<QImage> m_composeWatcher;

    QString m_debugDir;    // 为空表示没有开启导出
    QFile* m_debugLog = nullptr;
    int m_debugIndex = 0;  // 已导出的帧序号
};
