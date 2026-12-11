/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SystemAudioControlPlatform.h"

#include "base/Log.h"

#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <QString>

#include <algorithm>
#include <vector>

#ifndef kAudioObjectPropertyElementMain
#define kAudioObjectPropertyElementMain kAudioObjectPropertyElementMaster
#endif

namespace deskflow::audio::platform {

namespace {

AudioObjectID defaultOutputDevice()
{
  AudioObjectPropertyAddress address = {
      kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
  };
  AudioObjectID device = kAudioObjectUnknown;
  UInt32 size = sizeof(device);
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &device) != noErr) {
    return kAudioObjectUnknown;
  }
  return device;
}

AudioObjectID selectOutputDevice(const QString &deviceName)
{
  const auto fallback = defaultOutputDevice();
  if (deviceName.trimmed().isEmpty() || fallback == kAudioObjectUnknown) {
    return fallback;
  }

  AudioObjectPropertyAddress listAddress = {
      kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
  };
  UInt32 size = 0;
  if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &listAddress, 0, nullptr, &size) != noErr) {
    return fallback;
  }
  std::vector<AudioObjectID> devices(size / sizeof(AudioObjectID));
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &listAddress, 0, nullptr, &size, devices.data()) != noErr) {
    return fallback;
  }

  const auto needle = deviceName.trimmed();
  for (const auto device : devices) {
    AudioObjectPropertyAddress nameAddress = {
        kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    CFStringRef rawName = nullptr;
    UInt32 nameSize = sizeof(rawName);
    if (AudioObjectGetPropertyData(device, &nameAddress, 0, nullptr, &nameSize, &rawName) != noErr) {
      continue;
    }
    const auto name = QString::fromCFString(rawName);
    CFRelease(rawName);
    if (name.compare(needle, Qt::CaseInsensitive) == 0 || name.contains(needle, Qt::CaseInsensitive)) {
      return device;
    }
  }

  LOG_WARN("audio playback device was not found; using the default output");
  return fallback;
}

AudioObjectID deviceFromId(const QString &deviceId)
{
  bool ok = false;
  const auto value = deviceId.toUInt(&ok);
  return ok ? static_cast<AudioObjectID>(value) : kAudioObjectUnknown;
}

AudioObjectID chooseDevice(const QString &deviceId, const QString &deviceName)
{
  if (!deviceId.isEmpty()) {
    return deviceFromId(deviceId);
  }
  return selectOutputDevice(deviceName);
}

QString deviceIdOf(AudioObjectID device)
{
  return QString::number(static_cast<uint>(device));
}

bool setScalar(AudioObjectID device, AudioObjectPropertySelector selector, float value, AudioObjectPropertyScope scope)
{
  if (device == kAudioObjectUnknown) {
    return false;
  }
  AudioObjectPropertyAddress address = {selector, scope, kAudioObjectPropertyElementMain};
  return AudioObjectSetPropertyData(device, &address, 0, nullptr, sizeof(value), &value) == noErr;
}

bool getMute(AudioObjectID device, bool &muted)
{
  if (device == kAudioObjectUnknown) {
    return false;
  }
  AudioObjectPropertyAddress address = {
      kAudioDevicePropertyMute, kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMain
  };
  UInt32 value = 0;
  UInt32 size = sizeof(value);
  if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &value) != noErr) {
    return false;
  }
  muted = value != 0;
  return true;
}

} // namespace

bool muteOtherApps(const QString &deviceName, BackendState &state)
{
  // macOS has no public per-app mute API. The common layer maps Apps to Output,
  // so this is only reachable if that mapping changes in the future.
  return setOutputMuted(true, deviceName, state);
}

void unmuteOtherApps(const BackendState &state)
{
  BackendState mutableState = state;
  setOutputMuted(state.previousOutputMuted, state.deviceName, mutableState);
}

bool setOutputMuted(bool muted, const QString &deviceName, BackendState &state)
{
  const auto device = chooseDevice(state.deviceId, deviceName);
  if (device == kAudioObjectUnknown) {
    return false;
  }

  bool wasMuted = false;
  if (getMute(device, wasMuted)) {
    state.previousOutputMuted = wasMuted;
  }

  AudioObjectPropertyAddress address = {
      kAudioDevicePropertyMute, kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMain
  };
  const UInt32 value = muted ? 1 : 0;
  const auto ok = AudioObjectSetPropertyData(device, &address, 0, nullptr, sizeof(value), &value) == noErr;
  state.outputMuted = muted && ok;
  state.deviceName = deviceName;
  state.deviceId = deviceIdOf(device);
  return ok;
}

bool setOutputVolume(int volume, int balance, const QString &deviceName)
{
  const auto device = selectOutputDevice(deviceName);
  if (device == kAudioObjectUnknown) {
    return false;
  }

  AudioObjectPropertyAddress leftAddress = {
      kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, 1
  };
  AudioObjectPropertyAddress rightAddress = {
      kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, 2
  };

  Float32 currentLeft = 0.0f;
  Float32 currentRight = 0.0f;
  UInt32 leftSize = sizeof(currentLeft);
  UInt32 rightSize = sizeof(currentRight);
  const bool stereo =
      AudioObjectGetPropertyData(device, &leftAddress, 0, nullptr, &leftSize, &currentLeft) == noErr &&
      AudioObjectGetPropertyData(device, &rightAddress, 0, nullptr, &rightSize, &currentRight) == noErr;

  if (stereo) {
    const int leftPercent = balance > 0 ? volume * (100 - balance) / 100 : volume;
    const int rightPercent = balance < 0 ? volume * (100 + balance) / 100 : volume;
    const auto left = static_cast<float>(leftPercent) / 100.0f;
    const auto right = static_cast<float>(rightPercent) / 100.0f;
    const bool leftOk = AudioObjectSetPropertyData(device, &leftAddress, 0, nullptr, sizeof(left), &left) == noErr;
    const bool rightOk = AudioObjectSetPropertyData(device, &rightAddress, 0, nullptr, sizeof(right), &right) == noErr;
    return leftOk && rightOk;
  }

  return setScalar(device, kAudioDevicePropertyVolumeScalar, static_cast<float>(volume) / 100.0f,
                   kAudioDevicePropertyScopeOutput);
}

MuteMode effectiveMode(MuteMode mode)
{
  return mode == MuteMode::Apps ? MuteMode::Output : mode;
}

} // namespace deskflow::audio::platform
