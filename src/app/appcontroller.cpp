#include "app/appcontroller.h"

#include "app/longcapturesession.h"
#include "capture/screencapture.h"
#include "output/screenshotoutput.h"
#include "platform/autostart.h"
#include "platform/globalhotkey.h"
#include "ui/editor/annotationeditor.h"
#include "ui/pin/pinwindow.h"
#include "ui/selection/selectionoverlay.h"
#include "ui/settings/settingsdialog.h"
#include "ui/tray/traycontroller.h"
#include "update/updatechecker.h"
#include "update/updateinstaller.h"

#include <QCursor>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QImage>
#include <QMessageBox>
#include <QPixmap>
#include <QScreen>
#include <QTimer>
#include <QUrl>

AppController::AppController(QObject* parent)
    : QObject(parent)
{
}

bool AppController::start()
{
    m_settings = AppSettings::load();

    m_output = new ScreenshotOutput(this);
    m_output->setSettings(m_settings);
    connect(m_output, &ScreenshotOutput::messageReady, this, &AppController::notify);

    m_longCapture = new LongCaptureSession(this);
    connect(m_longCapture, &LongCaptureSession::finished, this,
            [this](const QImage& image, const QRect&) {
                m_output->deliver(QPixmap::fromImage(image), QStringLiteral("长截图"));
            });
    connect(m_longCapture, &LongCaptureSession::saveRequested, this,
            [this](const QImage& image) {
                saveToDirectory(QPixmap::fromImage(image), QStringLiteral("长截图"));
            });

    m_tray = new TrayController(this);
    connect(m_tray, &TrayController::regionRequested, this, &AppController::captureRegion);    connect(m_tray, &TrayController::fullScreenRequested, this, &AppController::captureFullScreen);
    connect(m_tray, &TrayController::activeWindowRequested, this,
            &AppController::captureActiveWindow);
    connect(m_tray, &TrayController::openFolderRequested, this, [this] {
        const QString directory = m_settings.effectiveSaveDirectory();
        QDir().mkpath(directory);
        QDesktopServices::openUrl(QUrl::fromLocalFile(directory));
    });
    connect(m_tray, &TrayController::settingsRequested, this, &AppController::openSettings);

    // 侧边栏被移出屏幕、键盘焦点丢失时，仍可从托盘菜单结束长截图
    connect(m_tray, &TrayController::longCaptureFinishRequested, m_longCapture,
            &LongCaptureSession::finish);
    connect(m_tray, &TrayController::longCaptureCancelRequested, m_longCapture,
            &LongCaptureSession::cancel);
    connect(m_longCapture, &LongCaptureSession::captureEnded, this,
            [this] { m_tray->setLongCaptureActive(false); });

    const bool trayAvailable = m_tray->start();
    updateHotkeyLabel();

    m_hotkey = new GlobalHotKey(this);
    connect(m_hotkey, &GlobalHotKey::activated, this, &AppController::captureRegion);
    const QString hotkeyText = m_settings.hotkey.toString(QKeySequence::NativeText);
    const bool hotkeyReady = m_hotkey->grab(m_settings.hotkey);

    qInfo("LumeShot started: tray=%d hotkey=%d", int(trayAvailable), int(hotkeyReady));

    if (!trayAvailable && !hotkeyReady) {
        qWarning() << "No tray and no global hotkey; cannot start.";
        return false;
    }

    QTimer::singleShot(500, this, [this, hotkeyReady, hotkeyText] {
        notify(QStringLiteral("LumeShot 已启动"),
               hotkeyReady
                   ? QStringLiteral("按 %1 开始区域截图").arg(hotkeyText)
                   : QStringLiteral("全局热键注册失败，可在“设置…”里更换快捷键"));
    });
    return true;
}

void AppController::captureRegion()
{
    if (busy())
        return;

    const QPixmap desktop = ScreenCapture::grabDesktop();
    if (desktop.isNull()) {
        qWarning() << "Cannot read screen content for screenshot";
        notify(QStringLiteral("截图失败"), QStringLiteral("无法读取屏幕内容"));
        return;
    }

    m_capturing = true;
    m_overlay = new SelectionOverlay(desktop, ScreenCapture::virtualGeometry());
    connect(m_overlay, &SelectionOverlay::regionSelected, this, [this](const QPixmap& capture) {
        m_output->deliver(capture, QStringLiteral("区域截图"));
    });
    connect(m_overlay, &SelectionOverlay::annotationRequested, this,
            [this](const QPixmap& capture) {
                openAnnotationEditor(capture, QStringLiteral("区域截图"));
            });
    connect(m_overlay, &SelectionOverlay::pinRequested, this,
            [this](const QPixmap& capture, const QPoint& position) {
                auto* pin = new PinWindow(capture);
                pin->move(position);
                pin->show();
                pin->raise();
            });
    connect(m_overlay, &SelectionOverlay::longCaptureRequested, this,
            &AppController::startLongCapture);
    connect(m_overlay, &SelectionOverlay::saveRequested, this,
            [this](const QPixmap& capture) {
                saveToDirectory(capture, QStringLiteral("区域截图"));
            });
    // 遮罩真正销毁后才释放忙碌状态，避免关闭过程中热键重入
    connect(m_overlay, &QObject::destroyed, this, [this] {
        m_capturing = false;
        m_overlay = nullptr;
    });
    m_overlay->show();
}

void AppController::openAnnotationEditor(const QPixmap& capture, const QString& title)
{
    if (capture.isNull())
        return;

    QScreen* screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    const QRect available = screen ? screen->availableGeometry()
                                   : ScreenCapture::virtualGeometry();

    auto* editor = new AnnotationEditor(capture, available);
    QRect geometry(QPoint(0, 0), editor->size());
    geometry.moveCenter(available.center());
    geometry.setLeft(qBound(available.left(), geometry.left(),
                            qMax(available.left(), available.right() - geometry.width() + 1)));
    geometry.setTop(qBound(available.top(), geometry.top(),
                           qMax(available.top(), available.bottom() - geometry.height() + 1)));
    editor->move(geometry.topLeft());

    connect(editor, &AnnotationEditor::accepted, this,
            [this, title](const QPixmap& result) { m_output->deliver(result, title); });
    connect(editor, &AnnotationEditor::saveRequested, this,
            [this, title](const QPixmap& result) { saveToDirectory(result, title); });
    connect(editor, &AnnotationEditor::pinRequested, this,
            [editor](const QPixmap& result) {
                auto* pin = new PinWindow(result);
                const QPoint position = editor->frameGeometry().topLeft();
                pin->move(position);
                pin->show();
                pin->raise();
            });

    editor->show();
    editor->raise();
}

void AppController::captureFullScreen()
{
    if (busy())
        return;

    const QPixmap desktop = ScreenCapture::grabDesktop();
    if (desktop.isNull()) {
        qWarning() << "Cannot read screen content for screenshot";
        notify(QStringLiteral("截图失败"), QStringLiteral("无法读取屏幕内容"));
        return;
    }
    m_output->deliver(desktop, QStringLiteral("全屏截图"));
}

void AppController::captureActiveWindow()
{
    if (busy())
        return;

    QRect windowRect;
    if (!ScreenCapture::activeWindowRect(&windowRect)) {
        qWarning() << "Cannot find active window for screenshot";
        notify(QStringLiteral("窗口截图失败"), QStringLiteral("未找到活动窗口"));
        return;
    }

    const QPixmap desktop = ScreenCapture::grabDesktop();
    const QPixmap capture = ScreenCapture::crop(desktop, windowRect);
    if (capture.isNull()) {
        qWarning() << "Cannot crop active window from screen capture";
        notify(QStringLiteral("窗口截图失败"), QStringLiteral("无法读取窗口内容"));
        return;
    }
    m_output->deliver(capture, QStringLiteral("窗口截图"));
}

void AppController::saveToDirectory(const QPixmap& capture, const QString& title)
{
    if (m_saving)
        return;
    m_saving = true;

    // 延迟一轮事件循环，等调用方的置顶窗口关闭后再弹模态对话框，避免被遮挡
    QTimer::singleShot(0, this, [this, capture, title] {
        const QString directory = QFileDialog::getExistingDirectory(
            m_tray->dialogParent(), QStringLiteral("选择图片保存位置"),
            m_settings.effectiveSaveDirectory());

        if (!directory.isEmpty())
            m_output->deliver(capture, title, directory);

        m_saving = false;
    });
}

void AppController::startLongCapture(const QRect& region)
{
    if (!m_longCapture || m_longCapture->isActive())
        return;
    m_longCapture->start(region);
    m_tray->setLongCaptureActive(true);
}

void AppController::openSettings()
{
    // 先释放全局热键，否则在输入框里按下旧快捷键会被自己的 grab 拦截，录不进新值
    m_hotkey->suspend();

    // 以实际的自启文件为准，避免配置与实际状态不一致
    m_settings.autostart = Autostart::isEnabled();

    SettingsDialog dialog(m_settings, m_tray->dialogParent());

    // 检查更新的网络请求归 app 层，界面只负责触发和展示结果
    auto* updateChecker = new UpdateChecker(&dialog);
    connect(&dialog, &SettingsDialog::checkUpdateRequested, updateChecker,
            &UpdateChecker::check);
    connect(updateChecker, &UpdateChecker::updateAvailable, &dialog,
            &SettingsDialog::showUpdateAvailable);
    connect(updateChecker, &UpdateChecker::upToDate, &dialog,
            &SettingsDialog::showUpToDate);
    connect(updateChecker, &UpdateChecker::failed, &dialog,
            &SettingsDialog::showUpdateFailed);

    // 下载与安装同样放在 app 层，安装时由 pkexec 弹出系统授权窗口
    auto* updateInstaller = new UpdateInstaller(&dialog);
    connect(&dialog, &SettingsDialog::installUpdateRequested, updateInstaller,
            &UpdateInstaller::installFromUrl);
    connect(&dialog, &SettingsDialog::updateDownloadCanceled, updateInstaller,
            &UpdateInstaller::cancel);
    connect(updateInstaller, &UpdateInstaller::downloadProgress, &dialog,
            &SettingsDialog::showDownloadProgress);
    connect(updateInstaller, &UpdateInstaller::installing, &dialog,
            &SettingsDialog::showInstalling);
    connect(updateInstaller, &UpdateInstaller::finished, &dialog,
            &SettingsDialog::showInstallResult);
    connect(updateInstaller, &UpdateInstaller::failed, &dialog,
            &SettingsDialog::showInstallFailed);

    // 录制时立即试注册，冲突就地提示，不必等到关闭对话框
    dialog.setHotkeyValidator([this](const QKeySequence& sequence) -> QString {
        if (!GlobalHotKey::isSupported(sequence))
            return QStringLiteral("该按键组合暂不支持。\n"
                                  "请使用字母、数字、F1-F24、方向键、编辑键或常用标点，"
                                  "并包含 Ctrl、Alt 或 Super。");
        if (sequence == m_settings.hotkey)
            return QString();
        if (!m_hotkey->probe(sequence)) {
            return QStringLiteral("%1 已被其他程序或系统占用，请换一个组合。")
                .arg(sequence.toString(QKeySequence::NativeText));
        }
        return QString();
    });

    if (dialog.exec() != QDialog::Accepted) {
        // 对话框打开期间组合键可能被其他程序抢占，失败要明确告知，避免静默失去全局热键
        if (!m_hotkey->resume()) {
            qWarning() << "Cannot re-register global hotkey:"
                       << m_settings.hotkey.toString(QKeySequence::NativeText);
            notify(QStringLiteral("全局快捷键失效"),
                   QStringLiteral("%1 无法重新注册，可能已被其他程序占用。\n"
                                  "请从托盘打开设置更换快捷键。")
                       .arg(m_settings.hotkey.toString(QKeySequence::NativeText)));
        }
        return;
    }

    const AppSettings updated = dialog.settings();
    if (!m_hotkey->grab(updated.hotkey)) {
        // 新快捷键不可用时恢复原来的，避免用户失去全局热键
        qWarning() << "Cannot register hotkey:"
                   << updated.hotkey.toString(QKeySequence::NativeText);
        m_hotkey->grab(m_settings.hotkey);
        QMessageBox::warning(
            m_tray->dialogParent(), QStringLiteral("快捷键不可用"),
            QStringLiteral("%1 无法注册，可能已被其他程序占用。\n设置未保存。")
                .arg(updated.hotkey.toString(QKeySequence::NativeText)));
        return;
    }

    m_settings = updated;
    m_output->setSettings(m_settings);

    if (updated.autostart != Autostart::isEnabled()
        && !Autostart::setEnabled(updated.autostart)) {
        qWarning() << "Cannot write autostart file:" << Autostart::desktopFilePath();
        m_settings.autostart = Autostart::isEnabled();
        m_hotkey->grab(m_settings.hotkey);
        QMessageBox::warning(
            m_tray->dialogParent(), QStringLiteral("开机自启设置失败"),
            QStringLiteral("无法写入自启文件：\n%1\n设置未保存。")
                .arg(Autostart::desktopFilePath()));
        return;
    }

    m_settings.save();
    updateHotkeyLabel();

    notify(QStringLiteral("设置已保存"),
           QStringLiteral("全局快捷键：%1\n自动复制：%2　自动保存：%3\n开机自启：%4")
               .arg(m_settings.hotkey.toString(QKeySequence::NativeText),
                    m_settings.autoCopy ? QStringLiteral("开") : QStringLiteral("关"),
                    m_settings.autoSave ? QStringLiteral("开") : QStringLiteral("关"),
                    m_settings.autostart ? QStringLiteral("开") : QStringLiteral("关")));
}

void AppController::updateHotkeyLabel()
{
    if (m_tray)
        m_tray->updateRegionLabel(m_settings.hotkey);
}

void AppController::notify(const QString& title, const QString& message) const
{
    qInfo().noquote() << "Notification:" << title << ":" << message;
    if (m_tray)
        m_tray->notify(title, message);
}

bool AppController::busy() const
{
    return m_capturing || m_saving || (m_longCapture && m_longCapture->isActive());
}
