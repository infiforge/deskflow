/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SettingsDialog.h"
#include "common/LogLevel.h"
#include "common/PlatformInfo.h"
#include "ui_SettingsDialog.h"

#include "common/I18N.h"
#include "common/Settings.h"
#include "gui/TlsUtility.h"
#include "gui/core/NetworkMonitor.h"
#include "gui/widgets/SettingsDialogButtonBox.h"

#include <QAudioDevice>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QMediaDevices>
#include <QMessageBox>
#include <QStringList>

using namespace deskflow::gui;

namespace {

//! Map a stored capture source to the Audio tab combo index. Unknown values
//! fall back to Auto, which is index 0.
int audioSourceIndex(const QString &source)
{
  static const QStringList sources{QStringLiteral("auto"), QStringLiteral("system"), QStringLiteral("microphone"),
                                   QStringLiteral("device")};
  const int index = sources.indexOf(source.trimmed().toLower());
  return index < 0 ? 0 : index;
}

//! Map a stored mute mode to the combo index. Unknown values map to Off.
int audioMuteModeIndex(const QString &mode)
{
  if (mode == QStringLiteral("apps")) {
    return 1;
  }
  if (mode == QStringLiteral("output")) {
    return 2;
  }
  return 0;
}

//! Select the entry for a stored capture device, adding it when the device is
//! not present right now. An empty value selects the default entry, so a
//! missing device never silently becomes a different one.
void selectAudioCaptureDevice(QComboBox *combo, const QString &device)
{
  const QString wanted = device.trimmed();
  if (wanted.isEmpty()) {
    combo->setCurrentIndex(0);
    return;
  }

  const int index = combo->findData(wanted);
  if (index >= 0) {
    combo->setCurrentIndex(index);
    return;
  }

  combo->addItem(wanted, wanted);
  combo->setCurrentIndex(combo->count() - 1);
}

} // namespace

SettingsDialog::SettingsDialog(QWidget *parent, const ServerConfig &serverConfig)
    : QDialog(parent),
      ui{std::make_unique<Ui::SettingsDialog>()},
      m_serverConfig(serverConfig),
      m_buttonBox{new SettingsDialogButtonBox(this)}
{

  ui->setupUi(this);
  layout()->addWidget(m_buttonBox);
  ui->tabWidget->setCurrentIndex(0);

  // Item data uses the same stable values that AudioConfig reads from
  // audio/source. Keep the order aligned with the combo entries in the .ui file.
  ui->comboAudioSource->setItemData(0, QStringLiteral("auto"));
  ui->comboAudioSource->setItemData(1, QStringLiteral("system"));
  ui->comboAudioSource->setItemData(2, QStringLiteral("microphone"));
  ui->comboAudioSource->setItemData(3, QStringLiteral("device"));

  // uic does not always preserve item data from the .ui file, so set the
  // stable mute mode values here as well.
  ui->comboMuteMode->setItemData(0, QStringLiteral("off"));
  ui->comboMuteMode->setItemData(1, QStringLiteral("apps"));
  ui->comboMuteMode->setItemData(2, QStringLiteral("output"));

  // Populate the editable playback combo with detected devices while keeping
  // free-text values usable on platforms that do not expose device names.
  const auto outputs = QMediaDevices::audioOutputs();
  for (const auto &output : outputs) {
    ui->comboAudioPlaybackDevice->addItem(
        output.description(), QString::fromLocal8Bit(output.id().constData())
    );
  }

  // Populate the capture combo with the audio that can be forwarded. On macOS
  // system audio can only come from a loopback input device, so list inputs
  // there; elsewhere it comes from an output device. The stored value is the
  // description, the same stable text the platform backends match against.
  ui->comboAudioCaptureDevice->addItem(tr("Default output device"), QString());
#if defined(Q_OS_MACOS)
  const auto captureDevices = QMediaDevices::audioInputs();
#else
  const auto captureDevices = QMediaDevices::audioOutputs();
#endif
  for (const auto &captureDevice : captureDevices) {
    ui->comboAudioCaptureDevice->addItem(captureDevice.description(), captureDevice.description());
  }

#ifdef Q_OS_MACOS
  ui->comboMuteMode->setItemText(1, tr("App audio (mutes output on macOS)"));
#endif

  // these are enabled by the control next to them
  ui->lineCommandEnter->setEnabled(false);
  ui->lineCommandExit->setEnabled(false);

  // set up the language combo
  I18N::reDetectLanguages();
  ui->comboLanguage->addItems(I18N::detectedLanguages());
  ui->comboLanguage->setCurrentText(I18N::toNativeName(I18N::currentLanguage()));

  updateText();

  ui->btnClearAllSettings->setIcon(QIcon::fromTheme(QStringLiteral("edit-clear-all")));

  ui->comboTlsKeyLength->setItemIcon(0, QIcon::fromTheme(QStringLiteral("security-medium")));
  ui->comboTlsKeyLength->setItemIcon(1, QIcon::fromTheme(QIcon::ThemeIcon::SecurityHigh));
  ui->lblTlsCertInfo->setFixedSize(28, 28);

  ui->rbIconMono->setIcon(QIcon::fromTheme(QStringLiteral("%1-symbolic").arg(kRevFqdnName)));
  ui->rbIconColorful->setIcon(QIcon::fromTheme(kRevFqdnName));

  // force the first tab, since qt creator sets the active tab as the last one
  // the developer was looking at, and it's easy to accidentally save that.
  ui->tabWidget->setCurrentIndex(0);

  // Populate the list of IP addresses
  const auto validAddresses = NetworkMonitor::validAddresses();
  for (const auto &address : validAddresses) {
    QString ipString = address;
    if (ui->comboInterface->findText(ipString) == -1) {
      ui->comboInterface->addItem(ipString, ipString);
    }
  }

  if (const auto interface = Settings::value(Settings::Core::Interface).toString();
      !interface.isEmpty() && (ui->comboInterface->findData(interface) == -1)) {
    ui->comboInterface->addItem(interface, interface);
  }

  loadFromConfig();
  logLevelChanged();

  adjustSize();
  QApplication::processEvents();
  setFixedHeight(height());
  setWindowFlags((windowFlags() | Qt::CustomizeWindowHint) & ~Qt::WindowMinMaxButtonsHint);

  setButtonBoxEnabledButtons();
  initConnections();
}

void SettingsDialog::changeEvent(QEvent *e)
{
  QDialog::changeEvent(e);
  if (e->type() == QEvent::LanguageChange) {
    ui->retranslateUi(this);
    updateText();
  }
}

void SettingsDialog::initConnections() const
{
  connect(m_buttonBox, &SettingsDialogButtonBox::accepted, this, &SettingsDialog::accept);
  connect(m_buttonBox, &SettingsDialogButtonBox::rejected, this, &QDialog::reject);
  connect(m_buttonBox, &SettingsDialogButtonBox::reset, this, &SettingsDialog::loadFromConfig);
  connect(m_buttonBox, &SettingsDialogButtonBox::restoreDefault, this, &SettingsDialog::resetToDefault);

  connect(ui->cbRunEnterCommand, &QCheckBox::toggled, ui->lineCommandEnter, &QLineEdit::setEnabled);
  connect(ui->cbRunExitCommand, &QCheckBox::toggled, ui->lineCommandExit, &QLineEdit::setEnabled);

  connect(ui->groupSecurity, &QGroupBox::toggled, this, &SettingsDialog::updateTlsControlsEnabled);
  connect(ui->groupService, &QGroupBox::toggled, this, &SettingsDialog::updateControls);
  connect(ui->groupAudio, &QGroupBox::toggled, this, &SettingsDialog::updateAudioControls);
  connect(ui->btnClearAllSettings, &QPushButton::clicked, this, &SettingsDialog::resetAllSettings);
  connect(ui->btnTlsRegenCert, &QPushButton::clicked, this, &SettingsDialog::regenCertificates);
  connect(ui->comboTlsKeyLength, &QComboBox::currentIndexChanged, this, &SettingsDialog::updateRequestedKeySize);
  connect(ui->btnTlsCertPath, &QPushButton::clicked, this, &SettingsDialog::browseCertificatePath);
  connect(ui->btnBrowseLog, &QPushButton::clicked, this, &SettingsDialog::browseLogPath);
  connect(ui->groupLogToFile, &QGroupBox::toggled, this, &SettingsDialog::setLogToFile);
  connect(ui->comboLogLevel, &QComboBox::currentIndexChanged, this, &SettingsDialog::logLevelChanged);
  connect(ui->comboLanguage, &QComboBox::currentTextChanged, this, [](const QString &lang) {
    const auto shortName = I18N::nativeTo639Name(lang);
    I18N::setLanguage(shortName);
  });

  // Connect modifiable controls
  connect(ui->rbIconMono, &QRadioButton::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->sbPort, &QSpinBox::valueChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboLogLevel, &QComboBox::currentIndexChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboInterface, &QComboBox::currentIndexChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboTlsKeyLength, &QComboBox::currentIndexChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboLanguage, &QComboBox::currentIndexChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->rbAutoHide, &QRadioButton::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbPreventSleep, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->rbCloseToTray, &QRadioButton::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbElevateDaemon, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbAutoUpdate, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbGuiDebug, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbShowVersion, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbRequireClientCert, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->groupLogToFile, &QGroupBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->groupService, &QGroupBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->groupSecurity, &QGroupBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->lineLogFilename, &QLineEdit::textChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->lineTlsCertPath, &QLineEdit::textChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbRunEnterCommand, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbRunExitCommand, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->lineCommandEnter, &QLineEdit::textChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->lineCommandExit, &QLineEdit::textChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->groupAudio, &QGroupBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboAudioSource, &QComboBox::currentIndexChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboAudioCaptureDevice, &QComboBox::currentIndexChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboAudioPlaybackDevice, &QComboBox::currentTextChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->sbAudioBitrate, &QSpinBox::valueChanged, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->rbAudioFocusedOnly, &QRadioButton::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->rbAudioAllClients, &QRadioButton::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(
      ui->cbAudioMuteWhenNotRouting, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons
  );
  connect(
      ui->cbAudioAllowServerControl, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons
  );
  connect(ui->sbStreamVolume, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->sbStreamBalance, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->comboMuteMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->cbControlSystemOutput, &QCheckBox::toggled, this, &SettingsDialog::updateAudioControls);
  connect(ui->cbControlSystemOutput, &QCheckBox::toggled, this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->sbSystemVolume, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(ui->sbSystemBalance, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsDialog::setButtonBoxEnabledButtons);
  connect(Settings::instance(), &Settings::settingsWritableChanged, this, &SettingsDialog::updateControls);
}

void SettingsDialog::regenCertificates()
{
  if (TlsUtility::generateCertificate()) {
    QMessageBox::information(this, tr("TLS Certificate Regenerated"), tr("TLS certificate regenerated successfully."));
    const auto certificate = Settings::value(Settings::Security::Certificate).toString();
    updateKeyLengthOnFile(certificate);
  }
}

void SettingsDialog::browseCertificatePath()
{
  QString fileName = QFileDialog::getSaveFileName(
      this, tr("Select a TLS certificate to use..."), ui->lineTlsCertPath->text(), "Cert (*.pem)", nullptr,
      QFileDialog::DontConfirmOverwrite
  );

  if (!fileName.isEmpty()) {
    ui->lineTlsCertPath->setText(fileName);

    if (QFile(fileName).exists()) {
      updateKeyLengthOnFile(fileName);
    } else {
      qDebug("no tls certificate file at: %s", qUtf8Printable(fileName));
    }
  }
}

void SettingsDialog::browseLogPath()
{
  QString fileName =
      QFileDialog::getSaveFileName(this, tr("Save log file to..."), ui->lineLogFilename->text(), "Logs (*.log *.txt)");

  if (!fileName.isEmpty()) {
    ui->lineLogFilename->setText(fileName);
  }
}

void SettingsDialog::setLogToFile(bool logToFile)
{
  ui->widgetLogFilename->setEnabled(logToFile);
}

void SettingsDialog::resetAllSettings()
{
  auto result = QMessageBox::question(
      this, tr("%1 Clear Settings").arg(kAppName),
      tr("<p>Are you sure you want to clear all settings and restart %1?</p> <p>This action cannot be undone.</p>")
          .arg(kAppName)
  );
  if (result == QMessageBox::Yes)
    Q_EMIT requestRemoveAllSettings();
}

void SettingsDialog::updateText()
{
  const auto logLevels = LogLevel::logLevelNames().count();
  const QStringList toolTips = {tr("Required messages"),        tr("Non-fatal errors"), tr("General warnings"),
                                tr("General events [Default]"), tr("Debug entries"),    tr("Verbose debug output")};
  if (ui->comboLogLevel->count() == 0) {
    const auto logLevelOptions = LogLevel::logLevelOptions();
    for (int i = 0; i < logLevels; i++) {
      ui->comboLogLevel->addItem(LogLevel::toString(i));
      ui->comboLogLevel->setItemData(i, logLevelOptions.at(i), Qt::UserRole);
      ui->comboLogLevel->setItemData(i, toolTips.at(i), Qt::ToolTipRole);
    }
  } else {
    for (int i = 0; i < logLevels; i++) {
      ui->comboLogLevel->setItemData(i, LogLevel::toString(i), Qt::DisplayRole);
      ui->comboLogLevel->setItemData(i, toolTips.at(i), Qt::ToolTipRole);
    }
  }
}

void SettingsDialog::accept()
{
  Settings::setValue(Settings::Core::Port, ui->sbPort->value());
  Settings::setValue(Settings::Core::Interface, ui->comboInterface->currentData());
  Settings::setValue(Settings::Log::Level, ui->comboLogLevel->currentData());
  Settings::setValue(Settings::Log::ToFile, ui->groupLogToFile->isChecked());
  Settings::setValue(Settings::Log::File, ui->lineLogFilename->text());
  Settings::setValue(Settings::Daemon::Elevate, ui->cbElevateDaemon->isChecked());
  Settings::setValue(Settings::Gui::Autohide, ui->rbAutoHide->isChecked());
  Settings::setValue(Settings::Gui::AutoUpdateCheck, ui->cbAutoUpdate->isChecked());
  Settings::setValue(Settings::Core::PreventSleep, ui->cbPreventSleep->isChecked());
  Settings::setValue(Settings::Security::Certificate, ui->lineTlsCertPath->text());
  Settings::setValue(Settings::Security::KeySize, ui->comboTlsKeyLength->currentText().toInt());
  Settings::setValue(Settings::Security::TlsEnabled, ui->groupSecurity->isChecked());
  Settings::setValue(Settings::Gui::CloseToTray, ui->rbCloseToTray->isChecked());
  Settings::setValue(Settings::Gui::SymbolicTrayIcon, ui->rbIconMono->isChecked());
  Settings::setValue(Settings::Security::CheckPeers, ui->cbRequireClientCert->isChecked());
  Settings::setValue(Settings::Core::Language, I18N::nativeTo639Name(ui->comboLanguage->currentText()));
  Settings::setValue(Settings::Log::GuiDebug, ui->cbGuiDebug->isChecked());
  Settings::setValue(Settings::Gui::ShowVersionInTitle, ui->cbShowVersion->isChecked());
  Settings::setValue(Settings::Core::EnableEnterCommand, ui->cbRunEnterCommand->isChecked());
  Settings::setValue(Settings::Core::EnableExitCommand, ui->cbRunExitCommand->isChecked());
  Settings::setValue(Settings::Core::ComputerEnterCommand, ui->lineCommandEnter->text());
  Settings::setValue(Settings::Core::ComputerExitCommand, ui->lineCommandExit->text());
  Settings::setValue(Settings::Audio::Enabled, ui->groupAudio->isChecked());
  Settings::setValue(Settings::Audio::Source, ui->comboAudioSource->currentData().toString());
  Settings::setValue(Settings::Audio::CaptureDevice, ui->comboAudioCaptureDevice->currentData().toString());
  Settings::setValue(Settings::Audio::PlaybackDevice, ui->comboAudioPlaybackDevice->currentText());
  Settings::setValue(Settings::Audio::Bitrate, ui->sbAudioBitrate->value());
  Settings::setValue(Settings::Audio::FollowFocus, ui->rbAudioFocusedOnly->isChecked());
  Settings::setValue(Settings::Audio::MuteWhenNotRouting, ui->cbAudioMuteWhenNotRouting->isChecked());
  Settings::setValue(Settings::Audio::AllowServerControl, ui->cbAudioAllowServerControl->isChecked());
  Settings::setValue(Settings::Audio::MuteMode, ui->comboMuteMode->currentData().toString());
  Settings::setValue(Settings::Audio::StreamVolume, ui->sbStreamVolume->value());
  Settings::setValue(Settings::Audio::StreamBalance, ui->sbStreamBalance->value());
  Settings::setValue(Settings::Audio::ControlSystemOutput, ui->cbControlSystemOutput->isChecked());
  Settings::setValue(Settings::Audio::SystemVolume, ui->sbSystemVolume->value());
  Settings::setValue(Settings::Audio::SystemBalance, ui->sbSystemBalance->value());

  Settings::ProcessMode mode;
  if (ui->groupService->isChecked())
    mode = Settings::ProcessMode::Service;
  else
    mode = Settings::ProcessMode::Desktop;
  Settings::setValue(Settings::Core::ProcessMode, mode);

  QDialog::accept();
}

void SettingsDialog::loadFromConfig()
{
  ui->sbPort->setValue(Settings::value(Settings::Core::Port).toInt());
  ui->comboLogLevel->setCurrentIndex(
      ui->comboLogLevel->findData(Settings::logLevelText(), Qt::UserRole, Qt::MatchFixedString)
  );
  ui->groupLogToFile->setChecked(Settings::value(Settings::Log::ToFile).toBool());
  ui->lineLogFilename->setText(Settings::value(Settings::Log::File).toString());
  ui->cbPreventSleep->setChecked(Settings::value(Settings::Core::PreventSleep).toBool());
  ui->cbElevateDaemon->setChecked(Settings::value(Settings::Daemon::Elevate).toBool());
  ui->cbAutoUpdate->setChecked(Settings::value(Settings::Gui::AutoUpdateCheck).toBool());
  ui->cbGuiDebug->setChecked(Settings::value(Settings::Log::GuiDebug).toBool());
  ui->cbShowVersion->setChecked(Settings::value(Settings::Gui::ShowVersionInTitle).toBool());
  ui->cbRunEnterCommand->setChecked(Settings::value(Settings::Core::EnableEnterCommand).toBool());
  ui->cbRunExitCommand->setChecked(Settings::value(Settings::Core::EnableExitCommand).toBool());
  ui->lineCommandEnter->setText(Settings::value(Settings::Core::ComputerEnterCommand).toString());
  ui->lineCommandExit->setText(Settings::value(Settings::Core::ComputerExitCommand).toString());

  ui->groupAudio->setChecked(Settings::value(Settings::Audio::Enabled).toBool());
  ui->comboAudioSource->setCurrentIndex(audioSourceIndex(Settings::value(Settings::Audio::Source).toString()));
  ui->comboAudioCaptureDevice->setCurrentIndex(0);
  selectAudioCaptureDevice(ui->comboAudioCaptureDevice, Settings::value(Settings::Audio::CaptureDevice).toString());
  ui->comboAudioPlaybackDevice->setCurrentText(Settings::value(Settings::Audio::PlaybackDevice).toString());
  ui->sbAudioBitrate->setValue(Settings::value(Settings::Audio::Bitrate).toInt());
  const bool followFocus = Settings::value(Settings::Audio::FollowFocus).toBool();
  ui->rbAudioFocusedOnly->setChecked(followFocus);
  ui->rbAudioAllClients->setChecked(!followFocus);
  ui->cbAudioMuteWhenNotRouting->setChecked(Settings::value(Settings::Audio::MuteWhenNotRouting).toBool());
  ui->cbAudioAllowServerControl->setChecked(Settings::value(Settings::Audio::AllowServerControl).toBool());
  ui->comboMuteMode->setCurrentIndex(audioMuteModeIndex(Settings::value(Settings::Audio::MuteMode).toString()));
  ui->sbStreamVolume->setValue(Settings::value(Settings::Audio::StreamVolume).toInt());
  ui->sbStreamBalance->setValue(Settings::value(Settings::Audio::StreamBalance).toInt());
  ui->cbControlSystemOutput->setChecked(Settings::value(Settings::Audio::ControlSystemOutput).toBool());
  ui->sbSystemVolume->setValue(Settings::value(Settings::Audio::SystemVolume).toInt());
  ui->sbSystemBalance->setValue(Settings::value(Settings::Audio::SystemBalance).toInt());

  const auto processMode = Settings::value(Settings::Core::ProcessMode).value<Settings::ProcessMode>();
  ui->groupService->setChecked(processMode == Settings::ProcessMode::Service);

  if (!deskflow::platform::isWindows())
    ui->groupService->setVisible(false);

  if (Settings::value(Settings::Gui::SymbolicTrayIcon).toBool())
    ui->rbIconMono->setChecked(true);
  else
    ui->rbIconColorful->setChecked(true);

  const auto autoHide = Settings::value(Settings::Gui::Autohide).toBool();
  ui->rbAutoHide->setChecked(autoHide);
  ui->rbShowOnStart->setChecked(!autoHide);

  const auto closeToTray = Settings::value(Settings::Gui::CloseToTray).toBool();
  ui->rbCloseToTray->setChecked(closeToTray);
  ui->rbExitOnClose->setChecked(!closeToTray);

  ui->lblDebugWarning->setVisible(
      Settings::value(Settings::Log::Level).toInt() > static_cast<int>(LogLevel::Level::Info)
  );

  ui->comboInterface->setCurrentText(Settings::value(Settings::Core::Interface).toString());
  if (ui->comboInterface->currentIndex() <= 0) {
    ui->comboInterface->setCurrentIndex(0);
    m_interfaceSetOnLoad = false;
  } else {
    m_interfaceSetOnLoad = true;
  }

  qDebug() << "load from config done";

  updateControls();
}

void SettingsDialog::updateTlsControls()
{
  const auto certificate = Settings::value(Settings::Security::Certificate).toString();
  if (QFile(certificate).exists()) {
    updateKeyLengthOnFile(certificate);
  }

  ui->comboTlsKeyLength->setCurrentText(Settings::value(Settings::Security::KeySize).toString());

  ui->lineTlsCertPath->setText(certificate);
  ui->cbRequireClientCert->setChecked(Settings::value(Settings::Security::CheckPeers).toBool());
  ui->groupSecurity->setChecked(TlsUtility::isEnabled());

  ui->groupSecurity->setEnabled(Settings::isWritable());

  updateTlsControlsEnabled();
}

void SettingsDialog::updateTlsControlsEnabled()
{
  const auto writable = Settings::isWritable();
  const auto tlsChecked = ui->groupSecurity->isChecked();

  auto enabled = writable && tlsChecked;
  ui->lblTlsKeyLength->setEnabled(enabled);
  ui->comboTlsKeyLength->setEnabled(enabled);
  ui->lblTlsCert->setEnabled(enabled);
  ui->widgetTlsCert->setEnabled(enabled);
  ui->btnTlsRegenCert->setEnabled(enabled);
  ui->cbRequireClientCert->setEnabled(enabled && !isClientMode());
}

bool SettingsDialog::isClientMode() const
{
  return Settings::value(Settings::Core::CoreMode) == Settings::CoreMode::Client;
}

void SettingsDialog::updateKeyLengthOnFile(const QString &path)
{
  if (!QFile(path).exists()) {
    qCritical("tls certificate file not found: %s", qUtf8Printable(path));
    return;
  }

  auto length = TlsUtility::getCertKeyLength(path);
  auto labelIcon = QPixmap(QIcon::fromTheme(QIcon::ThemeIcon::SecurityLow).pixmap(24, 24));
  if (length == 2048)
    labelIcon = QPixmap(QIcon::fromTheme(QStringLiteral("security-medium")).pixmap(24, 24));
  if (length == 4096)
    labelIcon = QPixmap(QIcon::fromTheme(QIcon::ThemeIcon::SecurityHigh).pixmap(24, 24));

  ui->lblTlsCertInfo->setPixmap(labelIcon);
  ui->lblTlsCertInfo->setToolTip(QStringLiteral("Key length: %1 bits").arg(QString::number(length)));
}

void SettingsDialog::updateControls()
{
  const bool writable = Settings::isWritable();
  const bool serviceChecked = ui->groupService->isChecked();
  const bool logToFile = ui->groupLogToFile->isChecked();

  ui->sbPort->setEnabled(writable);
  ui->comboInterface->setEnabled(writable);
  ui->comboLogLevel->setEnabled(writable);
  ui->groupLogToFile->setEnabled(writable);
  ui->comboLanguage->setEnabled(writable);
  ui->cbShowVersion->setEnabled(writable);
  ui->cbGuiDebug->setEnabled(writable);
  ui->rbIconColorful->setEnabled(writable);
  ui->rbIconMono->setEnabled(writable);
  ui->rbAutoHide->setEnabled(writable);
  ui->rbShowOnStart->setEnabled(writable);
  ui->btnClearAllSettings->setEnabled(writable);
  ui->cbAutoUpdate->setEnabled(writable);
  ui->cbPreventSleep->setEnabled(writable);
  ui->lineTlsCertPath->setEnabled(writable);
  ui->comboTlsKeyLength->setEnabled(writable);
  ui->rbCloseToTray->setEnabled(writable);
  ui->rbExitOnClose->setEnabled(writable);
  ui->cbRunEnterCommand->setEnabled(writable);
  ui->cbRunExitCommand->setEnabled(writable);
  ui->lineCommandEnter->setEnabled(writable && ui->cbRunEnterCommand->isChecked());
  ui->lineCommandExit->setEnabled(writable && ui->cbRunExitCommand->isChecked());
  ui->groupAudio->setEnabled(writable);

  // Portable mode only ever applies to Windows.
  // Daemon options should only be available on Windows when *not* in portable mode.
  if (!Settings::isPortableMode()) {
    ui->groupService->setEnabled(writable);
    ui->cbElevateDaemon->setEnabled(writable && serviceChecked);
  } else if (ui->groupService->isVisibleTo(ui->tabAdvanced)) {
    ui->groupService->setVisible(false);
  }

  ui->widgetLogFilename->setEnabled(writable && logToFile);

  updateTlsControls();
  updateAudioControls();
}

void SettingsDialog::updateAudioControls() const
{
  const bool enabled = Settings::isWritable() && ui->groupAudio->isChecked();
  ui->comboAudioSource->setEnabled(enabled);
  ui->comboAudioCaptureDevice->setEnabled(enabled);
  ui->comboAudioPlaybackDevice->setEnabled(enabled);
  ui->sbAudioBitrate->setEnabled(enabled);
  ui->groupAudioStreaming->setEnabled(enabled);
  ui->groupAudioClient->setEnabled(enabled);
  ui->sbStreamVolume->setEnabled(enabled);
  ui->sbStreamBalance->setEnabled(enabled);
  ui->comboMuteMode->setEnabled(enabled);
  ui->cbControlSystemOutput->setEnabled(enabled);

  const bool systemControls = enabled && ui->cbControlSystemOutput->isChecked();
  ui->sbSystemVolume->setEnabled(systemControls);
  ui->sbSystemBalance->setEnabled(systemControls);
  ui->lblAudioNote->setEnabled(enabled);

#ifdef Q_OS_MACOS
  ui->lblAudioMacNote->setVisible(true);
#else
  ui->lblAudioMacNote->setVisible(false);
#endif
}

void SettingsDialog::updateRequestedKeySize() const
{
  if (ui->comboTlsKeyLength->currentText() == Settings::value(Settings::Security::KeySize).toString())
    return;
  Settings::setValue(Settings::Security::KeySize, ui->comboTlsKeyLength->currentText());
}

void SettingsDialog::logLevelChanged()
{
  ui->lblDebugWarning->setVisible(ui->comboLogLevel->currentIndex() > static_cast<int>(LogLevel::Level::Info));
}

bool SettingsDialog::isModified() const
{
  const auto processMode = Settings::value(Settings::Core::ProcessMode).value<Settings::ProcessMode>();
  const bool ignoreInterface = !m_interfaceSetOnLoad && (ui->comboInterface->currentIndex() == 0);

  bool modified =
      (ui->sbPort->value() != Settings::value(Settings::Core::Port).toInt()) ||
      (ui->comboLogLevel->currentData() != Settings::logLevelText()) ||
      (ui->groupLogToFile->isChecked() != Settings::value(Settings::Log::ToFile).toBool()) ||
      (ui->lineLogFilename->text() != Settings::value(Settings::Log::File).toString()) ||
      (ui->rbAutoHide->isChecked() != Settings::value(Settings::Gui::Autohide).toBool()) ||
      (ui->cbPreventSleep->isChecked() != Settings::value(Settings::Core::PreventSleep).toBool()) ||
      (ui->rbCloseToTray->isChecked() != Settings::value(Settings::Gui::CloseToTray).toBool()) ||
      (ui->cbElevateDaemon->isChecked() != Settings::value(Settings::Daemon::Elevate).toBool()) ||
      (ui->cbAutoUpdate->isChecked() != Settings::value(Settings::Gui::AutoUpdateCheck).toBool()) ||
      (ui->cbGuiDebug->isChecked() != Settings::value(Settings::Log::GuiDebug).toBool()) ||
      (ui->cbShowVersion->isChecked() != Settings::value(Settings::Gui::ShowVersionInTitle).toBool()) ||
      (ui->rbIconMono->isChecked() != Settings::value(Settings::Gui::SymbolicTrayIcon).toBool()) ||
      (ui->groupService->isChecked() != (processMode == Settings::ProcessMode::Service)) ||
      (ui->lineTlsCertPath->text() != Settings::value(Settings::Security::Certificate).toString()) ||
      (ui->comboTlsKeyLength->currentText() != Settings::value(Settings::Security::KeySize).toString()) ||
      (ui->groupSecurity->isChecked() != Settings::value(Settings::Security::TlsEnabled).toBool()) ||
      (ui->cbRequireClientCert->isChecked() != Settings::value(Settings::Security::CheckPeers).toBool()) ||
      (ui->cbRunEnterCommand->isChecked() != Settings::value(Settings::Core::EnableEnterCommand).toBool()) ||
      (ui->cbRunExitCommand->isChecked() != Settings::value(Settings::Core::EnableExitCommand).toBool()) ||
      (ui->lineCommandEnter->text() != Settings::value(Settings::Core::ComputerEnterCommand).toString()) ||
      (ui->lineCommandExit->text() != Settings::value(Settings::Core::ComputerExitCommand).toString()) ||
      (ui->groupAudio->isChecked() != Settings::value(Settings::Audio::Enabled).toBool()) ||
      (ui->comboAudioSource->currentData().toString() != Settings::value(Settings::Audio::Source).toString()) ||
      (ui->comboAudioCaptureDevice->currentData().toString() !=
       Settings::value(Settings::Audio::CaptureDevice).toString()) ||
      (ui->comboAudioPlaybackDevice->currentText() != Settings::value(Settings::Audio::PlaybackDevice).toString()) ||
      (ui->sbAudioBitrate->value() != Settings::value(Settings::Audio::Bitrate).toInt()) ||
      (ui->rbAudioFocusedOnly->isChecked() != Settings::value(Settings::Audio::FollowFocus).toBool()) ||
      (ui->cbAudioMuteWhenNotRouting->isChecked() !=
       Settings::value(Settings::Audio::MuteWhenNotRouting).toBool()) ||
      (ui->cbAudioAllowServerControl->isChecked() !=
       Settings::value(Settings::Audio::AllowServerControl).toBool()) ||
      (ui->comboMuteMode->currentData().toString() != Settings::value(Settings::Audio::MuteMode).toString()) ||
      (ui->sbStreamVolume->value() != Settings::value(Settings::Audio::StreamVolume).toInt()) ||
      (ui->sbStreamBalance->value() != Settings::value(Settings::Audio::StreamBalance).toInt()) ||
      (ui->cbControlSystemOutput->isChecked() != Settings::value(Settings::Audio::ControlSystemOutput).toBool()) ||
      (ui->sbSystemVolume->value() != Settings::value(Settings::Audio::SystemVolume).toInt()) ||
      (ui->sbSystemBalance->value() != Settings::value(Settings::Audio::SystemBalance).toInt()) ||
      (I18N::nativeTo639Name(ui->comboLanguage->currentText()) != Settings::value(Settings::Core::Language).toString());

  if (!ignoreInterface)
    modified = modified || ui->comboInterface->currentText() != Settings::value(Settings::Core::Interface).toString();
  return modified;
}

bool SettingsDialog::isDefault() const
{
  const auto processMode = Settings::defaultValue(Settings::Core::ProcessMode).value<Settings::ProcessMode>();
  const auto logLevelIndex =
      static_cast<int>(LogLevel::fromOption(Settings::defaultValue(Settings::Log::Level).toString()));

  return (
      (ui->sbPort->value() == Settings::defaultValue(Settings::Core::Port).toInt()) &&
      (ui->comboLogLevel->currentIndex() == logLevelIndex) &&
      (ui->groupLogToFile->isChecked() == Settings::defaultValue(Settings::Log::ToFile).toBool()) &&
      (ui->lineLogFilename->text() == Settings::defaultValue(Settings::Log::File).toString()) &&
      (ui->rbAutoHide->isChecked() == Settings::defaultValue(Settings::Gui::Autohide).toBool()) &&
      (ui->cbPreventSleep->isChecked() == Settings::defaultValue(Settings::Core::PreventSleep).toBool()) &&
      (ui->rbCloseToTray->isChecked() == Settings::defaultValue(Settings::Gui::CloseToTray).toBool()) &&
      (ui->cbElevateDaemon->isChecked() == Settings::defaultValue(Settings::Daemon::Elevate).toBool()) &&
      (ui->cbAutoUpdate->isChecked() == Settings::defaultValue(Settings::Gui::AutoUpdateCheck).toBool()) &&
      (ui->cbGuiDebug->isChecked() == Settings::defaultValue(Settings::Log::GuiDebug).toBool()) &&
      (ui->cbShowVersion->isChecked() == Settings::defaultValue(Settings::Gui::ShowVersionInTitle).toBool()) &&
      (ui->rbIconMono->isChecked() == Settings::defaultValue(Settings::Gui::SymbolicTrayIcon).toBool()) &&
      (ui->groupService->isChecked() == (processMode == Settings::ProcessMode::Service)) &&
      (ui->comboInterface->currentIndex() == 0) &&
      (ui->lineTlsCertPath->text() == Settings::defaultValue(Settings::Security::Certificate).toString()) &&
      (ui->comboTlsKeyLength->currentText() == Settings::defaultValue(Settings::Security::KeySize).toString()) &&
      (ui->groupSecurity->isChecked() == Settings::defaultValue(Settings::Security::TlsEnabled).toBool()) &&
      (ui->cbRequireClientCert->isChecked() == Settings::defaultValue(Settings::Security::CheckPeers).toBool()) &&
      (ui->lineCommandEnter->text() == Settings::defaultValue(Settings::Core::ComputerEnterCommand).toString()) &&
      (ui->lineCommandExit->text() == Settings::defaultValue(Settings::Core::ComputerExitCommand).toString()) &&
      (ui->cbRunEnterCommand->isChecked() == Settings::defaultValue(Settings::Core::EnableEnterCommand).toBool()) &&
      (ui->cbRunExitCommand->isChecked() == Settings::defaultValue(Settings::Core::EnableExitCommand).toBool()) &&
      (ui->groupAudio->isChecked() == Settings::defaultValue(Settings::Audio::Enabled).toBool()) &&
      (ui->comboAudioSource->currentData().toString() ==
       Settings::defaultValue(Settings::Audio::Source).toString()) &&
      (ui->comboAudioCaptureDevice->currentData().toString() ==
       Settings::defaultValue(Settings::Audio::CaptureDevice).toString()) &&
      (ui->comboAudioPlaybackDevice->currentText() ==
       Settings::defaultValue(Settings::Audio::PlaybackDevice).toString()) &&
      (ui->sbAudioBitrate->value() == Settings::defaultValue(Settings::Audio::Bitrate).toInt()) &&
      (ui->rbAudioFocusedOnly->isChecked() == Settings::defaultValue(Settings::Audio::FollowFocus).toBool()) &&
      (ui->cbAudioMuteWhenNotRouting->isChecked() ==
       Settings::defaultValue(Settings::Audio::MuteWhenNotRouting).toBool()) &&
      (ui->cbAudioAllowServerControl->isChecked() ==
       Settings::defaultValue(Settings::Audio::AllowServerControl).toBool()) &&
      (ui->comboMuteMode->currentData().toString() == Settings::defaultValue(Settings::Audio::MuteMode).toString()) &&
      (ui->sbStreamVolume->value() == Settings::defaultValue(Settings::Audio::StreamVolume).toInt()) &&
      (ui->sbStreamBalance->value() == Settings::defaultValue(Settings::Audio::StreamBalance).toInt()) &&
      (ui->cbControlSystemOutput->isChecked() ==
       Settings::defaultValue(Settings::Audio::ControlSystemOutput).toBool()) &&
      (ui->sbSystemVolume->value() == Settings::defaultValue(Settings::Audio::SystemVolume).toInt()) &&
      (ui->sbSystemBalance->value() == Settings::defaultValue(Settings::Audio::SystemBalance).toInt()) &&
      (ui->comboLanguage->currentText() == "English")
  );
}

void SettingsDialog::resetToDefault()
{
  ui->sbPort->setValue(Settings::defaultValue(Settings::Core::Port).toInt());
  ui->comboLogLevel->setCurrentIndex(
      static_cast<int>(LogLevel::fromOption(Settings::defaultValue(Settings::Log::Level).toString()))
  );
  ui->groupLogToFile->setChecked(Settings::defaultValue(Settings::Log::ToFile).toBool());
  ui->lineLogFilename->setText(Settings::defaultValue(Settings::Log::File).toString());
  ui->cbPreventSleep->setChecked(Settings::defaultValue(Settings::Core::PreventSleep).toBool());
  ui->cbElevateDaemon->setChecked(Settings::defaultValue(Settings::Daemon::Elevate).toBool());
  ui->cbAutoUpdate->setChecked(Settings::defaultValue(Settings::Gui::AutoUpdateCheck).toBool());
  ui->cbGuiDebug->setChecked(Settings::defaultValue(Settings::Log::GuiDebug).toBool());
  ui->cbShowVersion->setChecked(Settings::defaultValue(Settings::Gui::ShowVersionInTitle).toBool());
  ui->cbRunEnterCommand->setChecked(Settings::defaultValue(Settings::Core::EnableEnterCommand).toBool());
  ui->cbRunExitCommand->setChecked(Settings::defaultValue(Settings::Core::EnableExitCommand).toBool());
  ui->lineCommandEnter->setText(Settings::defaultValue(Settings::Core::ComputerEnterCommand).toString());
  ui->lineCommandExit->setText(Settings::defaultValue(Settings::Core::ComputerExitCommand).toString());

  ui->groupAudio->setChecked(Settings::defaultValue(Settings::Audio::Enabled).toBool());
  ui->comboAudioSource->setCurrentIndex(audioSourceIndex(Settings::defaultValue(Settings::Audio::Source).toString()));
  ui->comboAudioCaptureDevice->setCurrentIndex(0);
  selectAudioCaptureDevice(
      ui->comboAudioCaptureDevice, Settings::defaultValue(Settings::Audio::CaptureDevice).toString()
  );
  ui->comboAudioPlaybackDevice->setCurrentText(Settings::defaultValue(Settings::Audio::PlaybackDevice).toString());
  ui->sbAudioBitrate->setValue(Settings::defaultValue(Settings::Audio::Bitrate).toInt());
  const bool followFocus = Settings::defaultValue(Settings::Audio::FollowFocus).toBool();
  ui->rbAudioFocusedOnly->setChecked(followFocus);
  ui->rbAudioAllClients->setChecked(!followFocus);
  ui->cbAudioMuteWhenNotRouting->setChecked(Settings::defaultValue(Settings::Audio::MuteWhenNotRouting).toBool());
  ui->cbAudioAllowServerControl->setChecked(Settings::defaultValue(Settings::Audio::AllowServerControl).toBool());
  ui->comboMuteMode->setCurrentIndex(audioMuteModeIndex(Settings::defaultValue(Settings::Audio::MuteMode).toString()));
  ui->sbStreamVolume->setValue(Settings::defaultValue(Settings::Audio::StreamVolume).toInt());
  ui->sbStreamBalance->setValue(Settings::defaultValue(Settings::Audio::StreamBalance).toInt());
  ui->cbControlSystemOutput->setChecked(Settings::defaultValue(Settings::Audio::ControlSystemOutput).toBool());
  ui->sbSystemVolume->setValue(Settings::defaultValue(Settings::Audio::SystemVolume).toInt());
  ui->sbSystemBalance->setValue(Settings::defaultValue(Settings::Audio::SystemBalance).toInt());

  const auto autoHide = Settings::defaultValue(Settings::Gui::Autohide).toBool();
  ui->rbCloseToTray->setChecked(autoHide);
  ui->rbExitOnClose->setChecked(!autoHide);

  const auto closeToTray = Settings::defaultValue(Settings::Gui::CloseToTray).toBool();
  ui->rbCloseToTray->setChecked(closeToTray);
  ui->rbExitOnClose->setChecked(!closeToTray);

  const auto processMode = Settings::defaultValue(Settings::Core::ProcessMode).value<Settings::ProcessMode>();
  ui->groupService->setChecked(processMode == Settings::ProcessMode::Service);

  if (!deskflow::platform::isWindows())
    ui->groupService->setVisible(false);

  if (Settings::defaultValue(Settings::Gui::SymbolicTrayIcon).toBool())
    ui->rbIconMono->setChecked(true);
  else
    ui->rbIconColorful->setChecked(true);

  ui->lblDebugWarning->setVisible(false);

  ui->comboInterface->setCurrentIndex(0);

  qDebug() << "reset to default values";
  updateControls();
  setButtonBoxEnabledButtons();
}

void SettingsDialog::setButtonBoxEnabledButtons() const
{
  const bool modified = isModified();
  m_buttonBox->enableSave(modified);
  m_buttonBox->enableReset(modified);
  m_buttonBox->enableRestoreDefaults(!isDefault());
}

SettingsDialog::~SettingsDialog() = default;
