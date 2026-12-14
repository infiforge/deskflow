# SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
# SPDX-License-Identifier: MIT

set(lib_name audio)

if(WIN32)
  set(PLATFORM_CODE
    AudioCaptureWin.cpp
    SystemAudioControlWin.cpp
  )
elseif(APPLE)
  set(PLATFORM_CODE
    SystemAudioControlMac.cpp
  )
else()
  set(PLATFORM_CODE
    SystemAudioControlLinux.cpp
  )
endif()

add_library(${lib_name} STATIC
  ${PLATFORM_CODE}
  AudioBuffer.cpp
  AudioConfig.cpp
  AudioControlPolicy.cpp
  AudioCaptureFactory.cpp
  AudioCapturePulse.cpp
  AudioCaptureQt.cpp
  AudioDeviceMatch.cpp
  AudioBuffer.h
  AudioCapture.h
  AudioDeviceMatch.h
  AudioPcmMixer.cpp
  AudioPcmMixer.h
  AudioControlPolicy.h
  AudioReceiver.cpp
  AudioReceiver.h
  AudioSender.cpp
  AudioSender.h
  AudioStateStore.cpp
  AudioStateStore.h
  AudioSink.cpp
  AudioSink.h
  AudioTypes.h
  SystemAudioControl.cpp
  SystemAudioControl.h
  SystemAudioControlPlatform.h
  OpusCodec.cpp
  OpusCodec.h
)

target_include_directories(${lib_name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(${lib_name}
  PUBLIC
    base
    common
    Qt6::Core
    Qt6::Multimedia
    ${OPUS_LIBRARIES}
)

target_include_directories(${lib_name} PRIVATE ${OPUS_INCLUDE_DIRS})

if(WIN32)
  # version.lib is needed by arch.lib (through base) for runtime version checks.
  target_link_libraries(${lib_name} PUBLIC ole32 uuid version)
elseif(APPLE)
  target_link_libraries(${lib_name} PUBLIC
    "-framework CoreAudio"
    "-framework CoreFoundation"
  )
endif()
