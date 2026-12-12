/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QString>

namespace deskflow::audio {

//! Where a client captures the audio it forwards to the server.
enum class CaptureSource
{
  Auto,        //!< Capture system audio using the best available platform backend.
  SystemAudio, //!< Capture the system output (WASAPI loopback, PulseAudio monitor, etc.).
  Microphone,  //!< Capture the platform default input device.
  Device       //!< Capture a named input device.
};

//! What to mute on the server when forwarded audio arrives.
enum class MuteMode
{
  Off,   //!< Leave server audio untouched.
  Apps,  //!< Mute other server apps, keeping forwarded audio audible.
  Output //!< Mute the selected playback device, including forwarded audio.
};

//! Return the stable settings string for a mute mode.
QString muteModeToString(MuteMode mode);

//! Parse a mute mode string. Returns false for unknown values.
bool muteModeFromString(const QString &text, MuteMode &mode);

//! User-configurable audio forwarding behaviour.
struct Config
{
  //! Whether audio forwarding is enabled at all.
  bool enabled = true;

  //! What the client should capture.
  CaptureSource captureSource = CaptureSource::Auto;

  //! Input device name used when captureSource is Device. May also select a
  //! specific system-audio monitor on platforms that support it.
  QString captureDevice;

  //! Output device name on the server. Empty selects the platform default.
  QString playbackDevice;

  //! Opus encoder bitrate in bits per second.
  int bitrate = 64000;

  //! When true, only the focused client forwards audio. When false, every
  //! connected client forwards audio and the server plays the most recent
  //! packets it receives.
  bool followFocus = true;

  //! Client only: mute this computer's audio output while it is not forwarding
  //! audio to the server, so audio is not heard twice. The server can override
  //! this through the audio policy.
  bool muteWhenNotRouting = false;

  //! Client only: accept the audio policy sent by the server. When false, the
  //! client keeps its own settings and tells the server it declined.
  bool allowServerControl = true;

  //! What to mute on the server when forwarded audio arrives.
  MuteMode muteMode = MuteMode::Off;

  //! Gain applied to the forwarded PCM stream, 0-100.
  int streamVolume = 100;

  //! Stereo balance applied to the forwarded PCM stream, -100 to 100.
  int streamBalance = 0;

  //! Allow system volume/balance keys to change the server output device.
  bool controlSystemOutput = false;

  //! System output volume on the server, 0-100.
  int systemVolume = 100;

  //! System output balance on the server, -100 to 100.
  int systemBalance = 0;
};

//! Return the stable settings string for a capture source.
QString captureSourceToString(CaptureSource source);

//! Parse a capture source string. Returns false for unknown values.
bool captureSourceFromString(const QString &text, CaptureSource &source);

//! Return the built-in defaults, without reading settings or the environment.
Config defaultConfig();

//! Override fields from DESKFLOW_AUDIO_* environment variables when present.
void applyEnvironment(Config &config);

//! Load the configuration from Deskflow settings, then apply environment
//! overrides. Environment variables always take precedence.
Config loadConfig();

} // namespace deskflow::audio
