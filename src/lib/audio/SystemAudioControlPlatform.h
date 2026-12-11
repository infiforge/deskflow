/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "AudioConfig.h"
#include "AudioStateStore.h"

#include <QString>

namespace deskflow::audio::platform {

//! Snapshot of what a backend changed, used to restore it later.
struct BackendState
{
  bool otherAppsMuted = false;
  bool outputMuted = false;
  QString deviceName;
  QString deviceId;
  bool previousOutputMuted = false;
  QList<AudioSessionState> sessions;
};

//! Mute every audio session except the current process. Returns false on failure.
bool muteOtherApps(const QString &deviceName, BackendState &state);

//! Undo a previous muteOtherApps() call.
void unmuteOtherApps(const BackendState &state);

//! Mute or unmute the selected playback device. Returns false on failure.
bool setOutputMuted(bool muted, const QString &deviceName, BackendState &state);

//! Set output volume and balance, 0-100 and -100..100. Returns false on failure.
bool setOutputVolume(int volume, int balance, const QString &deviceName);

//! Return the mode the platform can actually apply. macOS maps Apps to Output.
MuteMode effectiveMode(MuteMode mode);

} // namespace deskflow::audio::platform
