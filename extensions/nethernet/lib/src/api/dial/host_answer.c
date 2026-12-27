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
 * @file host_answer.c
 * @brief Check of the answer of a host against the identity it claims.
 */

#include "api/dial/host_answer.h"

#include "security/identity/identity_assertion.h"
#include "transport/sdp/sdp_description.h"

nethernet_close_reason nethernet_host_answer_check(const nethernet_allocator *allocator,
                                                   const nethernet_text_view answer,
                                                   const nethernet_host_trust_function trust_host, const char *domain,
                                                   void *trust_user)
{
    nethernet_sdp_description description;
    uint8_t thumbprint[NETHERNET_SHA256_SIZE];

    if (nethernet_sdp_description_parse(answer.data, answer.size, &description) != NETHERNET_STATUS_OK) {
        return NETHERNET_CLOSE_SIGNALING_FAILED;
    }

    if (description.identity.data == NULL) {
        return trust_host == NULL ? NETHERNET_CLOSE_LOCAL : NETHERNET_CLOSE_IDENTITY_REJECTED;
    }

    if (nethernet_identity_verify_host(allocator, description.identity.data, description.identity.size,
                                       description.fingerprint, thumbprint) != NETHERNET_STATUS_OK ||
        (trust_host != NULL && !trust_host(thumbprint, domain, trust_user))) {
        return NETHERNET_CLOSE_IDENTITY_REJECTED;
    }

    return NETHERNET_CLOSE_LOCAL;
}
