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
 * @file listener_gate.h
 * @brief Rate of offers of a listener: token buckets per IPv4 address or IPv6 /64 prefix and per signaling form,
 * checked before any signature.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_LISTENER_LISTENER_GATE_H
#define NETHERNET_API_LISTENER_LISTENER_GATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/session.h"
#include "nethernet/status.h"

/** @brief Offers still allowed: refilled with the rate, with bursts of as many as a second brings. */
typedef struct nethernet_listener_bucket {
    uint32_t tokens;      /**< Thousandths of an offer left. */
    uint64_t refilled_ms; /**< Time of the last refill. */
} nethernet_listener_bucket;

/** @brief One address or prefix the gate remembers. */
typedef struct nethernet_listener_gate_entry {
    uint8_t ip[8];                    /**< IPv4 address in the first four bytes, or IPv6 /64 prefix. */
    uint8_t family;                   /**< NETHERNET_ADDRESS_IPV4 or NETHERNET_ADDRESS_IPV6; zero for a free slot. */
    nethernet_listener_bucket bucket; /**< What the address may still offer. */
} nethernet_listener_gate_entry;

/** @brief Signaling forms the gate counts apart. */
#define NETHERNET_LISTENER_GATE_FORMS ((size_t)NETHERNET_SIGNALING_XBOX + 1u)

/**
 * @brief Offers per second: per address first, then for the listener as a whole.
 *
 * Only an offer its address may still make spends the total, or one flooding address would take it from everybody. The
 * total is counted apart for each signaling form for the same reason: the source of a LAN datagram may be forged and
 * an Xbox offer has no address, so neither may shut out the players of the endpoint.
 */
typedef struct nethernet_listener_gate {
    const nethernet_allocator *allocator;   /**< Provider of @c entries. */
    nethernet_listener_gate_entry *entries; /**< NETHERNET_LISTENER_GATE_SLOTS slots, or null without a rate per
                                                 address. */
    uint32_t rate_per_address;              /**< Offers per second per address; zero for no limit. */
    uint32_t rate_total;                    /**< Offers per second of each form; zero for no limit. */
    nethernet_listener_bucket totals[NETHERNET_LISTENER_GATE_FORMS]; /**< What each form may still offer. */
} nethernet_listener_gate;

/** @brief Slots of the table: more addresses than this replace the one idle longest among their neighbours. */
#define NETHERNET_LISTENER_GATE_SLOTS 4096u

/** @brief Probes to find an address or its place. */
#define NETHERNET_LISTENER_GATE_PROBES 16u

/**
 * @brief Prepares a gate.
 *
 * @param gate             Gate.
 * @param allocator        Provider.
 * @param rate_per_address Offers per second per address; zero for no limit.
 * @param rate_total       Offers per second of each signaling form; zero for no limit.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_listener_gate_init(nethernet_listener_gate *gate, const nethernet_allocator *allocator,
                                              uint32_t rate_per_address, uint32_t rate_total);

/** @brief Releases a gate. */
void nethernet_listener_gate_dispose(nethernet_listener_gate *gate);

/**
 * @brief Counts one offer.
 *
 * @param gate   Gate.
 * @param form   Signaling form of the offer.
 * @param peer   Address the offer came from; an unspecified one counts only against the total.
 * @param now_ms Monotonic time.
 * @return False when the address or the form made more offers than its rate allows.
 */
bool nethernet_listener_gate_admit(nethernet_listener_gate *gate, nethernet_signaling_form form,
                                   const nethernet_address *peer, uint64_t now_ms);

#endif /* NETHERNET_API_LISTENER_LISTENER_GATE_H */
