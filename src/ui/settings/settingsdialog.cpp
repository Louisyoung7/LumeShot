#include "ui/settings/settingsdialog.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include <utility>

namespace {
QFrame* createCard(QWidget* parent)
{
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("card"));
    return card;
}

QLabel* createSectionTitle(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("sectionTitle"));
    return label;
}

QLabel* createHint(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("hint"));
    label->setWordWrap(true);
    return label;
}
} // namespace

SettingsDialog::SettingsDialog(const AppSettings& settings, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("LumeShot 设置"));
    setModal(true);
    setMinimumWidth(560);

    auto* title = new QLabel(QStringLiteral("设置"), this);
    title->setObjectName(QStringLiteral("appTitle"));
    auto* subtitle =
        new QLabel(QStringLiteral("快捷键、截图后的处理方式与启动选项"), this);
    subtitle->setObjectName(QStringLiteral("appSubtitle"));

    auto* header = new QVBoxLayout;
    header->setSpacing(4);
    header->addWidget(title);
    header->addWidget(subtitle);

    // 全局快捷键
    m_hotkeyEdit = new HotkeyEdit(this);
    m_hotkeyEdit->setProperty("role", "hotkey");
    m_hotkeyEdit->setKeySequence(settings.hotkey);

    auto* hotkeyCard = createCard(this);
    auto* hotkeyLayout = new QVBoxLayout(hotkeyCard);
    hotkeyLayout->setContentsMargins(18, 16, 18, 18);
    hotkeyLayout->setSpacing(10);
    hotkeyLayout->addWidget(createSectionTitle(QStringLiteral("全局快捷键"), hotkeyCard));
    hotkeyLayout->addWidget(m_hotkeyEdit);
    hotkeyLayout->addWidget(createHint(
        QStringLiteral("在任意应用中按下该组合键即可开始区域截图；点击上方按钮可重新录制。"),
        hotkeyCard));

    // 截图后处理
    m_autoCopyCheck = new QCheckBox(QStringLiteral("截图后自动复制到剪贴板"), this);
    m_autoCopyCheck->setChecked(settings.autoCopy);

    m_autoSaveCheck = new QCheckBox(QStringLiteral("截图后自动保存为 PNG"), this);
    m_autoSaveCheck->setChecked(settings.autoSave);

    m_directoryEdit = new QLineEdit(settings.effectiveSaveDirectory(), this);
    m_browseButton = new QPushButton(QStringLiteral("浏览…"), this);
    m_browseButton->setProperty("role", "ghost");
    m_browseButton->setAutoDefault(false);

    auto* directoryRow = new QHBoxLayout;
    directoryRow->setSpacing(8);
    directoryRow->addWidget(m_directoryEdit, 1);
    directoryRow->addWidget(m_browseButton);

    auto* directoryLabel = new QLabel(QStringLiteral("保存目录"), this);
    directoryLabel->setObjectName(QStringLiteral("hint"));

    auto* captureCard = createCard(this);
    auto* captureLayout = new QVBoxLayout(captureCard);
    captureLayout->setContentsMargins(18, 16, 18, 18);
    captureLayout->setSpacing(10);
    captureLayout->addWidget(createSectionTitle(QStringLiteral("截图后处理"), captureCard));
    captureLayout->addWidget(m_autoCopyCheck);
    captureLayout->addWidget(m_autoSaveCheck);
    captureLayout->addSpacing(2);
    captureLayout->addWidget(directoryLabel);
    captureLayout->addLayout(directoryRow);

    // 启动与更新
    m_autostartCheck = new QCheckBox(QStringLiteral("开机自动启动"), this);
    m_autostartCheck->setChecked(settings.autostart);

    m_versionLabel = new QLabel(
        QStringLiteral("当前版本 %1").arg(QCoreApplication::applicationVersion()), this);
    m_versionLabel->setObjectName(QStringLiteral("hint"));
    m_checkUpdateButton = new QPushButton(QStringLiteral("检查更新"), this);
    m_checkUpdateButton->setProperty("role", "ghost");
    m_checkUpdateButton->setAutoDefault(false);

    auto* updateRow = new QHBoxLayout;
    updateRow->setSpacing(8);
    updateRow->addWidget(m_versionLabel, 1);
    updateRow->addWidget(m_checkUpdateButton);

    auto* divider = new QFrame(this);
    divider->setObjectName(QStringLiteral("divider"));
    divider->setFixedHeight(1);

    auto* startupCard = createCard(this);
    auto* startupLayout = new QVBoxLayout(startupCard);
    startupLayout->setContentsMargins(18, 16, 18, 18);
    startupLayout->setSpacing(10);
    startupLayout->addWidget(createSectionTitle(QStringLiteral("启动与更新"), startupCard));
    startupLayout->addWidget(m_autostartCheck);
    startupLayout->addSpacing(4);
    startupLayout->addWidget(divider);
    startupLayout->addSpacing(4);
    startupLayout->addLayout(updateRow);

    auto* saveButton = new QPushButton(QStringLiteral("保存"), this);
    saveButton->setProperty("role", "primary");
    // 不用 QDialogButtonBox：它会把第一个按钮设为默认按钮，而默认状态会绕过样式表背景
    saveButton->setAutoDefault(false);
    saveButton->setDefault(false);

    auto* cancelButton = new QPushButton(QStringLiteral("取消"), this);
    cancelButton->setProperty("role", "ghost");
    cancelButton->setAutoDefault(false);
    cancelButton->setDefault(false);

    auto* footer = new QHBoxLayout;
    footer->setSpacing(10);
    footer->addStretch(1);
    footer->addWidget(saveButton);
    footer->addWidget(cancelButton);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 24, 26, 22);
    root->setSpacing(16);
    root->addLayout(header);
    root->addWidget(hotkeyCard);
    root->addWidget(captureCard);
    root->addWidget(startupCard);
    root->addLayout(footer);

    connect(saveButton, &QPushButton::clicked, this, &SettingsDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, &SettingsDialog::reject);
    connect(m_browseButton, &QPushButton::clicked, this, &SettingsDialog::browseDirectory);
    connect(m_autoSaveCheck, &QCheckBox::toggled, this, &SettingsDialog::updateDirectoryEnabled);
    connect(m_checkUpdateButton, &QPushButton::clicked, this, [this] {
        setUpdateChecking(true);
        emit checkUpdateRequested();
    });

    updateDirectoryEnabled();
    adjustSize();
}

void SettingsDialog::setHotkeyValidator(HotkeyValidator validator)
{
    m_hotkeyEdit->setValidator(std::move(validator));
}

AppSettings SettingsDialog::settings() const
{
    AppSettings result;
    result.hotkey = m_hotkeyEdit->keySequence();
    result.autoCopy = m_autoCopyCheck->isChecked();
    result.autoSave = m_autoSaveCheck->isChecked();
    result.autostart = m_autostartCheck->isChecked();
    result.saveDirectory = m_directoryEdit->text().trimmed();
    return result;
}

void SettingsDialog::accept()
{
    const QKeySequence hotkey = m_hotkeyEdit->keySequence();
    if (hotkey.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("快捷键无效"),
                             QStringLiteral("请先在输入框里按下要使用的快捷键。"));
        return;
    }

    // 只按 A、Shift+A 这类组合会抢走正常按键，全局快捷键必须带 Ctrl/Alt/Super
    const Qt::KeyboardModifiers modifiers = hotkey[0].keyboardModifiers();
    if (!(modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        QMessageBox::warning(this, QStringLiteral("快捷键无效"),
                             QStringLiteral("全局快捷键需要包含 Ctrl、Alt 或 Super 键。"));
        return;
    }

    if (!m_autoCopyCheck->isChecked() && !m_autoSaveCheck->isChecked()) {
        QMessageBox::warning(this, QStringLiteral("未选择处理方式"),
                             QStringLiteral("自动复制和自动保存至少要开启一项。"));
        return;
    }

    QDialog::accept();
}

void SettingsDialog::browseDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(
        this, QStringLiteral("选择自动保存目录"), m_directoryEdit->text());
    if (!directory.isEmpty())
        m_directoryEdit->setText(directory);
}

void SettingsDialog::updateDirectoryEnabled()
{
    const bool enabled = m_autoSaveCheck->isChecked();
    m_directoryEdit->setEnabled(enabled);
    m_browseButton->setEnabled(enabled);
}

void SettingsDialog::showUpdateAvailable(const QString& version, const QString& notes,
                                         const QString& releaseUrl, const QString& downloadUrl)
{
    setUpdateChecking(false);

    QMessageBox box(this);
    box.setIcon(QMessageBox::Information);
    box.setWindowTitle(QStringLiteral("发现新版本"));
    box.setText(QStringLiteral("发现新版本 v%1，当前版本 v%2。")
                    .arg(version, QCoreApplication::applicationVersion()));

    const QString description = notes.trimmed();
    QString informative = description.isEmpty() ? QStringLiteral("该版本没有填写更新说明。")
                                                : description;
    if (downloadUrl.isEmpty())
        informative += QStringLiteral("\n\n该版本没有提供 deb 安装包，请到发布页手动下载。");
    box.setInformativeText(informative);

    QPushButton* installButton = nullptr;
    if (!downloadUrl.isEmpty())
        installButton = box.addButton(QStringLiteral("下载并安装"), QMessageBox::AcceptRole);
    QPushButton* openButton = nullptr;
    if (!releaseUrl.isEmpty())
        openButton = box.addButton(QStringLiteral("打开发布页"), QMessageBox::ActionRole);
    box.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    box.exec();

    if (installButton && box.clickedButton() == installButton) {
        showProgress();
        emit installUpdateRequested(downloadUrl);
    } else if (openButton && box.clickedButton() == openButton) {
        QDesktopServices::openUrl(QUrl(releaseUrl));
    }
}

void SettingsDialog::showUpToDate(const QString& version)
{
    setUpdateChecking(false);
    QMessageBox::information(this, QStringLiteral("检查更新"),
                             QStringLiteral("当前已是最新版本 v%1。").arg(version));
}

void SettingsDialog::showUpdateFailed(const QString& message)
{
    setUpdateChecking(false);
    QMessageBox::warning(this, QStringLiteral("检查更新失败"),
                         QStringLiteral("无法获取更新信息：\n%1").arg(message));
}

void SettingsDialog::showDownloadProgress(qint64 received, qint64 total)
{
    if (!m_progress)
        return;

    if (total > 0) {
        m_progress->setRange(0, 100);
        m_progress->setValue(int(received * 100 / total));
        m_progress->setLabelText(QStringLiteral("正在下载更新包… %1%")
                                     .arg(received * 100 / total));
    } else {
        m_progress->setRange(0, 0);
        m_progress->setLabelText(QStringLiteral("正在下载更新包…"));
    }
}

void SettingsDialog::showInstalling()
{
    if (!m_progress)
        return;
    m_installing = true;
    m_progress->setRange(0, 0);
    m_progress->setLabelText(QStringLiteral("正在安装，请在授权窗口输入密码…"));
    m_progress->setCancelButton(nullptr);
}

void SettingsDialog::showInstallResult(bool success, const QString& message)
{
    closeProgress();
    if (success)
        QMessageBox::information(this, QStringLiteral("更新完成"), message);
    else
        QMessageBox::warning(this, QStringLiteral("安装失败"), message);
}

void SettingsDialog::showInstallFailed(const QString& message)
{
    closeProgress();
    QMessageBox::warning(this, QStringLiteral("更新失败"), message);
}

void SettingsDialog::showProgress()
{
    if (!m_progress) {
        m_progress = new QProgressDialog(this);
        m_progress->setWindowTitle(QStringLiteral("正在更新 LumeShot"));
        m_progress->setWindowModality(Qt::WindowModal);
        m_progress->setAutoClose(false);
        m_progress->setAutoReset(false);
        m_progress->setMinimumDuration(0);
        m_progress->installEventFilter(this);
        connect(m_progress, &QProgressDialog::canceled, this, [this] {
            emit updateDownloadCanceled();
            closeProgress();
        });
    }
    m_progress->setRange(0, 0);
    m_progress->setLabelText(QStringLiteral("正在下载更新包…"));
    m_progress->show();
}

void SettingsDialog::closeProgress()
{
    if (!m_progress)
        return;
    m_progress->removeEventFilter(this);
    m_progress->hide();
    m_progress->deleteLater();
    m_progress = nullptr;
    m_installing = false;
}

bool SettingsDialog::eventFilter(QObject* obj, QEvent* event)
{
    // 进入安装阶段后 QProgressDialog 没有取消按钮，但 ESC 仍会关闭它并误让用户以为已取消
    if (m_installing && obj == m_progress && event->type() == QEvent::KeyPress) {
        const auto* key = static_cast<const QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape)
            return true;
    }
    return QDialog::eventFilter(obj, event);
}

void SettingsDialog::setUpdateChecking(bool checking)
{
    m_checkUpdateButton->setEnabled(!checking);
    m_checkUpdateButton->setText(checking ? QStringLiteral("检查中…")
                                          : QStringLiteral("检查更新"));
}
