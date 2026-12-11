/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SystemAudioControl.h"

#include "SystemAudioControlPlatform.h"
#include "base/Log.h"

#include <algorithm>
#include <utility>

namespace deskflow::audio {

class SystemAudioControl::Impl
{
public:
  explicit Impl(QString stateFile) : m_store(std::move(stateFile))
  {
  }

  void recover()
  {
    const auto saved = m_store.load();
    if (!saved.active) {
      return;
    }

    LOG_INFO("restoring original audio state after an unclean exit");
    platform::BackendState backend;
    backend.deviceName = saved.deviceName;
    backend.deviceId = saved.deviceId;
    backend.previousOutputMuted = saved.previousOutputMuted;
    backend.sessions = saved.sessions;
    undoState(saved, backend);
    m_store.clear();
  }

  bool applyMute(MuteMode mode, const QString &deviceName)
  {
    restore();

    const auto effective = platform::effectiveMode(mode);
    if (effective == MuteMode::Off) {
      return true;
    }

    m_backendState = {};
    bool ok = false;
    if (effective == MuteMode::Apps) {
      ok = platform::muteOtherApps(deviceName, m_backendState);
    } else {
      ok = platform::setOutputMuted(true, deviceName, m_backendState);
    }

    if (!ok) {
      MuteState pending;
      pending.deviceName = deviceName;
      pending.deviceId = m_backendState.deviceId;
      pending.backendAppsMuted = !m_backendState.sessions.isEmpty();
      pending.backendOutputMuted = m_backendState.outputMuted;
      undoState(pending, m_backendState);
      LOG_WARN("could not apply audio mute mode on this platform");
      m_backendState = {};
      return false;
    }

    MuteState state;
    state.active = true;
    state.mode = effective;
    state.deviceName = deviceName;
    state.deviceId = m_backendState.deviceId;
    state.backendAppsMuted = effective == MuteMode::Apps;
    state.backendOutputMuted = effective == MuteMode::Output;
    state.previousOutputMuted = m_backendState.previousOutputMuted;
    state.sessions = m_backendState.sessions;
    m_state = state;
    m_store.save(m_state);
    return true;
  }

  bool applyOutput(int volume, int balance, const QString &deviceName)
  {
    const auto safeVolume = std::clamp(volume, 0, 100);
    const auto safeBalance = std::clamp(balance, -100, 100);
    if (!platform::setOutputVolume(safeVolume, safeBalance, deviceName)) {
      LOG_WARN("could not set system output volume or balance");
      return false;
    }
    return true;
  }

  void restore()
  {
    if (!m_state.active) {
      return;
    }

    undoState(m_state, m_backendState);
    m_state = {};
    m_backendState = {};
    m_store.clear();
  }

private:
  void undoState(const MuteState &state, platform::BackendState &backend)
  {
    if (state.backendAppsMuted) {
      platform::unmuteOtherApps(backend);
    }
    if (state.backendOutputMuted) {
      platform::BackendState outputRestore;
      outputRestore.deviceName = state.deviceName;
      outputRestore.deviceId = backend.deviceId.isEmpty() ? state.deviceId : backend.deviceId;
      platform::setOutputMuted(backend.previousOutputMuted, state.deviceName, outputRestore);
    }
  }

  AudioStateStore m_store;
  MuteState m_state;
  platform::BackendState m_backendState;
};

SystemAudioControl::SystemAudioControl(QString stateFile)
  : m_impl(std::make_unique<Impl>(std::move(stateFile)))
{
}

SystemAudioControl::~SystemAudioControl() = default;

void SystemAudioControl::recover()
{
  m_impl->recover();
}

bool SystemAudioControl::applyMute(MuteMode mode, const QString &deviceName)
{
  return m_impl->applyMute(mode, deviceName);
}

bool SystemAudioControl::applyOutput(int volume, int balance, const QString &deviceName)
{
  return m_impl->applyOutput(volume, balance, deviceName);
}

void SystemAudioControl::restore()
{
  m_impl->restore();
}

MuteMode SystemAudioControl::effectiveMode(MuteMode mode)
{
  return platform::effectiveMode(mode);
}

} // namespace deskflow::audio
