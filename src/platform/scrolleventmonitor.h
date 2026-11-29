// 模块 platform：全局滚动事件监听——把 XInput2 滚轮事件转成 Qt 信号。
#pragma once

#include <QObject>

struct _XDisplay;
class QSocketNotifier;

// 监听 XI2 RawButtonPress 的 4/5 号按键（滚轮上下），用于长截图事件驱动抓帧。
// XInput2 不可用时 start() 返回 false，调用方应继续使用定时兜底。
class ScrollEventMonitor : public QObject {
    Q_OBJECT

public:
    explicit ScrollEventMonitor(QObject* parent = nullptr);
    ~ScrollEventMonitor() override;

    bool start();
    void stop();

signals:
    void scrolled();

private:
    void pumpEvents();

    _XDisplay* m_display = nullptr;
    QSocketNotifier* m_notifier = nullptr;
    int m_xiOpcode = -1;
    qint64 m_lastScrollMs = 0;
    bool m_pumping = false;
};
