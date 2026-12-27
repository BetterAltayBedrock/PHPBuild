/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file host_answer.h
 * @brief Check of the answer of a host whose signaling, unlike HTTPS, proves nothing about it.
 */

#ifndef NETHERNET_API_DIAL_HOST_ANSWER_H
#define NETHERNET_API_DIAL_HOST_ANSWER_H

#include "nethernet/dial.h"
#include "core/encoding/text_view.h"

/**
 * @brief Checks the identity in the answer of a host. With a decision function the identity is required, or a host
 *        could avoid the decision by sending none; without it an answer with no identity is accepted, as the game
 *        sends none on the LAN.
 *
 * @param allocator  Provider for the time of the call.
 * @param answer     Session description of the host.
 * @param trust_host Decision on the host key, or null to trust every key.
 * @param domain     Domain given to @p trust_host.
 * @param trust_user Argument of @p trust_host.
 * @return NETHERNET_CLOSE_LOCAL when the answer may be used, NETHERNET_CLOSE_SIGNALING_FAILED or
 *         NETHERNET_CLOSE_IDENTITY_REJECTED.
 */
nethernet_close_reason nethernet_host_answer_check(const nethernet_allocator *allocator, nethernet_text_view answer,
                                                   nethernet_host_trust_function trust_host, const char *domain,
                                                   void *trust_user);

#endif /* NETHERNET_API_DIAL_HOST_ANSWER_H */
