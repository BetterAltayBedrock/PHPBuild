<?php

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
