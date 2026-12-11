/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

// INITGUID must be defined before the first Windows header that pulls in
// guiddef.h, otherwise the device property keys below are only declared and
// the linker cannot resolve them.
#define INITGUID
#include <windows.h>
#include <propkeydef.h>

#include "SystemAudioControlPlatform.h"

#include "base/Log.h"

#include <QCoreApplication>
#include <QString>

#include <audiopolicy.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <mmdeviceapi.h>
#include <propvarutil.h>

#include <wrl/client.h>

#include <algorithm>
#include <string>

namespace deskflow::audio::platform {

namespace {

class ComInitializer
{
public:
  ComInitializer()
  {
    // S_FALSE means COM was already initialized on this thread, so this object
    // must not uninitialize it for the caller.
    m_owns = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED) == S_OK;
  }

  ~ComInitializer()
  {
    if (m_owns) {
      CoUninitialize();
    }
  }

  ComInitializer(const ComInitializer &) = delete;
  ComInitializer &operator=(const ComInitializer &) = delete;

private:
  bool m_owns = false;
};

QString deviceIdentifier(IMMDevice *device)
{
  LPWSTR rawId = nullptr;
  if (device == nullptr || FAILED(device->GetId(&rawId)) || rawId == nullptr) {
    return {};
  }
  const QString id = QString::fromWCharArray(rawId);
  CoTaskMemFree(rawId);
  return id;
}

Microsoft::WRL::ComPtr<IMMDevice> defaultDevice(IMMDeviceEnumerator *enumerator)
{
  Microsoft::WRL::ComPtr<IMMDevice> device;
  if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device))) {
    return {};
  }
  return device;
}

Microsoft::WRL::ComPtr<IMMDevice> selectDevice(const QString &deviceName)
{
  Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)))) {
    return {};
  }

  const auto fallback = defaultDevice(enumerator.Get());
  if (!fallback) {
    return {};
  }
  if (deviceName.trimmed().isEmpty()) {
    return fallback;
  }

  Microsoft::WRL::ComPtr<IMMDeviceCollection> collection;
  if (FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &collection))) {
    return fallback;
  }

  UINT count = 0;
  collection->GetCount(&count);
  const auto needle = deviceName.trimmed().toStdWString();
  for (UINT i = 0; i < count; ++i) {
    Microsoft::WRL::ComPtr<IMMDevice> candidate;
    if (FAILED(collection->Item(i, &candidate))) {
      continue;
    }
    if (deviceIdentifier(candidate.Get()) == deviceName.trimmed()) {
      return candidate;
    }
    Microsoft::WRL::ComPtr<IPropertyStore> properties;
    if (FAILED(candidate->OpenPropertyStore(STGM_READ, &properties))) {
      continue;
    }
    PROPVARIANT property;
    PropVariantInit(&property);
    const auto nameResult = properties->GetValue(PKEY_Device_FriendlyName, &property);
    if (SUCCEEDED(nameResult) && property.pwszVal != nullptr) {
      const std::wstring candidateName(property.pwszVal);
      if (candidateName == needle || candidateName.find(needle) != std::wstring::npos) {
        PropVariantClear(&property);
        return candidate;
      }
    }
    PropVariantClear(&property);
  }

  LOG_WARN("audio playback device was not found; using the default output");
  return fallback;
}

Microsoft::WRL::ComPtr<IMMDevice> selectDeviceById(const QString &deviceId)
{
  if (deviceId.isEmpty()) {
    return {};
  }
  Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)))) {
    return {};
  }
  Microsoft::WRL::ComPtr<IMMDeviceCollection> collection;
  if (FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATEMASK_ALL, &collection))) {
    return {};
  }

  UINT count = 0;
  collection->GetCount(&count);
  for (UINT i = 0; i < count; ++i) {
    Microsoft::WRL::ComPtr<IMMDevice> candidate;
    if (FAILED(collection->Item(i, &candidate))) {
      continue;
    }
    if (deviceIdentifier(candidate.Get()) == deviceId) {
      return candidate;
    }
  }
  return {};
}

Microsoft::WRL::ComPtr<IMMDevice> chooseDevice(const QString &deviceId, const QString &deviceName)
{
  if (!deviceId.isEmpty()) {
    return selectDeviceById(deviceId);
  }
  return selectDevice(deviceName);
}

Microsoft::WRL::ComPtr<IAudioSessionManager2> sessionManager(const Microsoft::WRL::ComPtr<IMMDevice> &device)
{
  Microsoft::WRL::ComPtr<IAudioSessionManager2> manager;
  if (!device) {
    return {};
  }
  if (FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(manager.GetAddressOf())))) {
    return {};
  }
  return manager;
}

QString sessionIdentifier(IAudioSessionControl2 *control)
{
  LPWSTR rawIdentifier = nullptr;
  if (FAILED(control->GetSessionInstanceIdentifier(&rawIdentifier)) || rawIdentifier == nullptr) {
    return {};
  }
  const QString identifier = QString::fromWCharArray(rawIdentifier);
  CoTaskMemFree(rawIdentifier);
  return identifier;
}

bool sessionIsMuted(ISimpleAudioVolume *volume)
{
  BOOL muted = FALSE;
  return SUCCEEDED(volume->GetMute(&muted)) && muted == TRUE;
}

Microsoft::WRL::ComPtr<IAudioSessionControl> findSession(IAudioSessionEnumerator *sessions, const QString &identifier)
{
  int count = 0;
  sessions->GetCount(&count);
  for (int i = 0; i < count; ++i) {
    Microsoft::WRL::ComPtr<IAudioSessionControl> control;
    if (FAILED(sessions->GetSession(i, &control))) {
      continue;
    }
    Microsoft::WRL::ComPtr<IAudioSessionControl2> control2;
    if (FAILED(control->QueryInterface(IID_PPV_ARGS(&control2)))) {
      continue;
    }
    if (sessionIdentifier(control2.Get()) == identifier) {
      return control;
    }
  }
  return {};
}

} // namespace

bool muteOtherApps(const QString &deviceName, BackendState &state)
{
  ComInitializer com;
  const auto device = selectDevice(deviceName);
  state.deviceId = deviceIdentifier(device.Get());
  const auto manager = sessionManager(device);
  if (!manager) {
    return false;
  }

  Microsoft::WRL::ComPtr<IAudioSessionEnumerator> sessions;
  if (FAILED(manager->GetSessionEnumerator(&sessions))) {
    return false;
  }

  int count = 0;
  sessions->GetCount(&count);
  const auto currentPid = QCoreApplication::applicationPid();
  bool ok = true;
  for (int i = 0; i < count; ++i) {
    Microsoft::WRL::ComPtr<IAudioSessionControl> control;
    if (FAILED(sessions->GetSession(i, &control))) {
      continue;
    }
    Microsoft::WRL::ComPtr<IAudioSessionControl2> control2;
    if (FAILED(control->QueryInterface(IID_PPV_ARGS(&control2)))) {
      continue;
    }
    DWORD pid = 0;
    if (FAILED(control2->GetProcessId(&pid)) || pid == static_cast<DWORD>(currentPid)) {
      continue;
    }
    Microsoft::WRL::ComPtr<ISimpleAudioVolume> volume;
    if (FAILED(control->QueryInterface(IID_PPV_ARGS(&volume)))) {
      ok = false;
      continue;
    }

    AudioSessionState session;
    session.id = sessionIdentifier(control2.Get());
    if (session.id.isEmpty()) {
      session.id = QString::number(pid);
    }
    session.wasMuted = sessionIsMuted(volume.Get());
    if (FAILED(volume->SetMute(TRUE, nullptr))) {
      ok = false;
      continue;
    }
    state.sessions.append(session);
  }

  state.otherAppsMuted = ok;
  state.deviceName = deviceName;
  return ok;
}

void unmuteOtherApps(const BackendState &state)
{
  ComInitializer com;
  const auto device = chooseDevice(state.deviceId, state.deviceName);
  if (!device) {
    LOG_WARN("audio output device is unavailable; other app mute state was not restored");
    return;
  }
  const auto manager = sessionManager(device);
  if (!manager) {
    return;
  }
  Microsoft::WRL::ComPtr<IAudioSessionEnumerator> sessions;
  if (FAILED(manager->GetSessionEnumerator(&sessions))) {
    return;
  }

  for (const auto &saved : state.sessions) {
    const auto control = findSession(sessions.Get(), saved.id);
    if (!control) {
      continue;
    }
    Microsoft::WRL::ComPtr<ISimpleAudioVolume> volume;
    if (SUCCEEDED(control->QueryInterface(IID_PPV_ARGS(&volume)))) {
      volume->SetMute(saved.wasMuted ? TRUE : FALSE, nullptr);
    }
  }
}

bool setOutputMuted(bool muted, const QString &deviceName, BackendState &state)
{
  ComInitializer com;
  const auto device = chooseDevice(state.deviceId, deviceName);
  if (!device) {
    return false;
  }
  state.deviceId = deviceIdentifier(device.Get());
  Microsoft::WRL::ComPtr<IAudioEndpointVolume> volume;
  if (FAILED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(volume.GetAddressOf())))) {
    return false;
  }

  BOOL previous = FALSE;
  if (SUCCEEDED(volume->GetMute(&previous))) {
    state.previousOutputMuted = previous == TRUE;
  }
  if (FAILED(volume->SetMute(muted ? TRUE : FALSE, nullptr))) {
    return false;
  }
  state.outputMuted = muted;
  state.deviceName = deviceName;
  return true;
}

bool setOutputVolume(int volumePercent, int balance, const QString &deviceName)
{
  ComInitializer com;
  const auto device = selectDevice(deviceName);
  if (!device) {
    return false;
  }
  Microsoft::WRL::ComPtr<IAudioEndpointVolume> endpoint;
  if (FAILED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(endpoint.GetAddressOf())))) {
    return false;
  }

  UINT channels = 0;
  if (FAILED(endpoint->GetChannelCount(&channels)) || channels < 2) {
    return SUCCEEDED(endpoint->SetMasterVolumeLevelScalar(static_cast<float>(volumePercent) / 100.0f, nullptr));
  }

  // Master and per-channel scalars multiply, so keep the master at unity and
  // apply the requested volume and balance to the channels.
  if (FAILED(endpoint->SetMasterVolumeLevelScalar(1.0f, nullptr))) {
    return false;
  }
  const int left = balance > 0 ? volumePercent * (100 - balance) / 100 : volumePercent;
  const int right = balance < 0 ? volumePercent * (100 + balance) / 100 : volumePercent;
  const bool leftOk = SUCCEEDED(endpoint->SetChannelVolumeLevelScalar(0, static_cast<float>(left) / 100.0f, nullptr));
  const bool rightOk = SUCCEEDED(endpoint->SetChannelVolumeLevelScalar(1, static_cast<float>(right) / 100.0f, nullptr));
  return leftOk && rightOk;
}

MuteMode effectiveMode(MuteMode mode)
{
  return mode;
}

} // namespace deskflow::audio::platform
