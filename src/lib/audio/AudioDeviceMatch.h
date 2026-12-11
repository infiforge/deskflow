/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QString>
#include <QStringList>

namespace deskflow::audio {

//! Test whether a device name looks like one that mirrors system output.
/*!
 * No platform exposes system output as an ordinary capture device except
 * through a monitor source (PipeWire/PulseAudio) or a virtual loopback driver
 * (BlackHole, Soundflower, VB-CABLE, Stereo Mix). This matches the names those
 * devices use so the Qt backend can find one without a per-device allow list.
 *
 * The match is deliberately broad: a false positive selects a silent virtual
 * device, while a false negative makes system audio capture impossible.
 */
bool looksLikeLoopbackDevice(const QString &name);

//! Whether any device in the list looks like a system-output monitor.
bool hasLoopbackDevice(const QStringList &deviceNames);

//! Human-readable instructions for enabling system audio capture on this
//! platform, used when no loopback device can be found.
QString systemAudioSetupHint();

} // namespace deskflow::audio
