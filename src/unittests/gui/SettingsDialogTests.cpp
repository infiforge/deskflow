/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SettingsDialogTests.h"

#include "common/Settings.h"
#include "gui/config/ServerConfig.h"
#include "gui/dialogs/SettingsDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTabWidget>

void SettingsDialogTests::initTestCase()
{
  QDir dir;
  QVERIFY(dir.mkpath(m_settingsPath));
  QFile::remove(m_settingsFile);
  QFile::remove(m_stateFile);
  Settings::setSettingsFile(m_settingsFile);
  Settings::setStateFile(m_stateFile);
}

void SettingsDialogTests::audioTabExists()
{
  ServerConfig config;
  SettingsDialog dialog(nullptr, config);

  auto *tabs = dialog.findChild<QTabWidget *>(QStringLiteral("tabWidget"));
  QVERIFY(tabs != nullptr);
  auto *audioTab = dialog.findChild<QWidget *>(QStringLiteral("tabAudio"));
  QVERIFY(audioTab != nullptr);
  QVERIFY2(tabs->indexOf(audioTab) >= 0, "Preferences has no Audio tab");

  QVERIFY(dialog.findChild<QGroupBox *>(QStringLiteral("groupAudio")) != nullptr);
  QVERIFY(dialog.findChild<QComboBox *>(QStringLiteral("comboAudioSource")) != nullptr);
  QVERIFY(dialog.findChild<QComboBox *>(QStringLiteral("comboAudioCaptureDevice")) != nullptr);
  QVERIFY(dialog.findChild<QComboBox *>(QStringLiteral("comboAudioPlaybackDevice")) != nullptr);
  QVERIFY(dialog.findChild<QSpinBox *>(QStringLiteral("sbAudioBitrate")) != nullptr);
  QVERIFY(dialog.findChild<QGroupBox *>(QStringLiteral("groupAudioStreaming")) != nullptr);
  QVERIFY(dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioFocusedOnly")) != nullptr);
  QVERIFY(dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioAllClients")) != nullptr);
  QVERIFY(dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamVolume")) != nullptr);
  QVERIFY(dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamBalance")) != nullptr);
  QVERIFY(dialog.findChild<QComboBox *>(QStringLiteral("comboMuteMode")) != nullptr);
  QVERIFY(dialog.findChild<QCheckBox *>(QStringLiteral("cbControlSystemOutput")) != nullptr);
  QVERIFY(dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemVolume")) != nullptr);
  QVERIFY(dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemBalance")) != nullptr);
  QVERIFY(dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioMuteWhenNotRouting")) != nullptr);
  QVERIFY(dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioAllowServerControl")) != nullptr);
  QVERIFY(dialog.findChild<QLabel *>(QStringLiteral("lblAudioMacNote")) != nullptr);
}

void SettingsDialogTests::audioSettingsRoundTrip()
{
  Settings::setValue(Settings::Audio::Enabled, true);
  Settings::setValue(Settings::Audio::Source, QStringLiteral("device"));
  Settings::setValue(Settings::Audio::CaptureDevice, QStringLiteral("Loopback"));
  Settings::setValue(Settings::Audio::PlaybackDevice, QStringLiteral("Speakers"));
  Settings::setValue(Settings::Audio::Bitrate, 96000);
  Settings::setValue(Settings::Audio::FollowFocus, false);
  Settings::setValue(Settings::Audio::MuteWhenNotRouting, true);
  Settings::setValue(Settings::Audio::AllowServerControl, false);
  Settings::setValue(Settings::Audio::MuteMode, QStringLiteral("apps"));
  Settings::setValue(Settings::Audio::StreamVolume, 80);
  Settings::setValue(Settings::Audio::StreamBalance, -25);
  Settings::setValue(Settings::Audio::ControlSystemOutput, true);
  Settings::setValue(Settings::Audio::SystemVolume, 60);
  Settings::setValue(Settings::Audio::SystemBalance, -20);

  ServerConfig config;
  SettingsDialog dialog(nullptr, config);

  auto *group = dialog.findChild<QGroupBox *>(QStringLiteral("groupAudio"));
  auto *source = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioSource"));
  auto *capture = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioCaptureDevice"));
  auto *playback = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioPlaybackDevice"));
  auto *bitrate = dialog.findChild<QSpinBox *>(QStringLiteral("sbAudioBitrate"));
  auto *focused = dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioFocusedOnly"));
  auto *allClients = dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioAllClients"));
  auto *muteWhenNotRouting = dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioMuteWhenNotRouting"));
  auto *allowServerControl = dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioAllowServerControl"));
  auto *streamVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamVolume"));
  auto *streamBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamBalance"));
  auto *muteMode = dialog.findChild<QComboBox *>(QStringLiteral("comboMuteMode"));
  auto *controlSystemOutput = dialog.findChild<QCheckBox *>(QStringLiteral("cbControlSystemOutput"));
  auto *systemVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemVolume"));
  auto *systemBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemBalance"));
  QVERIFY(
      group && source && capture && playback && bitrate && focused && allClients && muteWhenNotRouting &&
      allowServerControl && streamVolume && streamBalance && muteMode && controlSystemOutput && systemVolume &&
      systemBalance
  );

  QVERIFY(group->isChecked());
  QCOMPARE(source->currentData().toString(), QStringLiteral("device"));
  QCOMPARE(capture->currentData().toString(), QStringLiteral("Loopback"));
  QCOMPARE(playback->currentText(), QStringLiteral("Speakers"));
  QCOMPARE(bitrate->value(), 96000);
  QVERIFY(!focused->isChecked());
  QVERIFY(allClients->isChecked());
  QVERIFY(muteWhenNotRouting->isChecked());
  QVERIFY(!allowServerControl->isChecked());
  QCOMPARE(streamVolume->value(), 80);
  QCOMPARE(streamBalance->value(), -25);
  QCOMPARE(muteMode->currentData().toString(), QStringLiteral("apps"));
  QVERIFY(controlSystemOutput->isChecked());
  QVERIFY(systemVolume->isEnabled());
  QCOMPARE(systemVolume->value(), 60);
  QCOMPARE(systemBalance->value(), -20);

  group->setChecked(false);
  source->setCurrentIndex(0);
  capture->setCurrentIndex(0);
  playback->setCurrentText(QStringLiteral("Headphones"));
  bitrate->setValue(48000);
  focused->setChecked(true);
  muteWhenNotRouting->setChecked(false);
  allowServerControl->setChecked(true);
  streamVolume->setValue(70);
  streamBalance->setValue(10);
  muteMode->setCurrentIndex(muteMode->findData(QStringLiteral("off")));
  controlSystemOutput->setChecked(false);
  systemVolume->setValue(40);
  systemBalance->setValue(15);

  auto *buttons = dialog.findChild<QDialogButtonBox *>();
  QVERIFY(buttons != nullptr);
  auto *save = buttons->button(QDialogButtonBox::Save);
  QVERIFY(save != nullptr);
  QVERIFY2(save->isEnabled(), "Save must be enabled when Audio settings change");
  save->click();

  QVERIFY(!Settings::value(Settings::Audio::Enabled).toBool());
  QCOMPARE(Settings::value(Settings::Audio::Source).toString(), QStringLiteral("auto"));
  QVERIFY(Settings::value(Settings::Audio::CaptureDevice).toString().isEmpty());
  QCOMPARE(Settings::value(Settings::Audio::PlaybackDevice).toString(), QStringLiteral("Headphones"));
  QCOMPARE(Settings::value(Settings::Audio::Bitrate).toInt(), 48000);
  QVERIFY(Settings::value(Settings::Audio::FollowFocus).toBool());
  QVERIFY(!Settings::value(Settings::Audio::MuteWhenNotRouting).toBool());
  QVERIFY(Settings::value(Settings::Audio::AllowServerControl).toBool());
  QCOMPARE(Settings::value(Settings::Audio::MuteMode).toString(), QStringLiteral("off"));
  QCOMPARE(Settings::value(Settings::Audio::StreamVolume).toInt(), 70);
  QCOMPARE(Settings::value(Settings::Audio::StreamBalance).toInt(), 10);
  QVERIFY(!Settings::value(Settings::Audio::ControlSystemOutput).toBool());
  QCOMPARE(Settings::value(Settings::Audio::SystemVolume).toInt(), 40);
  QCOMPARE(Settings::value(Settings::Audio::SystemBalance).toInt(), 15);
}

void SettingsDialogTests::audioControlsFollowEnableState()
{
  Settings::setValue(Settings::Audio::Enabled, true);
  Settings::setValue(Settings::Audio::ControlSystemOutput, true);

  ServerConfig config;
  SettingsDialog dialog(nullptr, config);

  auto *group = dialog.findChild<QGroupBox *>(QStringLiteral("groupAudio"));
  auto *source = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioSource"));
  auto *capture = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioCaptureDevice"));
  auto *playback = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioPlaybackDevice"));
  auto *bitrate = dialog.findChild<QSpinBox *>(QStringLiteral("sbAudioBitrate"));
  auto *streaming = dialog.findChild<QGroupBox *>(QStringLiteral("groupAudioStreaming"));
  auto *muteWhenNotRouting = dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioMuteWhenNotRouting"));
  auto *allowServerControl = dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioAllowServerControl"));
  auto *streamVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamVolume"));
  auto *streamBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamBalance"));
  auto *muteMode = dialog.findChild<QComboBox *>(QStringLiteral("comboMuteMode"));
  auto *controlSystemOutput = dialog.findChild<QCheckBox *>(QStringLiteral("cbControlSystemOutput"));
  auto *systemVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemVolume"));
  auto *systemBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemBalance"));
  QVERIFY(
      group && source && capture && playback && bitrate && streaming && muteWhenNotRouting && allowServerControl &&
      streamVolume && streamBalance && muteMode && controlSystemOutput && systemVolume && systemBalance
  );

  QVERIFY(source->isEnabled());
  QVERIFY(capture->isEnabled());
  QVERIFY(playback->isEnabled());
  QVERIFY(bitrate->isEnabled());
  QVERIFY(streaming->isEnabled());
  QVERIFY(muteWhenNotRouting->isEnabled());
  QVERIFY(allowServerControl->isEnabled());
  QVERIFY(streamVolume->isEnabled());
  QVERIFY(streamBalance->isEnabled());
  QVERIFY(muteMode->isEnabled());
  QVERIFY(controlSystemOutput->isEnabled());
  QVERIFY(systemVolume->isEnabled());
  QVERIFY(systemBalance->isEnabled());

  group->setChecked(false);
  QVERIFY(!source->isEnabled());
  QVERIFY(!capture->isEnabled());
  QVERIFY(!playback->isEnabled());
  QVERIFY(!bitrate->isEnabled());
  QVERIFY(!streaming->isEnabled());
  QVERIFY(!muteWhenNotRouting->isEnabled());
  QVERIFY(!allowServerControl->isEnabled());
  QVERIFY(!streamVolume->isEnabled());
  QVERIFY(!streamBalance->isEnabled());
  QVERIFY(!muteMode->isEnabled());
  QVERIFY(!controlSystemOutput->isEnabled());
  QVERIFY(!systemVolume->isEnabled());
  QVERIFY(!systemBalance->isEnabled());

  group->setChecked(true);
  QVERIFY(source->isEnabled());
  QVERIFY(capture->isEnabled());
  QVERIFY(playback->isEnabled());
  QVERIFY(bitrate->isEnabled());
  QVERIFY(streaming->isEnabled());
  QVERIFY(muteWhenNotRouting->isEnabled());
  QVERIFY(allowServerControl->isEnabled());
  QVERIFY(streamVolume->isEnabled());
  QVERIFY(streamBalance->isEnabled());
  QVERIFY(muteMode->isEnabled());
  QVERIFY(controlSystemOutput->isEnabled());
  QVERIFY(systemVolume->isEnabled());
  QVERIFY(systemBalance->isEnabled());

  controlSystemOutput->setChecked(false);
  QVERIFY(source->isEnabled());
  QVERIFY(!systemVolume->isEnabled());
  QVERIFY(!systemBalance->isEnabled());
}

void SettingsDialogTests::audioControlsLoadAndSave()
{
  Settings::setValue(Settings::Audio::Enabled, true);
  Settings::setValue(Settings::Audio::PlaybackDevice, QStringLiteral("Built-in Output"));
  Settings::setValue(Settings::Audio::FollowFocus, true);
  Settings::setValue(Settings::Audio::MuteMode, QStringLiteral("output"));
  Settings::setValue(Settings::Audio::StreamVolume, 65);
  Settings::setValue(Settings::Audio::StreamBalance, -30);
  Settings::setValue(Settings::Audio::ControlSystemOutput, true);
  Settings::setValue(Settings::Audio::SystemVolume, 55);
  Settings::setValue(Settings::Audio::SystemBalance, 25);

  ServerConfig config;
  SettingsDialog dialog(nullptr, config);

  auto *playback = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioPlaybackDevice"));
  auto *focused = dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioFocusedOnly"));
  auto *allClients = dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioAllClients"));
  auto *muteMode = dialog.findChild<QComboBox *>(QStringLiteral("comboMuteMode"));
  auto *streamVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamVolume"));
  auto *streamBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamBalance"));
  auto *controlSystemOutput = dialog.findChild<QCheckBox *>(QStringLiteral("cbControlSystemOutput"));
  auto *systemVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemVolume"));
  auto *systemBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemBalance"));
  QVERIFY(
      playback && focused && allClients && muteMode && streamVolume && streamBalance && controlSystemOutput &&
      systemVolume && systemBalance
  );

  QCOMPARE(playback->currentText(), QStringLiteral("Built-in Output"));
  QVERIFY(focused->isChecked());
  QVERIFY(!allClients->isChecked());
  QCOMPARE(muteMode->currentData().toString(), QStringLiteral("output"));
  QCOMPARE(streamVolume->value(), 65);
  QCOMPARE(streamBalance->value(), -30);
  QVERIFY(controlSystemOutput->isChecked());
  QCOMPARE(systemVolume->value(), 55);
  QCOMPARE(systemBalance->value(), 25);

  playback->setCurrentText(QStringLiteral("USB Headset"));
  allClients->setChecked(true);
  muteMode->setCurrentIndex(muteMode->findData(QStringLiteral("apps")));
  streamVolume->setValue(45);
  streamBalance->setValue(20);
  controlSystemOutput->setChecked(false);
  systemVolume->setValue(35);
  systemBalance->setValue(-10);

  auto *buttons = dialog.findChild<QDialogButtonBox *>();
  QVERIFY(buttons != nullptr);
  auto *save = buttons->button(QDialogButtonBox::Save);
  QVERIFY(save != nullptr);
  QVERIFY(save->isEnabled());
  save->click();

  QCOMPARE(Settings::value(Settings::Audio::PlaybackDevice).toString(), QStringLiteral("USB Headset"));
  QVERIFY(!Settings::value(Settings::Audio::FollowFocus).toBool());
  QCOMPARE(Settings::value(Settings::Audio::MuteMode).toString(), QStringLiteral("apps"));
  QCOMPARE(Settings::value(Settings::Audio::StreamVolume).toInt(), 45);
  QCOMPARE(Settings::value(Settings::Audio::StreamBalance).toInt(), 20);
  QVERIFY(!Settings::value(Settings::Audio::ControlSystemOutput).toBool());
  QCOMPARE(Settings::value(Settings::Audio::SystemVolume).toInt(), 35);
  QCOMPARE(Settings::value(Settings::Audio::SystemBalance).toInt(), -10);
}

void SettingsDialogTests::audioResetRestoresDefaults()
{
  Settings::setValue(Settings::Audio::PlaybackDevice, QStringLiteral("Custom Device"));
  Settings::setValue(Settings::Audio::FollowFocus, false);
  Settings::setValue(Settings::Audio::MuteMode, QStringLiteral("output"));
  Settings::setValue(Settings::Audio::StreamVolume, 42);
  Settings::setValue(Settings::Audio::StreamBalance, -42);
  Settings::setValue(Settings::Audio::ControlSystemOutput, true);
  Settings::setValue(Settings::Audio::SystemVolume, 24);
  Settings::setValue(Settings::Audio::SystemBalance, 42);

  ServerConfig config;
  SettingsDialog dialog(nullptr, config);

  auto *playback = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioPlaybackDevice"));
  auto *focused = dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioFocusedOnly"));
  auto *allClients = dialog.findChild<QRadioButton *>(QStringLiteral("rbAudioAllClients"));
  auto *muteMode = dialog.findChild<QComboBox *>(QStringLiteral("comboMuteMode"));
  auto *streamVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamVolume"));
  auto *streamBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamBalance"));
  auto *controlSystemOutput = dialog.findChild<QCheckBox *>(QStringLiteral("cbControlSystemOutput"));
  auto *systemVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemVolume"));
  auto *systemBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemBalance"));
  QVERIFY(
      playback && focused && allClients && muteMode && streamVolume && streamBalance && controlSystemOutput &&
      systemVolume && systemBalance
  );

  auto *buttons = dialog.findChild<QDialogButtonBox *>();
  QVERIFY(buttons != nullptr);
  auto *restoreDefaults = buttons->button(QDialogButtonBox::RestoreDefaults);
  QVERIFY(restoreDefaults != nullptr);
  QVERIFY(restoreDefaults->isEnabled());
  restoreDefaults->click();

  QCOMPARE(playback->currentText(), Settings::defaultValue(Settings::Audio::PlaybackDevice).toString());
  QCOMPARE(focused->isChecked(), Settings::defaultValue(Settings::Audio::FollowFocus).toBool());
  QCOMPARE(allClients->isChecked(), !Settings::defaultValue(Settings::Audio::FollowFocus).toBool());
  QCOMPARE(muteMode->currentData().toString(), Settings::defaultValue(Settings::Audio::MuteMode).toString());
  QCOMPARE(streamVolume->value(), Settings::defaultValue(Settings::Audio::StreamVolume).toInt());
  QCOMPARE(streamBalance->value(), Settings::defaultValue(Settings::Audio::StreamBalance).toInt());
  QCOMPARE(controlSystemOutput->isChecked(), Settings::defaultValue(Settings::Audio::ControlSystemOutput).toBool());
  QCOMPARE(systemVolume->value(), Settings::defaultValue(Settings::Audio::SystemVolume).toInt());
  QCOMPARE(systemBalance->value(), Settings::defaultValue(Settings::Audio::SystemBalance).toInt());
}

void SettingsDialogTests::audioModifiedIsDetected()
{
  Settings::setValue(Settings::Audio::Enabled, true);
  Settings::setValue(Settings::Audio::MuteMode, QStringLiteral("off"));
  Settings::setValue(Settings::Audio::StreamVolume, 100);
  Settings::setValue(Settings::Audio::StreamBalance, 0);
  Settings::setValue(Settings::Audio::ControlSystemOutput, false);
  Settings::setValue(Settings::Audio::SystemVolume, 100);
  Settings::setValue(Settings::Audio::SystemBalance, 0);

  ServerConfig config;
  SettingsDialog dialog(nullptr, config);

  auto *muteMode = dialog.findChild<QComboBox *>(QStringLiteral("comboMuteMode"));
  auto *streamVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamVolume"));
  auto *streamBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbStreamBalance"));
  auto *controlSystemOutput = dialog.findChild<QCheckBox *>(QStringLiteral("cbControlSystemOutput"));
  auto *muteWhenNotRouting = dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioMuteWhenNotRouting"));
  auto *allowServerControl = dialog.findChild<QCheckBox *>(QStringLiteral("cbAudioAllowServerControl"));
  auto *systemVolume = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemVolume"));
  auto *systemBalance = dialog.findChild<QSpinBox *>(QStringLiteral("sbSystemBalance"));
  QVERIFY(
      muteMode && streamVolume && streamBalance && controlSystemOutput && muteWhenNotRouting &&
      allowServerControl && systemVolume && systemBalance
  );

  auto *buttons = dialog.findChild<QDialogButtonBox *>();
  QVERIFY(buttons != nullptr);
  auto *save = buttons->button(QDialogButtonBox::Save);
  QVERIFY(save != nullptr);
  QVERIFY(!save->isEnabled());

  const int originalMuteIndex = muteMode->currentIndex();
  muteMode->setCurrentIndex((originalMuteIndex + 1) % muteMode->count());
  QVERIFY(save->isEnabled());
  muteMode->setCurrentIndex(originalMuteIndex);
  QVERIFY(!save->isEnabled());

  streamVolume->setValue(99);
  QVERIFY(save->isEnabled());
  streamVolume->setValue(100);
  QVERIFY(!save->isEnabled());

  streamBalance->setValue(1);
  QVERIFY(save->isEnabled());
  streamBalance->setValue(0);
  QVERIFY(!save->isEnabled());

  controlSystemOutput->setChecked(true);
  QVERIFY(save->isEnabled());
  controlSystemOutput->setChecked(false);
  QVERIFY(!save->isEnabled());

  muteWhenNotRouting->setChecked(!muteWhenNotRouting->isChecked());
  QVERIFY(save->isEnabled());
  muteWhenNotRouting->setChecked(!muteWhenNotRouting->isChecked());
  QVERIFY(!save->isEnabled());

  allowServerControl->setChecked(!allowServerControl->isChecked());
  QVERIFY(save->isEnabled());
  allowServerControl->setChecked(!allowServerControl->isChecked());
  QVERIFY(!save->isEnabled());

  systemVolume->setValue(99);
  QVERIFY(save->isEnabled());
  systemVolume->setValue(100);
  QVERIFY(!save->isEnabled());

  systemBalance->setValue(1);
  QVERIFY(save->isEnabled());
  systemBalance->setValue(0);
  QVERIFY(!save->isEnabled());
}

void SettingsDialogTests::audioCaptureDeviceSelection()
{
  // A device the machine no longer enumerates must survive a load/save cycle
  // instead of being silently replaced by the default entry.
  Settings::setValue(Settings::Audio::Enabled, true);
  Settings::setValue(Settings::Audio::Source, QStringLiteral("device"));
  Settings::setValue(Settings::Audio::CaptureDevice, QStringLiteral("Missing Loopback"));

  ServerConfig config;
  SettingsDialog dialog(nullptr, config);

  auto *capture = dialog.findChild<QComboBox *>(QStringLiteral("comboAudioCaptureDevice"));
  QVERIFY(capture != nullptr);
  QCOMPARE(capture->itemData(0).toString(), QString());
  QCOMPARE(capture->currentData().toString(), QStringLiteral("Missing Loopback"));

  capture->setCurrentIndex(0);
  QCOMPARE(capture->currentData().toString(), QString());

  auto *buttons = dialog.findChild<QDialogButtonBox *>();
  QVERIFY(buttons != nullptr);
  auto *save = buttons->button(QDialogButtonBox::Save);
  QVERIFY(save != nullptr);
  QVERIFY(save->isEnabled());
  save->click();

  QVERIFY(Settings::value(Settings::Audio::CaptureDevice).toString().isEmpty());
}

QTEST_MAIN(SettingsDialogTests)
