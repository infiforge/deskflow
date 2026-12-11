/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioPcmMixer.h"

#include <algorithm>

namespace deskflow::audio {

void AudioPcmMixer::setVolume(int volume)
{
  m_volume = std::clamp(volume, 0, 100);
}

void AudioPcmMixer::setBalance(int balance)
{
  m_balance = std::clamp(balance, -100, 100);
}

void AudioPcmMixer::mix(int16_t *samples, int sampleCount) const
{
  if (samples == nullptr || sampleCount <= 1) {
    return;
  }

  const int volume = std::clamp(m_volume, 0, 100);
  const int balance = std::clamp(m_balance, -100, 100);

  // Integer gains in 0..10000 so unity is exact and no sample is amplified.
  const int leftGain = volume * (balance > 0 ? 100 - balance : 100);
  const int rightGain = volume * (balance < 0 ? 100 + balance : 100);

  for (int i = 0; i + 1 < sampleCount; i += 2) {
    samples[i] = static_cast<int16_t>((static_cast<int>(samples[i]) * leftGain) / 10000);
    samples[i + 1] = static_cast<int16_t>((static_cast<int>(samples[i + 1]) * rightGain) / 10000);
  }
}

} // namespace deskflow::audio
