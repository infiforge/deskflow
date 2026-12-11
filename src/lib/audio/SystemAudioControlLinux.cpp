/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SystemAudioControlPlatform.h"

#include "base/Log.h"

#include <QCoreApplication>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace deskflow::audio::platform {

namespace {

bool runPactl(const QStringList &arguments)
{
  QProcess process;
  process.start(QStringLiteral("pactl"), arguments);
  if (!process.waitForStarted(3000) || !process.waitForFinished(3000)) {
    LOG_WARN("pactl did not complete for audio control");
    return false;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    LOG_WARN("pactl failed for audio control: %s", process.readAllStandardError().constData());
    return false;
  }
  return true;
}

QString pactlOutput(const QStringList &arguments, bool &ok)
{
  QProcess process;
  process.start(QStringLiteral("pactl"), arguments);
  if (!process.waitForStarted(3000) || !process.waitForFinished(3000)) {
    ok = false;
    return {};
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    ok = false;
    return {};
  }
  ok = true;
  return QString::fromLocal8Bit(process.readAllStandardOutput());
}

QString resolveSink(const QString &deviceName)
{
  if (!deviceName.trimmed().isEmpty()) {
    return deviceName.trimmed();
  }
  bool ok = false;
  const auto output = pactlOutput({QStringLiteral("get-default-sink")}, ok);
  if (ok) {
    const auto name = output.trimmed();
    if (!name.isEmpty()) {
      return name;
    }
  }
  return QStringLiteral("@DEFAULT_SINK@");
}

QString targetFor(const QString &deviceId, const QString &deviceName)
{
  return deviceId.isEmpty() ? resolveSink(deviceName) : deviceId;
}

QList<AudioSessionState> otherSinkInputStates()
{
  bool ok = false;
  const auto output = pactlOutput({QStringLiteral("list"), QStringLiteral("sink-inputs")}, ok);
  if (!ok) {
    return {};
  }

  const auto blocks = output.split(QRegularExpression(QStringLiteral("^Sink Input #")), Qt::SkipEmptyParts);
  const auto pid = QString::number(QCoreApplication::applicationPid());
  const QRegularExpression pidPattern(QStringLiteral("application\\.process\\.id\\s*=\\s*(\\d+)"));
  const QRegularExpression mutePattern(
      QStringLiteral("^\\s*Mute:\\s*(yes|no)\\s*$"), QRegularExpression::MultilineOption
  );

  QList<AudioSessionState> sessions;
  for (const auto &block : blocks) {
    const auto match = pidPattern.match(block);
    if (match.hasMatch() && match.captured(1) == pid) {
      continue;
    }

    AudioSessionState session;
    session.id = block.left(block.indexOf('\n')).trimmed();
    if (session.id.isEmpty()) {
      continue;
    }
    const auto muteMatch = mutePattern.match(block);
    session.wasMuted = muteMatch.hasMatch() && muteMatch.captured(1) == QStringLiteral("yes");
    sessions.append(session);
  }
  return sessions;
}

bool readOutputMuted(const QString &target, bool &muted)
{
  bool ok = false;
  const auto output = pactlOutput({QStringLiteral("get-sink-mute"), target}, ok);
  if (!ok) {
    return false;
  }
  const QRegularExpression pattern(QStringLiteral("^\\s*Mute:\\s*(yes|no)\\s*$"), QRegularExpression::MultilineOption);
  const auto match = pattern.match(output);
  if (!match.hasMatch()) {
    return false;
  }
  muted = match.captured(1) == QStringLiteral("yes");
  return true;
}

} // namespace

bool muteOtherApps(const QString &deviceName, BackendState &state)
{
  Q_UNUSED(deviceName)
  const auto sessions = otherSinkInputStates();
  bool ok = true;
  for (const auto &session : sessions) {
    if (runPactl({QStringLiteral("set-sink-input-mute"), session.id, QStringLiteral("1")})) {
      state.sessions.append(session);
    } else {
      ok = false;
    }
  }
  state.otherAppsMuted = ok;
  state.deviceName = deviceName;
  state.deviceId = resolveSink(deviceName);
  return ok;
}

void unmuteOtherApps(const BackendState &state)
{
  for (const auto &session : state.sessions) {
    if (!session.wasMuted) {
      runPactl({QStringLiteral("set-sink-input-mute"), session.id, QStringLiteral("0")});
    }
  }
}

bool setOutputMuted(bool muted, const QString &deviceName, BackendState &state)
{
  const auto target = targetFor(state.deviceId, deviceName);
  bool wasMuted = false;
  if (readOutputMuted(target, wasMuted)) {
    state.previousOutputMuted = wasMuted;
  }
  const auto ok = runPactl({QStringLiteral("set-sink-mute"), target, muted ? QStringLiteral("1") : QStringLiteral("0")});
  state.outputMuted = muted && ok;
  state.deviceName = deviceName;
  state.deviceId = target;
  return ok;
}

bool setOutputVolume(int volume, int balance, const QString &deviceName)
{
  const auto target = resolveSink(deviceName);
  const auto volumeText = QStringLiteral("%1%").arg(volume);
  if (balance == 0) {
    return runPactl({QStringLiteral("set-sink-volume"), target, volumeText});
  }

  const int left = balance > 0 ? volume * (100 - balance) / 100 : volume;
  const int right = balance < 0 ? volume * (100 + balance) / 100 : volume;
  return runPactl(
      {QStringLiteral("set-sink-volume"), target, QStringLiteral("%1%").arg(left), QStringLiteral("%1%").arg(right)}
  );
}

MuteMode effectiveMode(MuteMode mode)
{
  return mode;
}

} // namespace deskflow::audio::platform
