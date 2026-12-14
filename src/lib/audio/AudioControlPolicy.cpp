/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioControlPolicy.h"

namespace deskflow::audio {

void policyToParams(const Policy &policy, uint32_t params[kPolicyParamCount])
{
  uint32_t flags = 0;
  if (policy.enabled) {
    flags |= kPolicyEnabled;
  }
  if (policy.followFocus) {
    flags |= kPolicyFollowFocus;
  }
  if (policy.muteWhenNotRouting) {
    flags |= kPolicyMuteWhenNotRouting;
  }
  params[0] = flags;
  params[1] = policy.revision;
}

PolicyDecision decidePolicy(const Policy &incoming, bool allowServerControl, const Policy &localSettings)
{
  PolicyDecision decision;
  decision.accepted = allowServerControl;
  decision.policy = allowServerControl ? incoming : localSettings;
  // The revision always comes from the server: the client echoes it so the
  // server can tell which policy an answer refers to.
  decision.policy.revision = incoming.revision;
  return decision;
}

Policy policyFromParams(const uint32_t *params, int count)
{
  Policy policy;
  if (params == nullptr || count <= 0) {
    return policy;
  }

  const uint32_t flags = params[0];
  policy.enabled = (flags & kPolicyEnabled) != 0;
  policy.followFocus = (flags & kPolicyFollowFocus) != 0;
  policy.muteWhenNotRouting = (flags & kPolicyMuteWhenNotRouting) != 0;
  if (count > 1) {
    policy.revision = params[1];
  }
  return policy;
}

} // namespace deskflow::audio
