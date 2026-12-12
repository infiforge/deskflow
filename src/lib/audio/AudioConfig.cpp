/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioConfig.h"

#include "common/Settings.h"

#include <QtGlobal>

namespace deskflow::audio {

namespace {

bool environmentBool(const char *name, bool &value)
{
  bool ok = false;
  const int raw = qEnvironmentVariableIntValue(name, &ok);
  if (!ok) {
    return false;
  }
  value = (raw != 0);
  return true;
}

bool environmentInt(const char *name, int &value)
{
  bool ok = false;
  const int raw = qEnvironmentVariableIntValue(name, &ok);
  if (!ok) {
    return false;
  }
  value = raw;
  return true;
}

bool environmentString(const char *name, QString &value)
{
  if (!qEnvironmentVariableIsSet(name)) {
    return false;
  }
  value = QString::fromLocal8Bit(qgetenv(name).constData());
  return true;
}

int boundedInt(const QVariant &value, int fallback, int min, int max)
{
  bool ok = false;
  const int raw = value.toInt(&ok);
  if (!ok || raw < min || raw > max) {
    return fallback;
  }
  return raw;
}

int boundedEnvInt(const char *name, int fallback, int min, int max)
{
  int raw = fallback;
  if (!environmentInt(name, raw)) {
    return fallback;
  }
  return qBound(min, raw, max);
}

} // namespace

QString captureSourceToString(CaptureSource source)
{
  switch (source) {
  case CaptureSource::Auto:
    return QStringLiteral("auto");
  case CaptureSource::SystemAudio:
    return QStringLiteral("system");
  case CaptureSource::Microphone:
    return QStringLiteral("microphone");
  case CaptureSource::Device:
    return QStringLiteral("device");
  }
  return QStringLiteral("auto");
}

bool captureSourceFromString(const QString &text, CaptureSource &source)
{
  const auto value = text.trimmed().toLower();
  if (value.isEmpty() || value == QStringLiteral("auto")) {
    source = CaptureSource::Auto;
  } else if (value == QStringLiteral("system") || value == QStringLiteral("systemaudio") ||
             value == QStringLiteral("loopback") || value == QStringLiteral("speakers")) {
    source = CaptureSource::SystemAudio;
  } else if (value == QStringLiteral("microphone") || value == QStringLiteral("mic") ||
             value == QStringLiteral("input")) {
    source = CaptureSource::Microphone;
  } else if (value == QStringLiteral("device")) {
    source = CaptureSource::Device;
  } else {
    return false;
  }
  return true;
}

QString muteModeToString(MuteMode mode)
{
  switch (mode) {
  case MuteMode::Off:
    return QStringLiteral("off");
  case MuteMode::Apps:
    return QStringLiteral("apps");
  case MuteMode::Output:
    return QStringLiteral("output");
  }
  return QStringLiteral("off");
}

bool muteModeFromString(const QString &text, MuteMode &mode)
{
  const auto value = text.trimmed().toLower();
  if (value == QStringLiteral("off")) {
    mode = MuteMode::Off;
  } else if (value == QStringLiteral("apps")) {
    mode = MuteMode::Apps;
  } else if (value == QStringLiteral("output")) {
    mode = MuteMode::Output;
  } else {
    return false;
  }
  return true;
}

Config defaultConfig()
{
  return Config{};
}

void applyEnvironment(Config &config)
{
  environmentBool("DESKFLOW_AUDIO_ENABLED", config.enabled);
  environmentBool("DESKFLOW_AUDIO_FOLLOW_FOCUS", config.followFocus);
  environmentBool("DESKFLOW_AUDIO_MUTE_WHEN_NOT_ROUTING", config.muteWhenNotRouting);
  environmentBool("DESKFLOW_AUDIO_ALLOW_SERVER_CONTROL", config.allowServerControl);
  environmentInt("DESKFLOW_AUDIO_BITRATE", config.bitrate);
  environmentString("DESKFLOW_AUDIO_DEVICE", config.captureDevice);
  environmentString("DESKFLOW_AUDIO_PLAYBACK_DEVICE", config.playbackDevice);

  QString source;
  if (environmentString("DESKFLOW_AUDIO_SOURCE", source)) {
    CaptureSource parsed;
    if (captureSourceFromString(source, parsed)) {
      config.captureSource = parsed;
    }
  }

  QString muteMode;
  if (environmentString("DESKFLOW_AUDIO_MUTE_MODE", muteMode)) {
    MuteMode parsed;
    if (muteModeFromString(muteMode, parsed)) {
      config.muteMode = parsed;
    }
  }
  config.streamVolume = boundedEnvInt("DESKFLOW_AUDIO_STREAM_VOLUME", config.streamVolume, 0, 100);
  config.streamBalance = boundedEnvInt("DESKFLOW_AUDIO_STREAM_BALANCE", config.streamBalance, -100, 100);
  environmentBool("DESKFLOW_AUDIO_CONTROL_SYSTEM_OUTPUT", config.controlSystemOutput);
  config.systemVolume = boundedEnvInt("DESKFLOW_AUDIO_SYSTEM_VOLUME", config.systemVolume, 0, 100);
  config.systemBalance = boundedEnvInt("DESKFLOW_AUDIO_SYSTEM_BALANCE", config.systemBalance, -100, 100);
}

Config loadConfig()
{
  Config config = defaultConfig();

  config.enabled = Settings::value(Settings::Audio::Enabled).toBool();
  config.followFocus = Settings::value(Settings::Audio::FollowFocus).toBool();
  config.muteWhenNotRouting = Settings::value(Settings::Audio::MuteWhenNotRouting).toBool();
  config.allowServerControl = Settings::value(Settings::Audio::AllowServerControl).toBool();
  config.bitrate = Settings::value(Settings::Audio::Bitrate).toInt();
  config.captureDevice = Settings::value(Settings::Audio::CaptureDevice).toString();
  config.playbackDevice = Settings::value(Settings::Audio::PlaybackDevice).toString();

  MuteMode muteMode;
  if (muteModeFromString(Settings::value(Settings::Audio::MuteMode).toString(), muteMode)) {
    config.muteMode = muteMode;
  }
  config.streamVolume = boundedInt(
      Settings::value(Settings::Audio::StreamVolume), config.streamVolume, 0, 100
  );
  config.streamBalance = boundedInt(
      Settings::value(Settings::Audio::StreamBalance), config.streamBalance, -100, 100
  );
  config.controlSystemOutput = Settings::value(Settings::Audio::ControlSystemOutput).toBool();
  config.systemVolume = boundedInt(
      Settings::value(Settings::Audio::SystemVolume), config.systemVolume, 0, 100
  );
  config.systemBalance = boundedInt(
      Settings::value(Settings::Audio::SystemBalance), config.systemBalance, -100, 100
  );

  CaptureSource parsed;
  if (captureSourceFromString(Settings::value(Settings::Audio::Source).toString(), parsed)) {
    config.captureSource = parsed;
  }

  if (config.bitrate < 6000 || config.bitrate > 512000) {
    config.bitrate = defaultConfig().bitrate;
  }

  applyEnvironment(config);

  if (config.bitrate < 6000 || config.bitrate > 512000) {
    config.bitrate = defaultConfig().bitrate;
  }

  return config;
}

} // namespace deskflow::audio
