// 模块 capture：长截图——事件驱动抓帧，后台 worker 负责判定与拼接。
#pragma once

#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>
#include <QThread>

#include <memory>

class FrameSource;
class QTimer;
class ScrollProcessor;

// GUI 线程控制器：抓屏、事件触发、生命周期；耗重逻辑交给 ScrollProcessor。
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

    // 内部：把抓到的帧和生命周期命令投递给 worker
    void sessionBegin();
    void frameReady(QImage frame);
    void composeRequested();
    void sessionCancel();

public slots:
    // 滚动事件触发的抓帧请求；定时器仅作为无事件时的兜底
    void requestCapture();

private slots:
    void captureFrame();
    void onFrameProcessed(int outcome, int overlap, int misses, QSize frameSize, QImage piece,
                          QImage thumbnail, int thumbnailRows, int logicalHeight);
    void onCompositionDone(QImage image);

private:
    void scheduleNext();
    void resetState();
    void cancelNow();

    QTimer* m_timer = nullptr;
    QRect m_region;
    bool m_running = false;
    bool m_busy = false;          // 当前帧正在后台处理
    bool m_composing = false;     // 最终长图正在后台合成
    bool m_pendingFinish = false; // 等待当前帧处理完后合成
    bool m_pendingCancel = false; // 等待后台任务结束后取消

    std::unique_ptr<FrameSource> m_frameSource;
    QThread m_workerThread;
    ScrollProcessor* m_processor = nullptr;
};
