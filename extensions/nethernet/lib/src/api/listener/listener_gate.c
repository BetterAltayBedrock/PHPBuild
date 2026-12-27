/*
 * Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file listener_gate.c
 * @brief Rate of offers of a listener, per address and per signaling form.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "api/listener/listener_gate.h"

#include <stdalign.h>
#include <string.h>

#include "core/memory/allocation.h"

#define GATE_TOKEN       1000u                /**< Thousandths in one offer. */
#define GATE_FNV_OFFSET  UINT32_C(2166136261) /**< FNV-1a offset basis. */
#define GATE_FNV_PRIME   UINT32_C(16777619)   /**< FNV-1a prime. */
#define GATE_IPV4_LENGTH 4u
#define GATE_IPV6_LENGTH 8u /**< The /64 prefix: a customer holds at least that, so single addresses say nothing. */

nethernet_status nethernet_listener_gate_init(nethernet_listener_gate *gate, const nethernet_allocator *allocator,
                                              const uint32_t rate_per_address, const uint32_t rate_total)
{
    memset(gate, 0, sizeof(*gate));
    gate->allocator = allocator;
    gate->rate_per_address = rate_per_address;
    gate->rate_total = rate_total;

    for (size_t form = 0; form < NETHERNET_LISTENER_GATE_FORMS; form++) {
        gate->totals[form].tokens = rate_total * GATE_TOKEN;
    }

    if (rate_per_address == 0) {
        return NETHERNET_STATUS_OK;
    }

    gate->entries = nethernet_allocate_zeroed(allocator,
                                              NETHERNET_LISTENER_GATE_SLOTS * sizeof(nethernet_listener_gate_entry),
                                              alignof(nethernet_listener_gate_entry));

    return gate->entries != NULL ? NETHERNET_STATUS_OK : NETHERNET_STATUS_OUT_OF_MEMORY;
}

void nethernet_listener_gate_dispose(nethernet_listener_gate *gate)
{
    if (gate->entries != NULL) {
        nethernet_release(gate->allocator, gate->entries,
                          NETHERNET_LISTENER_GATE_SLOTS * sizeof(nethernet_listener_gate_entry));
    }

    memset(gate, 0, sizeof(*gate));
}

/* Bytes of an address that tell one peer from another. */
static size_t gate_length(const nethernet_address *peer)
{
    return peer->family == NETHERNET_ADDRESS_IPV4 ? GATE_IPV4_LENGTH : GATE_IPV6_LENGTH;
}

/* FNV-1a of those bytes; the slot the address starts probing from. */
static uint32_t gate_hash(const nethernet_address *peer)
{
    uint32_t hash = GATE_FNV_OFFSET ^ (uint32_t)peer->family;

    for (size_t index = 0; index < gate_length(peer); index++) {
        hash ^= peer->ip[index];
        hash *= GATE_FNV_PRIME;
    }

    return hash;
}

/* Finds the entry of an address, or takes a free slot, or the slot idle longest among the probes. */
static nethernet_listener_gate_entry *gate_entry(const nethernet_listener_gate *gate, const nethernet_address *peer)
{
    const uint32_t start = gate_hash(peer);
    nethernet_listener_gate_entry *oldest = NULL;

    for (uint32_t probe = 0; probe < NETHERNET_LISTENER_GATE_PROBES; probe++) {
        nethernet_listener_gate_entry *const entry = &gate->entries[(start + probe) % NETHERNET_LISTENER_GATE_SLOTS];

        if (entry->family == (uint8_t)peer->family && memcmp(entry->ip, peer->ip, gate_length(peer)) == 0) {
            return entry;
        }

        if (entry->family == 0) {
            oldest = entry;

            break;
        }

        if (oldest == NULL || entry->bucket.refilled_ms < oldest->bucket.refilled_ms) {
            oldest = entry;
        }
    }

    memset(oldest, 0, sizeof(*oldest));

    return oldest;
}

/* Refills a bucket up to now and takes one offer from it. */
static bool gate_take(nethernet_listener_bucket *bucket, const uint32_t rate, const uint64_t now_ms)
{
    if (now_ms > bucket->refilled_ms) {
        /* rate offers a second are rate thousandths a millisecond. */
        const uint64_t burst = (uint64_t)rate * GATE_TOKEN;
        const uint64_t tokens = bucket->tokens + ((now_ms - bucket->refilled_ms) * rate);

        bucket->tokens = (uint32_t)(tokens < burst ? tokens : burst);
        bucket->refilled_ms = now_ms;
    }

    if (bucket->tokens < GATE_TOKEN) {
        return false;
    }

    bucket->tokens -= GATE_TOKEN;

    return true;
}

static bool gate_admit_address(const nethernet_listener_gate *gate, const nethernet_address *peer,
                               const uint64_t now_ms)
{
    if (gate->entries == NULL || (peer->family != NETHERNET_ADDRESS_IPV4 && peer->family != NETHERNET_ADDRESS_IPV6)) {
        return true;
    }

    nethernet_listener_gate_entry *const entry = gate_entry(gate, peer);

    if (entry->family == 0) {
        entry->family = (uint8_t)peer->family;
        memcpy(entry->ip, peer->ip, gate_length(peer));
        entry->bucket = (nethernet_listener_bucket){.tokens = gate->rate_per_address * GATE_TOKEN,
                                                    .refilled_ms = now_ms};
    }

    return gate_take(&entry->bucket, gate->rate_per_address, now_ms);
}

bool nethernet_listener_gate_admit(nethernet_listener_gate *gate, const nethernet_signaling_form form,
                                   const nethernet_address *peer, const uint64_t now_ms)
{
    return gate_admit_address(gate, peer, now_ms) &&
           (gate->rate_total == 0 || gate_take(&gate->totals[form], gate->rate_total, now_ms));
}
