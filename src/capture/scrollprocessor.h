// 模块 capture：长截图后台处理器——在 worker 线程持有会话、缩略图和调试导出。
#pragma once

#include "capture/scrollsession.h"

#include <QImage>
#include <QObject>
#include <QSize>

class QFile;

class ScrollProcessor : public QObject {
    Q_OBJECT

public:
    explicit ScrollProcessor(QObject* parent = nullptr);
    ~ScrollProcessor() override;

public slots:
    // 开始一轮会话：清空状态并按环境变量开启调试导出
    void begin();
    // 处理一帧：重叠判定、缩略图追加、调试记录
    void processFrame(QImage frame);
    // 合成最终结果并关闭调试导出
    void compose();
    // 取消：关闭调试导出并清空状态
    void cancel();

signals:
    void frameProcessed(int outcome, int overlap, int misses, QSize frameSize, QImage piece,
                        QImage thumbnail, int thumbnailRows, int logicalHeight);
    void compositionDone(QImage image);

private:
    void resetInternal();
    void appendThumbnail(const QImage& piece);

    void openDebugDump();
    void dumpFrame(const QImage& frame);
    void writeDebugLine(const QString& line);
    void closeDebugDump(const QImage& result, const QString& status);
    void closeDebugFiles();

    ScrollSession m_session;
    QImage m_thumbnailBuffer;
    int m_thumbnailRows = 0;

    QString m_debugDir;
    QFile* m_debugLog = nullptr;
    int m_debugIndex = 0;
};
