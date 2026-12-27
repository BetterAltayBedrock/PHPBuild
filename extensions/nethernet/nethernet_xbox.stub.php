<?php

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
 * @generate-class-entries
 * @undocumentable
 */

namespace BetterAltay\Nethernet;

/** Who may find and join a server that is published on Xbox Live. */
enum XboxJoinability: int
{
    /** Friends of the account and their friends. */
    case FriendsOfFriends = 0;
    /** Friends of the account. */
    case Friends = 1;
    /** Only who is invited. */
    case InviteOnly = 2;
}

/** Protocol spoken with the signaling service of the game. A server and its players must use the same. */
enum XboxSignaling: int
{
    /** The one of the game. */
    case JsonRpc = 0;
    /** The one older versions of the game used. */
    case WebSocket = 1;
}

/**
 * An Xbox account that is signed in. Runtime::signInXbox() makes it; it renews its tokens by itself. An account that
 * nobody holds, listeners included, is closed.
 *
 * @strict-properties
 * @not-serializable
 */
final class XboxAccount
{
    private function __construct() {}

    /**
     * Returns the ID, the name and the hash that prefixes authorization headers.
     *
     * @return array{xuid: string, gamertag: string, userHash: string}
     */
    public function profile(): array {}

    /** Closes the account. Close the listeners and sessions that use it first. */
    public function close(): void {}

    /** Whether it finished closing. */
    public function isClosed(): bool {}
}
