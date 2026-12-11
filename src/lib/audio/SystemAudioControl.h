/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "AudioConfig.h"
#include "AudioStateStore.h"

#include <QString>

#include <memory>

namespace deskflow::audio {

//! Applies mute modes and system output settings on the server machine.
class SystemAudioControl
{
public:
  explicit SystemAudioControl(QString stateFile = AudioStateStore::defaultStateFile());
  ~SystemAudioControl();

  SystemAudioControl(const SystemAudioControl &) = delete;
  SystemAudioControl &operator=(const SystemAudioControl &) = delete;

  //! Re-apply state left behind by a run that did not exit cleanly.
  void recover();

  //! Apply a mute mode. Restores any previous change first. Returns false when
  //! the platform backend is unavailable or the operation fails.
  bool applyMute(MuteMode mode, const QString &deviceName);

  //! Apply system output volume and balance. Returns false when unavailable.
  bool applyOutput(int volume, int balance, const QString &deviceName);

  //! Undo the last successful change and remove the persisted state.
  void restore();

  //! The mode this platform can actually apply (macOS maps Apps to Output).
  static MuteMode effectiveMode(MuteMode mode);

private:
  class Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace deskflow::audio
