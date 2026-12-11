/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioStateStoreTests.h"

#include "audio/AudioStateStore.h"
#include "audio/SystemAudioControl.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

void AudioStateStoreTests::writesAndReadsState()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const auto path = QDir(dir.path()).filePath(QStringLiteral("audio.state"));

  deskflow::audio::MuteState saved;
  saved.active = true;
  saved.mode = deskflow::audio::MuteMode::Apps;
  saved.deviceName = QStringLiteral("analog-stereo");
  saved.deviceId = QStringLiteral("alsa_output.pci-0000_00_1f.3.analog-stereo");
  saved.backendAppsMuted = true;
  saved.previousOutputMuted = true;
  deskflow::audio::AudioSessionState session;
  session.id = QStringLiteral("42");
  session.wasMuted = true;
  saved.sessions.append(session);
  QVERIFY(deskflow::audio::AudioStateStore(path).save(saved));

  const auto loaded = deskflow::audio::AudioStateStore(path).load();
  QVERIFY(loaded.active);
  QCOMPARE(loaded.mode, deskflow::audio::MuteMode::Apps);
  QCOMPARE(loaded.deviceName, QStringLiteral("analog-stereo"));
  QCOMPARE(loaded.deviceId, QStringLiteral("alsa_output.pci-0000_00_1f.3.analog-stereo"));
  QVERIFY(loaded.backendAppsMuted);
  QVERIFY(!loaded.backendOutputMuted);
  QVERIFY(loaded.previousOutputMuted);
  QCOMPARE(loaded.sessions.size(), 1);
  QCOMPARE(loaded.sessions.at(0).id, QStringLiteral("42"));
  QVERIFY(loaded.sessions.at(0).wasMuted);
}

void AudioStateStoreTests::ignoresMalformedState()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const auto path = QDir(dir.path()).filePath(QStringLiteral("audio.state"));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("not json");
  file.close();

  QVERIFY(!deskflow::audio::AudioStateStore(path).load().active);
}

void AudioStateStoreTests::ignoresStaleState()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const auto path = QDir(dir.path()).filePath(QStringLiteral("audio.state"));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(
      "{\"version\":1,\"active\":true,\"mode\":\"apps\",\"device\":\"x\","
      "\"backendAppsMuted\":false,\"backendOutputMuted\":false,\"timestamp\":1}"
  );
  file.close();

  QVERIFY(!deskflow::audio::AudioStateStore(path).load().active);
}

void AudioStateStoreTests::clearRemovesState()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const auto path = QDir(dir.path()).filePath(QStringLiteral("audio.state"));
  deskflow::audio::MuteState state;
  state.active = true;
  QVERIFY(deskflow::audio::AudioStateStore(path).save(state));
  QVERIFY(QFile::exists(path));
  deskflow::audio::AudioStateStore(path).clear();
  QVERIFY(!QFile::exists(path));
}

void AudioStateStoreTests::effectiveModeMatchesPlatform()
{
#ifdef Q_OS_MACOS
  QCOMPARE(
      deskflow::audio::SystemAudioControl::effectiveMode(deskflow::audio::MuteMode::Apps),
      deskflow::audio::MuteMode::Output
  );
#else
  QCOMPARE(
      deskflow::audio::SystemAudioControl::effectiveMode(deskflow::audio::MuteMode::Apps),
      deskflow::audio::MuteMode::Apps
  );
#endif
  QCOMPARE(
      deskflow::audio::SystemAudioControl::effectiveMode(deskflow::audio::MuteMode::Off),
      deskflow::audio::MuteMode::Off
  );
}

QTEST_MAIN(AudioStateStoreTests)
