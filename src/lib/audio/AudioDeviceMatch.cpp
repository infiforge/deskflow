/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioDeviceMatch.h"

#include <QLatin1String>

namespace deskflow::audio {

namespace {

//! Substrings used by monitor sources and virtual loopback drivers. Every
//! platform names its loopback device with one of these.
constexpr const char *kLoopbackMarkers[] = {
    "monitor",        "loopback",       "blackhole",     "soundflower", "vb-audio",
    "vb-cable",       "cable output",   "stereo mix",    "what u hear", "what you hear",
    "aggregate",      "multi-output",   "virtual",
};

} // namespace

bool looksLikeLoopbackDevice(const QString &name)
{
  const auto value = name.toLower();
  for (const auto *marker : kLoopbackMarkers) {
    if (value.contains(QLatin1String(marker))) {
      return true;
    }
  }
  return false;
}

bool hasLoopbackDevice(const QStringList &deviceNames)
{
  for (const auto &name : deviceNames) {
    if (looksLikeLoopbackDevice(name)) {
      return true;
    }
  }
  return false;
}

QString systemAudioSetupHint()
{
#if defined(Q_OS_MACOS)
  return QStringLiteral(
      "macOS has no built-in loopback device. Install BlackHole from existential.audio/blackhole, then set "
      "BlackHole as the output device, or add it to a Multi-Output Device so you still hear audio locally."
  );
#elif defined(Q_OS_WIN)
  return QStringLiteral(
      "No active playback device was found. Connect or enable a playback device in Sound settings, or install a "
      "virtual device such as VB-CABLE and set it as the default output."
  );
#elif defined(Q_OS_LINUX)
  return QStringLiteral(
      "No monitor source was found. PipeWire and PulseAudio expose a monitor of each output; check that an output "
      "device is active with \"pactl list short sinks\"."
  );
#else
  return QStringLiteral(
      "Install a virtual loopback device such as BlackHole, Soundflower, or VB-CABLE and select it as the "
      "capture device."
  );
#endif
}

} // namespace deskflow::audio
