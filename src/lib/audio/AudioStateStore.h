/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "AudioConfig.h"

#include <QList>
#include <QString>

namespace deskflow::audio {

//! One audio session that the server muted, with its state before the change.
struct AudioSessionState
{
  QString id;
  bool wasMuted = false;
};

//! The mute state saved before the server changes system audio.
struct MuteState
{
  bool active = false;
  MuteMode mode = MuteMode::Off;
  QString deviceName;
  QString deviceId;
  bool backendAppsMuted = false;
  bool backendOutputMuted = false;
  bool previousOutputMuted = false;
  QList<AudioSessionState> sessions;
};

//! Reads and writes mute state atomically so a crash cannot leave audio stuck muted.
class AudioStateStore
{
public:
  explicit AudioStateStore(QString filePath);

  //! Return a platform-appropriate default state-file path.
  static QString defaultStateFile();

  //! Read state, ignoring malformed, unknown-version, or stale files.
  MuteState load() const;

  //! Atomically write state. Returns false when the file cannot be written.
  bool save(const MuteState &state) const;

  //! Remove the state file.
  void clear() const;

private:
  QString m_filePath;
};

} // namespace deskflow::audio
