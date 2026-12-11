/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioDeviceMatchTests.h"

#include "audio/AudioDeviceMatch.h"

#include <QtTest/QtTest>

void AudioDeviceMatchTests::matchesMonitorSources()
{
  using namespace deskflow::audio;

  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("Monitor of Built-in Audio Analog Stereo")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("alsa_output.pci-0000_00_1f.3.analog-stereo.monitor")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("Stereo Mix (Realtek(R) Audio)")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("What U Hear (Sound Blaster)")));
}

void AudioDeviceMatchTests::matchesVirtualLoopbackDrivers()
{
  using namespace deskflow::audio;

  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("BlackHole 2ch")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("BlackHole 16ch")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("Soundflower (2ch)")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("Loopback Audio")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("CABLE Output (VB-Audio Virtual Cable)")));
  QVERIFY(looksLikeLoopbackDevice(QStringLiteral("VB-Audio Point")));
}

void AudioDeviceMatchTests::rejectsOrdinaryInputDevices()
{
  using namespace deskflow::audio;

  QVERIFY(!looksLikeLoopbackDevice(QStringLiteral("Microphone (Realtek(R) Audio)")));
  QVERIFY(!looksLikeLoopbackDevice(QStringLiteral("Headset Microphone (oraimo Necklace Lite)")));
  QVERIFY(!looksLikeLoopbackDevice(QStringLiteral("Built-in Microphone")));
  QVERIFY(!looksLikeLoopbackDevice(QStringLiteral("MacBook Pro Microphone")));
  QVERIFY(!looksLikeLoopbackDevice(QStringLiteral("Line In (Realtek(R) Audio)")));
}

void AudioDeviceMatchTests::ignoresEmptyNames()
{
  using namespace deskflow::audio;

  QVERIFY(!looksLikeLoopbackDevice(QString()));
  QVERIFY(!looksLikeLoopbackDevice(QStringLiteral("   ")));
}

void AudioDeviceMatchTests::detectsLoopbackInList()
{
  using namespace deskflow::audio;

  const QStringList microphoneOnly = {
      QStringLiteral("Microphone (Realtek(R) Audio)"), QStringLiteral("Line In (Realtek(R) Audio)")
  };
  QVERIFY(!hasLoopbackDevice(microphoneOnly));
  QVERIFY(!hasLoopbackDevice({}));

  const QStringList withBlackHole = {
      QStringLiteral("MacBook Pro Microphone"), QStringLiteral("BlackHole 2ch")
  };
  QVERIFY(hasLoopbackDevice(withBlackHole));
}

void AudioDeviceMatchTests::setupHintIsActionable()
{
  using namespace deskflow::audio;

  const auto hint = systemAudioSetupHint();
  QVERIFY(!hint.isEmpty());
  // The hint has to name a device the user can install or enable, otherwise it
  // does not tell them how to fix the failure it is printed for.
  QVERIFY(
      hint.contains(QStringLiteral("BlackHole")) || hint.contains(QStringLiteral("monitor")) ||
      hint.contains(QStringLiteral("VB-CABLE")) || hint.contains(QStringLiteral("playback device"))
  );
}

QTEST_MAIN(AudioDeviceMatchTests)
