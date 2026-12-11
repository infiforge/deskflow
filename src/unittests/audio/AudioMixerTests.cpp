/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioMixerTests.h"

#include "audio/AudioPcmMixer.h"

#include <QtTest/QtTest>

#include <array>
#include <cstdint>

void AudioMixerTests::unityGainLeavesPcmUnchanged()
{
  deskflow::audio::AudioPcmMixer mixer;
  std::array<int16_t, 4> pcm = {10000, -10000, 32767, -32768};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(10000));
  QCOMPARE(pcm[1], static_cast<int16_t>(-10000));
  QCOMPARE(pcm[2], static_cast<int16_t>(32767));
  QCOMPARE(pcm[3], static_cast<int16_t>(-32768));
}

void AudioMixerTests::zeroVolumeIsSilence()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setVolume(0);
  std::array<int16_t, 4> pcm = {10000, -10000, 32000, -32000};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  for (const auto sample : pcm) {
    QCOMPARE(sample, static_cast<int16_t>(0));
  }
}

void AudioMixerTests::fullLeftBalanceMutesRight()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setBalance(-100);
  std::array<int16_t, 4> pcm = {8000, 8000, 8000, 8000};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(8000));
  QCOMPARE(pcm[1], static_cast<int16_t>(0));
  QCOMPARE(pcm[2], static_cast<int16_t>(8000));
  QCOMPARE(pcm[3], static_cast<int16_t>(0));
}

void AudioMixerTests::fullRightBalanceMutesLeft()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setBalance(100);
  std::array<int16_t, 4> pcm = {8000, 8000, 8000, 8000};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(0));
  QCOMPARE(pcm[1], static_cast<int16_t>(8000));
  QCOMPARE(pcm[2], static_cast<int16_t>(0));
  QCOMPARE(pcm[3], static_cast<int16_t>(8000));
}

void AudioMixerTests::halfVolumeHalvesSamples()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setVolume(50);
  std::array<int16_t, 2> pcm = {10000, -10000};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(5000));
  QCOMPARE(pcm[1], static_cast<int16_t>(-5000));
}

void AudioMixerTests::centerBalanceIsEven()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setBalance(0);
  std::array<int16_t, 2> pcm = {10000, 10001};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(10000));
  QCOMPARE(pcm[1], static_cast<int16_t>(10001));
}

void AudioMixerTests::neverAmplifies()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setVolume(100);
  mixer.setBalance(0);
  std::array<int16_t, 2> pcm = {32767, -32768};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(32767));
  QCOMPARE(pcm[1], static_cast<int16_t>(-32768));
}

void AudioMixerTests::oddSampleCountLeavesLastSample()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setVolume(50);
  std::array<int16_t, 3> pcm = {10000, 10000, 10000};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(5000));
  QCOMPARE(pcm[1], static_cast<int16_t>(5000));
  QCOMPARE(pcm[2], static_cast<int16_t>(10000));
}

void AudioMixerTests::outOfRangeValuesAreClamped()
{
  deskflow::audio::AudioPcmMixer mixer;
  mixer.setVolume(500);
  mixer.setBalance(-500);
  std::array<int16_t, 2> pcm = {10000, 10000};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(10000));
  QCOMPARE(pcm[1], static_cast<int16_t>(0));

  mixer.setVolume(-5);
  mixer.setBalance(500);
  pcm = {10000, 10000};
  mixer.mix(pcm.data(), static_cast<int>(pcm.size()));
  QCOMPARE(pcm[0], static_cast<int16_t>(0));
  QCOMPARE(pcm[1], static_cast<int16_t>(0));
}

QTEST_MAIN(AudioMixerTests)
