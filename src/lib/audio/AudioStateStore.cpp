/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioStateStore.h"

#include "common/Constants.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <utility>

namespace deskflow::audio {

namespace {

//! Ignore state older than 30 days; a machine that has been off that long has
//! almost certainly had its audio state reset by the desktop environment.
constexpr qint64 kMaxStateAgeSeconds = 30 * 24 * 60 * 60;

} // namespace

AudioStateStore::AudioStateStore(QString filePath) : m_filePath(std::move(filePath))
{
}

QString AudioStateStore::defaultStateFile()
{
  const auto xdgStateHome = qEnvironmentVariable("XDG_STATE_HOME");
  const auto stateBase = !xdgStateHome.isEmpty()
                             ? xdgStateHome
                             : QStandardPaths::standardLocations(QStandardPaths::GenericStateLocation).at(0);
  return QStringLiteral("%1/%2-audio.state").arg(stateBase, kAppName);
}

MuteState AudioStateStore::load() const
{
  MuteState state;
  QFile file(m_filePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return state;
  }

  const auto document = QJsonDocument::fromJson(file.readAll());
  if (!document.isObject()) {
    return state;
  }

  const auto root = document.object();
  if (root.value(QStringLiteral("version")).toInt() != 1) {
    return state;
  }

  const auto timestamp = root.value(QStringLiteral("timestamp")).toVariant().toLongLong();
  const auto now = QDateTime::currentSecsSinceEpoch();
  if (timestamp <= 0 || now - timestamp > kMaxStateAgeSeconds) {
    return state;
  }

  state.active = root.value(QStringLiteral("active")).toBool();
  MuteMode mode;
  if (muteModeFromString(root.value(QStringLiteral("mode")).toString(), mode)) {
    state.mode = mode;
  }
  state.deviceName = root.value(QStringLiteral("device")).toString();
  state.deviceId = root.value(QStringLiteral("deviceId")).toString();
  state.backendAppsMuted = root.value(QStringLiteral("backendAppsMuted")).toBool();
  state.backendOutputMuted = root.value(QStringLiteral("backendOutputMuted")).toBool();
  state.previousOutputMuted = root.value(QStringLiteral("previousOutputMuted")).toBool();

  const auto savedSessions = root.value(QStringLiteral("sessions")).toArray();
  for (const auto &value : savedSessions) {
    if (!value.isObject()) {
      continue;
    }
    const auto object = value.toObject();
    AudioSessionState session;
    session.id = object.value(QStringLiteral("id")).toString();
    session.wasMuted = object.value(QStringLiteral("wasMuted")).toBool();
    if (!session.id.isEmpty()) {
      state.sessions.append(session);
    }
  }
  return state;
}

bool AudioStateStore::save(const MuteState &state) const
{
  QJsonObject root;
  root.insert(QStringLiteral("version"), 1);
  root.insert(QStringLiteral("active"), state.active);
  root.insert(QStringLiteral("mode"), muteModeToString(state.mode));
  root.insert(QStringLiteral("device"), state.deviceName);
  root.insert(QStringLiteral("deviceId"), state.deviceId);
  root.insert(QStringLiteral("backendAppsMuted"), state.backendAppsMuted);
  root.insert(QStringLiteral("backendOutputMuted"), state.backendOutputMuted);
  root.insert(QStringLiteral("previousOutputMuted"), state.previousOutputMuted);

  QJsonArray sessions;
  for (const auto &session : state.sessions) {
    QJsonObject object;
    object.insert(QStringLiteral("id"), session.id);
    object.insert(QStringLiteral("wasMuted"), session.wasMuted);
    sessions.append(object);
  }
  root.insert(QStringLiteral("sessions"), sessions);
  root.insert(QStringLiteral("timestamp"), QDateTime::currentSecsSinceEpoch());

  QDir().mkpath(QFileInfo(m_filePath).absolutePath());
  QSaveFile file(m_filePath);
  if (!file.open(QIODevice::WriteOnly)) {
    return false;
  }
  file.write(QJsonDocument(root).toJson());
  return file.commit();
}

void AudioStateStore::clear() const
{
  QFile::remove(m_filePath);
}

} // namespace deskflow::audio
