/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstdint>

namespace deskflow::audio {

//! Applies linear volume and stereo balance to interleaved 16-bit PCM frames.
class AudioPcmMixer
{
public:
  //! Set the gain in percent, from 0 (silence) to 100 (unity).
  void setVolume(int volume);

  //! Set the balance, from -100 (left only) to 100 (right only).
  void setBalance(int balance);

  //! Mix `sampleCount` interleaved stereo samples in place.
  void mix(int16_t *samples, int sampleCount) const;

private:
  int m_volume = 100;
  int m_balance = 0;
};

} // namespace deskflow::audio
