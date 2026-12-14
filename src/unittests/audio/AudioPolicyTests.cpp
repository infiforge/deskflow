/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioPolicyTests.h"

#include "audio/AudioControlPolicy.h"

#include <QtTest/QtTest>

namespace {

using deskflow::audio::kPolicyEnabled;
using deskflow::audio::kPolicyFollowFocus;
using deskflow::audio::kPolicyMuteWhenNotRouting;
using deskflow::audio::kPolicyParamCount;
using deskflow::audio::Policy;

QString describe(const Policy &policy)
{
  return QStringLiteral("enabled=%1 followFocus=%2 mute=%3 revision=%4")
      .arg(policy.enabled)
      .arg(policy.followFocus)
      .arg(policy.muteWhenNotRouting)
      .arg(policy.revision);
}

} // namespace

void AudioPolicyTests::defaultPolicyMatchesSettingsDefaults()
{
  const Policy policy;
  QVERIFY2(policy.enabled, "audio forwarding defaults to on");
  QVERIFY2(policy.followFocus, "audio follows focus by default");
  QVERIFY2(!policy.muteWhenNotRouting, "a client is not muted by default");
  QCOMPARE(policy.revision, 0u);
}

void AudioPolicyTests::packsAndUnpacksEveryFlag()
{
  const bool values[] = {false, true};
  for (const bool enabled : values) {
    for (const bool followFocus : values) {
      for (const bool mute : values) {
        Policy policy;
        policy.enabled = enabled;
        policy.followFocus = followFocus;
        policy.muteWhenNotRouting = mute;
        policy.revision = 7;

        uint32_t params[kPolicyParamCount] = {};
        deskflow::audio::policyToParams(policy, params);
        const Policy decoded = deskflow::audio::policyFromParams(params, kPolicyParamCount);

        QVERIFY2(decoded == policy, qPrintable(describe(decoded)));
      }
    }
  }
}

void AudioPolicyTests::keepsRevisionAcrossARoundTrip()
{
  Policy policy;
  policy.revision = 4294967295u;

  uint32_t params[kPolicyParamCount] = {};
  deskflow::audio::policyToParams(policy, params);
  QCOMPARE(params[1], 4294967295u);
  QCOMPARE(deskflow::audio::policyFromParams(params, kPolicyParamCount).revision, 4294967295u);
}

void AudioPolicyTests::unknownFlagsAreIgnored()
{
  uint32_t params[kPolicyParamCount] = {};
  // Only the documented bits are meaningful; the rest must not enable anything.
  params[0] = 0xFFFFFFF8u;
  params[1] = 3;

  const Policy decoded = deskflow::audio::policyFromParams(params, kPolicyParamCount);
  QVERIFY(!decoded.enabled);
  QVERIFY(!decoded.followFocus);
  QVERIFY(!decoded.muteWhenNotRouting);
  QCOMPARE(decoded.revision, 3u);

  // Sanity check that each documented bit still works on its own.
  uint32_t enabledOnly[kPolicyParamCount] = {kPolicyEnabled, 0};
  uint32_t followOnly[kPolicyParamCount] = {kPolicyFollowFocus, 0};
  uint32_t muteOnly[kPolicyParamCount] = {kPolicyMuteWhenNotRouting, 0};
  QVERIFY(deskflow::audio::policyFromParams(enabledOnly, 1).enabled);
  QVERIFY(deskflow::audio::policyFromParams(followOnly, 1).followFocus);
  QVERIFY(deskflow::audio::policyFromParams(muteOnly, 1).muteWhenNotRouting);
}

void AudioPolicyTests::missingParametersKeepDefaults()
{
  const Policy fromNull = deskflow::audio::policyFromParams(nullptr, kPolicyParamCount);
  QVERIFY(fromNull.enabled);
  QVERIFY(fromNull.followFocus);
  QVERIFY(!fromNull.muteWhenNotRouting);
  QCOMPARE(fromNull.revision, 0u);

  uint32_t flagsOnly[kPolicyParamCount] = {kPolicyMuteWhenNotRouting, 99};
  const Policy decoded = deskflow::audio::policyFromParams(flagsOnly, 1);
  QVERIFY(!decoded.enabled);
  QVERIFY(!decoded.followFocus);
  QVERIFY(decoded.muteWhenNotRouting);
  QCOMPARE(decoded.revision, 0u);
}

void AudioPolicyTests::policyComparisonIgnoresNothing()
{
  Policy a;
  Policy b;
  QVERIFY(a == b);
  QVERIFY(!(a != b));

  b.revision = 1;
  QVERIFY(a != b);

  b.revision = 0;
  b.muteWhenNotRouting = true;
  QVERIFY(a != b);

  b = a;
  b.followFocus = false;
  QVERIFY(a != b);

  b = a;
  b.enabled = false;
  QVERIFY(a != b);
}

void AudioPolicyTests::acceptsServerPolicyWhenAllowed()
{
  Policy local;
  local.enabled = true;
  local.followFocus = false;
  local.muteWhenNotRouting = false;

  Policy incoming;
  incoming.enabled = true;
  incoming.followFocus = true;
  incoming.muteWhenNotRouting = true;
  incoming.revision = 4;

  const auto decision = deskflow::audio::decidePolicy(incoming, true, local);
  QVERIFY2(decision.accepted, "a client that allows server control accepts the policy");
  QCOMPARE(decision.policy, incoming);
  QVERIFY(decision.policy.followFocus);
  QVERIFY(decision.policy.muteWhenNotRouting);
}

void AudioPolicyTests::keepsLocalSettingsWhenServerPolicyDeclined()
{
  Policy local;
  local.enabled = true;
  local.followFocus = false;
  local.muteWhenNotRouting = false;

  Policy incoming;
  incoming.enabled = true;
  incoming.followFocus = true;
  incoming.muteWhenNotRouting = true;
  incoming.revision = 9;

  const auto decision = deskflow::audio::decidePolicy(incoming, false, local);
  QVERIFY2(!decision.accepted, "a client that refuses server control declines the policy");
  QVERIFY2(decision.policy.enabled, "declining leaves local forwarding enabled");
  QVERIFY2(!decision.policy.followFocus, "declining keeps the local focus rule");
  QVERIFY2(!decision.policy.muteWhenNotRouting, "declining keeps the local mute rule");
  QCOMPARE(decision.policy.revision, 9u);
}

QTEST_MAIN(AudioPolicyTests)
