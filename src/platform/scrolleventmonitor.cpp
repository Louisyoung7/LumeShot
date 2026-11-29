#include "platform/scrolleventmonitor.h"

#include <QDateTime>
#include <QSocketNotifier>

#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>

#include <vector>

namespace {
constexpr int kButtonWheelUp = 4;
constexpr int kButtonWheelDown = 5;
// 同一次滚轮动作可能上报多个原始事件，合并后再通知抓帧
constexpr qint64 kMinScrollIntervalMs = 40;
} // namespace

ScrollEventMonitor::ScrollEventMonitor(QObject* parent)
    : QObject(parent)
{
}

ScrollEventMonitor::~ScrollEventMonitor()
{
    stop();
}

bool ScrollEventMonitor::start()
{
    if (m_display)
        return true;

    m_display = XOpenDisplay(nullptr);
    if (!m_display)
        return false;

    int eventBase = 0;
    int errorBase = 0;
    if (!XQueryExtension(m_display, "XInputExtension", &m_xiOpcode, &eventBase, &errorBase)) {
        stop();
        return false;
    }

    int major = 2;
    int minor = 0;
    if (XIQueryVersion(m_display, &major, &minor) != Success || major < 2) {
        stop();
        return false;
    }

    XIEventMask mask;
    mask.deviceid = XIAllDevices;
    mask.mask_len = XIMaskLen(XI_RawButtonPress);
    std::vector<unsigned char> maskData(mask.mask_len, 0);
    mask.mask = maskData.data();
    XISetMask(mask.mask, XI_RawButtonPress);

    if (XISelectEvents(m_display, DefaultRootWindow(m_display), &mask, 1) != Success) {
        stop();
        return false;
    }
    XSync(m_display, False);

    m_notifier = new QSocketNotifier(ConnectionNumber(m_display), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &ScrollEventMonitor::pumpEvents);
    return true;
}

void ScrollEventMonitor::stop()
{
    if (m_notifier) {
        m_notifier->setEnabled(false);
        delete m_notifier;
        m_notifier = nullptr;
    }
    if (m_display) {
        XCloseDisplay(m_display);
        m_display = nullptr;
    }
    m_xiOpcode = -1;
    m_lastScrollMs = 0;
}

void ScrollEventMonitor::pumpEvents()
{
    if (!m_display || m_pumping)
        return;

    m_pumping = true;
    while (XEventsQueued(m_display, QueuedAfterReading) > 0) {
        XEvent event;
        XNextEvent(m_display, &event);

        if (event.type != GenericEvent || event.xcookie.extension != m_xiOpcode
            || event.xcookie.evtype != XI_RawButtonPress) {
            continue;
        }
        if (!XGetEventData(m_display, &event.xcookie))
            continue;

        const auto* raw = static_cast<const XIRawEvent*>(event.xcookie.data);
        const bool isScroll = raw->detail == kButtonWheelUp || raw->detail == kButtonWheelDown;
        XFreeEventData(m_display, &event.xcookie);
        if (!isScroll)
            continue;

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastScrollMs < kMinScrollIntervalMs)
            continue;
        m_lastScrollMs = now;
        emit scrolled();
    }
    m_pumping = false;
}
