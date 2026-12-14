/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Infiforge Technologies
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstdint>

namespace deskflow::audio {

//! Audio routing rules the server sends to every client.
/*!
 * The server owns the routing decision: it decides whether audio follows focus
 * and whether a client that is not routing should silence its own output. A
 * client applies the policy when it allows server control, and answers with an
 * acknowledgement carrying the same revision. When a client declines, the
 * server keeps its own rules and stops forcing settings on that client.
 */
struct Policy
{
  //! Whether audio forwarding is enabled for the session.
  bool enabled = true;

  //! Whether only the focused client forwards audio.
  bool followFocus = true;

  //! Whether a client silences its own output while it is not forwarding audio.
  bool muteWhenNotRouting = false;

  //! Increments whenever the server changes the policy. Clients echo it back.
  uint32_t revision = 0;

  bool operator==(const Policy &other) const
  {
    return enabled == other.enabled && followFocus == other.followFocus &&
           muteWhenNotRouting == other.muteWhenNotRouting && revision == other.revision;
  }

  bool operator!=(const Policy &other) const
  {
    return !(*this == other);
  }
};

//! Outcome of a server policy arriving at a client.
struct PolicyDecision
{
  //! Whether the server policy is in force. False when the client declined it.
  bool accepted = false;

  //! The policy the client runs with after the decision.
  Policy policy;
};

//! Decide which policy a client runs after the server sends one.
/*!
 * A client that allows server control takes the incoming policy. A client that
 * does not keeps its own settings, and the server is told so it stops insisting.
 *
 * \param incoming The policy the server sent.
 * \param allowServerControl The client's `audio/allowServerControl` setting.
 * \param localSettings The policy the client holds from its own settings.
 * \return The decision, carrying the winning policy with the incoming revision.
 */
PolicyDecision
decidePolicy(const Policy &incoming, bool allowServerControl, const Policy &localSettings);

//! Number of integers used to carry a policy on the wire.
constexpr int kPolicyParamCount = 2;

//! Pack a policy into integers for the wire.
void policyToParams(const Policy &policy, uint32_t params[kPolicyParamCount]);

//! Unpack a policy received from the wire. Missing values keep their defaults.
Policy policyFromParams(const uint32_t *params, int count);

//! Flags used by the packed representation.
enum PolicyFlag : uint32_t
{
  kPolicyEnabled = 1U << 0,
  kPolicyFollowFocus = 1U << 1,
  kPolicyMuteWhenNotRouting = 1U << 2
};

} // namespace deskflow::audio
