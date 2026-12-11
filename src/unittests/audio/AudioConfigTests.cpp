/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioConfigTests.h"

#include "audio/AudioConfig.h"

#include "common/Settings.h"

#include <QtTest/QtTest>

void AudioConfigTests::defaultsAreEnabledAndAuto()
{
  using namespace deskflow::audio;

  const auto config = defaultConfig();
  QVERIFY(config.enabled);
  QVERIFY(config.followFocus);
  QCOMPARE(config.captureSource, CaptureSource::Auto);
  QCOMPARE(config.bitrate, 64000);
  QVERIFY(config.captureDevice.isEmpty());
  QVERIFY(config.playbackDevice.isEmpty());
}

void AudioConfigTests::parsesCaptureSources()
{
  using namespace deskflow::audio;

  CaptureSource source = CaptureSource::Device;
  QVERIFY(captureSourceFromString(QStringLiteral("auto"), source));
  QCOMPARE(source, CaptureSource::Auto);

  QVERIFY(captureSourceFromString(QStringLiteral("SYSTEM"), source));
  QCOMPARE(source, CaptureSource::SystemAudio);

  QVERIFY(captureSourceFromString(QStringLiteral("loopback"), source));
  QCOMPARE(source, CaptureSource::SystemAudio);

  QVERIFY(captureSourceFromString(QStringLiteral("mic"), source));
  QCOMPARE(source, CaptureSource::Microphone);

  QVERIFY(captureSourceFromString(QStringLiteral("device"), source));
  QCOMPARE(source, CaptureSource::Device);

  QVERIFY(!captureSourceFromString(QStringLiteral("garbage"), source));
  QCOMPARE(captureSourceToString(CaptureSource::Microphone), QStringLiteral("microphone"));
}

void AudioConfigTests::environmentOverridesDefaults()
{
  using namespace deskflow::audio;

  qputenv("DESKFLOW_AUDIO_ENABLED", "0");
  qputenv("DESKFLOW_AUDIO_FOLLOW_FOCUS", "0");
  qputenv("DESKFLOW_AUDIO_BITRATE", "96000");
  qputenv("DESKFLOW_AUDIO_SOURCE", "microphone");
  qputenv("DESKFLOW_AUDIO_DEVICE", "Headset");
  qputenv("DESKFLOW_AUDIO_PLAYBACK_DEVICE", "Speakers");

  auto config = defaultConfig();
  applyEnvironment(config);

  QVERIFY(!config.enabled);
  QVERIFY(!config.followFocus);
  QCOMPARE(config.bitrate, 96000);
  QCOMPARE(config.captureSource, CaptureSource::Microphone);
  QCOMPARE(config.captureDevice, QStringLiteral("Headset"));
  QCOMPARE(config.playbackDevice, QStringLiteral("Speakers"));

  qunsetenv("DESKFLOW_AUDIO_ENABLED");
  qunsetenv("DESKFLOW_AUDIO_FOLLOW_FOCUS");
  qunsetenv("DESKFLOW_AUDIO_BITRATE");
  qunsetenv("DESKFLOW_AUDIO_SOURCE");
  qunsetenv("DESKFLOW_AUDIO_DEVICE");
  qunsetenv("DESKFLOW_AUDIO_PLAYBACK_DEVICE");
}

void AudioConfigTests::invalidEnvironmentSourceIsIgnored()
{
  using namespace deskflow::audio;

  qputenv("DESKFLOW_AUDIO_SOURCE", "unknown");

  auto config = defaultConfig();
  config.captureSource = CaptureSource::SystemAudio;
  applyEnvironment(config);
  QCOMPARE(config.captureSource, CaptureSource::SystemAudio);

  qunsetenv("DESKFLOW_AUDIO_SOURCE");
}

void AudioConfigTests::defaultsIncludeControls()
{
  using namespace deskflow::audio;
  const auto config = defaultConfig();
  QCOMPARE(config.muteMode, MuteMode::Off);
  QCOMPARE(config.streamVolume, 100);
  QCOMPARE(config.streamBalance, 0);
  QVERIFY(!config.controlSystemOutput);
  QCOMPARE(config.systemVolume, 100);
  QCOMPARE(config.systemBalance, 0);
}

void AudioConfigTests::parsesMuteModes()
{
  using namespace deskflow::audio;
  MuteMode mode = MuteMode::Output;
  QVERIFY(muteModeFromString(QStringLiteral("OFF"), mode));
  QCOMPARE(mode, MuteMode::Off);
  QVERIFY(muteModeFromString(QStringLiteral("apps"), mode));
  QCOMPARE(mode, MuteMode::Apps);
  QVERIFY(muteModeFromString(QStringLiteral("output"), mode));
  QCOMPARE(mode, MuteMode::Output);
  QVERIFY(!muteModeFromString(QStringLiteral("garbage"), mode));
  QCOMPARE(muteModeToString(MuteMode::Apps), QStringLiteral("apps"));
}

void AudioConfigTests::readsNewSettings()
{
  using namespace deskflow::audio;
  Settings::setValue(Settings::Audio::MuteMode, QStringLiteral("output"));
  Settings::setValue(Settings::Audio::StreamVolume, 42);
  Settings::setValue(Settings::Audio::StreamBalance, -77);
  Settings::setValue(Settings::Audio::ControlSystemOutput, true);
  Settings::setValue(Settings::Audio::SystemVolume, 63);
  Settings::setValue(Settings::Audio::SystemBalance, 15);

  const auto config = loadConfig();
  QCOMPARE(config.muteMode, MuteMode::Output);
  QCOMPARE(config.streamVolume, 42);
  QCOMPARE(config.streamBalance, -77);
  QVERIFY(config.controlSystemOutput);
  QCOMPARE(config.systemVolume, 63);
  QCOMPARE(config.systemBalance, 15);

  Settings::restoreDefaultSettings();
}

void AudioConfigTests::readsNewEnvironmentOverrides()
{
  using namespace deskflow::audio;
  qputenv("DESKFLOW_AUDIO_MUTE_MODE", "apps");
  qputenv("DESKFLOW_AUDIO_STREAM_VOLUME", "35");
  qputenv("DESKFLOW_AUDIO_STREAM_BALANCE", "-60");
  qputenv("DESKFLOW_AUDIO_CONTROL_SYSTEM_OUTPUT", "1");
  qputenv("DESKFLOW_AUDIO_SYSTEM_VOLUME", "71");
  qputenv("DESKFLOW_AUDIO_SYSTEM_BALANCE", "40");

  auto config = defaultConfig();
  applyEnvironment(config);

  QCOMPARE(config.muteMode, MuteMode::Apps);
  QCOMPARE(config.streamVolume, 35);
  QCOMPARE(config.streamBalance, -60);
  QVERIFY(config.controlSystemOutput);
  QCOMPARE(config.systemVolume, 71);
  QCOMPARE(config.systemBalance, 40);

  qunsetenv("DESKFLOW_AUDIO_MUTE_MODE");
  qunsetenv("DESKFLOW_AUDIO_STREAM_VOLUME");
  qunsetenv("DESKFLOW_AUDIO_STREAM_BALANCE");
  qunsetenv("DESKFLOW_AUDIO_CONTROL_SYSTEM_OUTPUT");
  qunsetenv("DESKFLOW_AUDIO_SYSTEM_VOLUME");
  qunsetenv("DESKFLOW_AUDIO_SYSTEM_BALANCE");
}

void AudioConfigTests::clampsInvalidControlValues()
{
  using namespace deskflow::audio;
  Settings::setValue(Settings::Audio::MuteMode, QStringLiteral("nonsense"));
  Settings::setValue(Settings::Audio::StreamVolume, 500);
  Settings::setValue(Settings::Audio::StreamBalance, -400);
  Settings::setValue(Settings::Audio::SystemVolume, -5);
  Settings::setValue(Settings::Audio::SystemBalance, 400);

  const auto config = loadConfig();
  QCOMPARE(config.muteMode, MuteMode::Off);
  QCOMPARE(config.streamVolume, 100);
  QCOMPARE(config.streamBalance, 0);
  QCOMPARE(config.systemVolume, 100);
  QCOMPARE(config.systemBalance, 0);

  Settings::restoreDefaultSettings();

  qputenv("DESKFLOW_AUDIO_STREAM_VOLUME", "250");
  auto overridden = defaultConfig();
  applyEnvironment(overridden);
  QCOMPARE(overridden.streamVolume, 100);
  qunsetenv("DESKFLOW_AUDIO_STREAM_VOLUME");
}

QTEST_MAIN(AudioConfigTests)
