/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QObject>

class AudioMixerTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void unityGainLeavesPcmUnchanged();
  void zeroVolumeIsSilence();
  void fullLeftBalanceMutesRight();
  void fullRightBalanceMutesLeft();
  void halfVolumeHalvesSamples();
  void centerBalanceIsEven();
  void neverAmplifies();
  void oddSampleCountLeavesLastSample();
  void outOfRangeValuesAreClamped();
};
