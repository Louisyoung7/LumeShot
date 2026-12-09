#include "ui/tray/traycontroller.h"

#include "ui/common/theme.h"

#include <QAction>
#include <QCoreApplication>
#include <QDebug>
#include <QFrame>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace {
// 托盘就绪的轮询间隔，以及等待多久仍无托盘才显示回退窗口
constexpr int kTrayPollIntervalMs = 1000;
constexpr int kFallbackGraceMs = 4000;
QIcon createTrayIcon()
{
    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(theme::accent(), 5));
    painter.drawRoundedRect(QRectF(10, 18, 44, 36), 6, 6);
    painter.drawEllipse(QRectF(25, 24, 14, 14));
    painter.drawLine(QPointF(24, 12), QPointF(40, 12));
    return QIcon(pixmap);
}
} // namespace

TrayController::TrayController(QObject* parent)
    : QObject(parent)
{
}

bool TrayController::start()
{
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        createTray();
        return true;
    }

    // 开机自启时桌面托盘可能比本程序更晚就绪，先轮询等待；
    // 超过宽限期仍不可用才显示回退窗口，避免每次开机都弹出独立入口窗口
    qInfo() << "System tray not available yet; waiting for it to appear";
    m_trayWatchTimer = new QTimer(this);
    m_trayWatchTimer->setInterval(kTrayPollIntervalMs);
    connect(m_trayWatchTimer, &QTimer::timeout, this, &TrayController::watchTray);
    m_trayWatchTimer->start();
    return false;
}

void TrayController::watchTray()
{
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        m_trayWatchTimer->stop();
        qInfo() << "System tray became available";
        createTray();
        dismissFallbackWindow();
        return;
    }

    m_trayWaitElapsedMs += kTrayPollIntervalMs;
    if (!m_fallbackWindow && m_trayWaitElapsedMs >= kFallbackGraceMs)
        showFallbackWindow();
}

void TrayController::createTray()
{
    m_tray = new QSystemTrayIcon(createTrayIcon(), this);
    m_tray->setToolTip(QStringLiteral("LumeShot 截屏工具"));

    auto* menu = new QMenu();
    m_regionAction = menu->addAction(QString());
    m_longCaptureSeparator = menu->addSeparator();
    m_longCaptureFinishAction = menu->addAction(QStringLiteral("完成长截图"));
    m_longCaptureCancelAction = menu->addAction(QStringLiteral("取消长截图"));
    menu->addSeparator();
    QAction* fullScreenAction = menu->addAction(QStringLiteral("全屏截图"));
    QAction* windowAction = menu->addAction(QStringLiteral("当前窗口截图"));
    menu->addSeparator();
    QAction* folderAction = menu->addAction(QStringLiteral("打开截图目录"));
    QAction* settingsAction = menu->addAction(QStringLiteral("设置…"));
    menu->addSeparator();
    QAction* quitAction = menu->addAction(QStringLiteral("退出"));

    connect(m_regionAction, &QAction::triggered, this, &TrayController::regionRequested);
    connect(m_longCaptureFinishAction, &QAction::triggered, this,
            &TrayController::longCaptureFinishRequested);
    connect(m_longCaptureCancelAction, &QAction::triggered, this,
            &TrayController::longCaptureCancelRequested);
    connect(fullScreenAction, &QAction::triggered, this, &TrayController::fullScreenRequested);
    connect(windowAction, &QAction::triggered, this, &TrayController::activeWindowRequested);
    connect(folderAction, &QAction::triggered, this, &TrayController::openFolderRequested);
    connect(settingsAction, &QAction::triggered, this, &TrayController::settingsRequested);
    connect(quitAction, &QAction::triggered, qApp, &QCoreApplication::quit);

    m_tray->setContextMenu(menu);
    m_tray->show();
    applyRegionLabel();
    setLongCaptureActive(m_longCaptureActive);
}

void TrayController::updateRegionLabel(const QKeySequence& hotkey)
{
    m_hotkey = hotkey;
    applyRegionLabel();
}

void TrayController::applyRegionLabel()
{
    if (!m_regionAction || m_hotkey.isEmpty())
        return;
    m_regionAction->setText(QStringLiteral("区域截图（%1）")
                                .arg(m_hotkey.toString(QKeySequence::NativeText)));
}

void TrayController::setLongCaptureActive(bool active)
{
    m_longCaptureActive = active;
    if (!m_longCaptureFinishAction)
        return;

    m_longCaptureSeparator->setVisible(active);
    m_longCaptureFinishAction->setVisible(active);
    m_longCaptureCancelAction->setVisible(active);
}

void TrayController::notify(const QString& title, const QString& message) const
{
    if (m_tray && m_tray->isVisible())
        m_tray->showMessage(title, message, QSystemTrayIcon::Information, 3000);
    else
        qInfo("%s: %s", qUtf8Printable(title), qUtf8Printable(message));
}

void TrayController::showFallbackWindow()
{
    m_fallbackWindow = new QWidget;
    m_fallbackWindow->setObjectName(QStringLiteral("fallbackWindow"));
    m_fallbackWindow->setWindowTitle(QStringLiteral("LumeShot"));
    m_fallbackWindow->setAttribute(Qt::WA_DeleteOnClose);
    m_fallbackWindow->setMinimumWidth(420);

    auto* title = new QLabel(QStringLiteral("LumeShot"), m_fallbackWindow);
    title->setObjectName(QStringLiteral("appTitle"));
    auto* subtitle = new QLabel(
        QStringLiteral("当前桌面没有可用的系统托盘，可以直接从这里截图。"), m_fallbackWindow);
    subtitle->setObjectName(QStringLiteral("appSubtitle"));
    subtitle->setWordWrap(true);

    auto* card = new QFrame(m_fallbackWindow);
    card->setObjectName(QStringLiteral("card"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(14, 14, 14, 14);
    cardLayout->setSpacing(10);

    auto* regionButton = new QPushButton(QStringLiteral("区域截图"), card);
    regionButton->setProperty("role", "primary");
    auto* fullScreenButton = new QPushButton(QStringLiteral("全屏截图"), card);
    fullScreenButton->setProperty("role", "ghost");
    auto* windowButton = new QPushButton(QStringLiteral("当前窗口截图"), card);
    windowButton->setProperty("role", "ghost");
    auto* settingsButton = new QPushButton(QStringLiteral("设置…"), card);
    settingsButton->setProperty("role", "ghost");
    cardLayout->addWidget(regionButton);
    cardLayout->addWidget(fullScreenButton);
    cardLayout->addWidget(windowButton);
    cardLayout->addWidget(settingsButton);

    auto* hint = new QLabel(QStringLiteral("快捷键与保存方式可在“设置…”中修改。"),
                            m_fallbackWindow);
    hint->setObjectName(QStringLiteral("hint"));
    hint->setWordWrap(true);

    auto* layout = new QVBoxLayout(m_fallbackWindow);
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(12);
    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addSpacing(2);
    layout->addWidget(card);
    layout->addWidget(hint);

    connect(regionButton, &QPushButton::clicked, this, &TrayController::regionRequested);
    connect(fullScreenButton, &QPushButton::clicked, this, &TrayController::fullScreenRequested);
    connect(windowButton, &QPushButton::clicked, this, &TrayController::activeWindowRequested);
    connect(settingsButton, &QPushButton::clicked, this, &TrayController::settingsRequested);
    m_fallbackQuitConnection =
        connect(m_fallbackWindow, &QObject::destroyed, qApp, &QCoreApplication::quit);

    m_fallbackWindow->adjustSize();
    m_fallbackWindow->show();
}

void TrayController::dismissFallbackWindow()
{
    if (!m_fallbackWindow)
        return;

    // 回退窗口关闭即退出程序；切换到托盘时只断开该连接并隐藏窗口
    QObject::disconnect(m_fallbackQuitConnection);
    m_fallbackWindow->hide();
}
