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

/** Returns the version of the libnethernet the extension was built with. */
function version(): string {}

/** What the methods of the extension throw when the network, and not the caller, is at fault. */
class NethernetException extends \RuntimeException
{
}

/**
 * A failure of the transport. getCode() is the integer value of $status.
 *
 * @strict-properties
 */
final class TransportException extends NethernetException
{
    /** What went wrong. */
    public readonly TransportStatus $status;

    /** Why the session of a dial() that failed was closed; null for every other failure. */
    public readonly ?CloseReason $closeReason;
}

/** What went wrong in the transport. */
enum TransportStatus: int
{
    /** An argument is out of range, or some do not go together. */
    case InvalidArgument = 1;
    /** The object is not in a state that allows the operation. */
    case InvalidState = 2;
    /** An internal buffer cannot hold the result. */
    case BufferTooSmall = 3;
    /** A message is larger than its channel or the peer accepts. */
    case MessageTooLarge = 4;
    /** The system or the memory budget of the runtime refused memory. */
    case OutOfMemory = 5;
    /** A limit, such as the number of watches, was reached. */
    case LimitReached = 6;
    /** The operation cannot go on now. */
    case WouldBlock = 7;
    /** The listener, session or account is closed. */
    case Closed = 8;
    /** The peer did not answer in time. */
    case TimedOut = 9;
    /** There is no network path to the peer. */
    case Unreachable = 10;
    /** The peer refused the connection. */
    case ConnectionRefused = 11;
    /** The peer reset the connection. */
    case ConnectionReset = 12;
    /** Another socket has the local address. */
    case AddressInUse = 13;
    /** The setup of DTLS, TLS or SCTP failed. */
    case HandshakeFailed = 14;
    /** The offer and the answer of a session could not be exchanged. */
    case SignalingFailed = 15;
    /** An identity is missing, invalid or not trusted. */
    case IdentityRejected = 16;
    /** The sign-in to Xbox Live or to the services of the game failed. */
    case AuthFailed = 17;
    /** Data does not follow its format. */
    case Malformed = 18;
    /** A cryptographic operation failed. */
    case CryptoFailure = 19;
    /** A call to the operating system failed. */
    case SystemFailure = 20;
    /** The named object does not exist. */
    case NotFound = 21;
}

/** Why a session closed. */
enum CloseReason: int
{
    /** This side closed it. */
    case Local = 0;
    /** The peer closed it. */
    case Remote = 1;
    /** The peer stopped answering. */
    case TimedOut = 2;
    /** No working path to the peer was found. */
    case Unreachable = 3;
    /** The setup of DTLS or SCTP failed or took too long. */
    case HandshakeFailed = 4;
    /** The offer and the answer could not be exchanged; a server that refuses a join is seen like this too. */
    case SignalingFailed = 5;
    /** The certificate or the identity of the peer was not accepted. */
    case IdentityRejected = 6;
    /** The peer sent data that breaks the protocol. */
    case ProtocolViolation = 7;
    /** A limit of memory or of a queue was passed. */
    case Overloaded = 8;
    /** The runtime was shutting down. */
    case RuntimeShutdown = 9;
}

/** The channel of a message. */
enum MessageChannel: int
{
    /** In order and sent again until it arrives. */
    case Reliable = 0;
    /** May be lost or arrive out of order. A message must fit in one packet. */
    case Unreliable = 1;
}

/** How a session was negotiated. */
enum SignalingForm: int
{
    /** Over HTTP or HTTPS at the address of the server. */
    case Endpoint = 0;
    /** Over UDP on the local network. */
    case Lan = 1;
    /** Through the signaling service of the game, with an Xbox account. */
    case Xbox = 2;
}

/** The least important level a logger receives. The values are the level names of PSR-3, "trace" and "off". */
enum LogLevel: string
{
    /** Every step: packets, frames and changes of state. */
    case Trace = "trace";
    case Debug = "debug";
    case Info = "info";
    case Notice = "notice";
    case Warning = "warning";
    case Error = "error";
    case Critical = "critical";
    case Alert = "alert";
    case Emergency = "emergency";
    /** Nothing. */
    case Off = "off";
}

/**
 * A player who asks to join, as the "filter" of Runtime::listen() receives it.
 *
 * @strict-properties
 * @not-serializable
 */
final class JoinRequest
{
    /** How the player reached the listener. */
    public readonly SignalingForm $form;

    /** Network ID the player gave itself. Anybody can send any. */
    public readonly string $networkId;

    /** Address the request came from, such as "203.0.113.7:50123". The session may use another. */
    public readonly string $remoteAddress;

    /** Whether the authentication service of the game signed the identity of the player. */
    public readonly bool $isPlayerVerified;

    /**
     * Claims of the player token as JSON, or null when the player brought none. Unless $isPlayerVerified is true the
     * player signed them itself, so they prove nothing.
     */
    public readonly ?string $playerClaims;

    private function __construct() {}
}

/**
 * Owns every listener and session of a thread and drives them.
 *
 * Network work happens only inside poll() and run(), on the thread that calls them. A round of either handles the
 * network, then resumes the Fibers whose wait ended, then calls the logger. Dropping the runtime closes all it owns.
 *
 * Methods that wait: listen(), dial(), dialLan(), dialXbox(), scanLan(), query(), signInXbox() and sleep() of this
 * class, Listener::accept(), Session::receive() and Session::drain(). They suspend the Fiber that calls them until
 * the runtime resumes it, and throw an Error, before they start anything, when they are called
 *  - outside a Fiber: start one with spawn();
 *  - from a callback of the runtime, see below;
 *  - while another Fiber waits in the same method of the same object.
 * A Fiber that waits belongs to the runtime. When the script resumes it, the method that waited throws an Error; what
 * the script throws into it comes out of that method. Either way nothing is left waiting.
 *
 * Callbacks: the logger, "filter", "trust", "onDeviceCode", "onRefreshToken" and "onSignedOut" are called in the
 * middle of a round.
 * They must return soon, because the network stands still meanwhile, and they cannot
 *  - call a method that waits, or poll() or run(): these throw an Error;
 *  - start, suspend or resume a Fiber, so not spawn() either: PHP throws a FiberError.
 * An exception that leaves a callback is reported as a warning, and a "filter" or "trust" that throws refuses. exit()
 * in a callback ends the script when the network work of the round is done.
 *
 * Options arrays: every method that takes one checks all of it before it starts. An option that is null counts as
 * absent. The methods throw
 *  - a ValueError for a key that is not listed, a value out of its range or a string that is not what it should be;
 *  - a TypeError for a value of another type; nothing is converted.
 * Addresses are an IP address and a port, such as "0.0.0.0:19132" or "[::]:19132"; host names are not resolved, and
 * port 0 lets the system choose. Durations are milliseconds.
 *
 * @strict-properties
 * @not-serializable
 */
final class Runtime
{
    /**
     * The stream can be read without waiting: it has data, a connection, its end or an error.
     *
     * @var int
     */
    public const WATCH_READABLE = 1;
    /**
     * The stream can be written to without waiting, or its peer is gone.
     *
     * @var int
     */
    public const WATCH_WRITABLE = 2;

    /**
     * @param int $memoryBudget Most bytes the network may hold, from 0; 0, the default, is no limit. Past it new
     *     sessions are refused and sessions that need memory close.
     * @param callable|null $logger callable(string $level, string $category, string $message, array $fields): void.
     *     Receives what the network has to say, at the end of each round; nothing by default. $level is the value of
     *     a LogLevel, which makes $psrLogger->log($level, $message, $fields) work as it is. $fields maps names to int,
     *     float, bool or string.
     * @param LogLevel $logLevel The least important level the logger receives; LogLevel::Info by default.
     *
     * @throws \ValueError When $memoryBudget is negative.
     * @throws TransportException When the system refuses what the runtime needs.
     */
    public function __construct(int $memoryBudget = 0, ?callable $logger = null, LogLevel $logLevel = LogLevel::Info) {}

    /**
     * Starts a Fiber for $task, which runs at once until it waits for the first time. An exception before that comes
     * out of spawn(); a later one comes out of the poll() or run() that resumed the Fiber.
     *
     * @throws \FiberError From a callback of the runtime.
     */
    public function spawn(callable $task, mixed ...$arguments): \Fiber {}

    /**
     * Runs rounds until stop() is called or no Fiber waits on the runtime.
     *
     * @throws \Error From a callback, or from a Fiber the runtime resumed: it is already running.
     * @throws \Throwable What a Fiber did not catch. The others keep waiting, so run() can be called again.
     */
    public function run(): void {}

    /** Makes run() return after its current round. */
    public function stop(): void {}

    /**
     * Runs one round. It waits for the network up to $timeoutMs, less when a sleeping Fiber is due before.
     *
     * A watch can be reported once more after its condition was dealt with, so read and write streams without blocking.
     *
     * @param int $timeoutMs From 0, the default, which does not wait, to 4294967295.
     *
     * @return array<int, int> The watches that are ready: identifier => WATCH_* conditions.
     *
     * @throws \ValueError When $timeoutMs is out of range.
     * @throws \Error From a callback, or from a Fiber the runtime resumed: it is already running.
     * @throws \Throwable What a Fiber did not catch.
     */
    public function poll(int $timeoutMs = 0): array {}

    /** Whether a Fiber waits on the runtime, which is what keeps run() going. */
    public function isActive(): bool {}

    /**
     * Watches a stream, for an event loop that is driven by poll(). Nothing is reported until setWatchInterest() asks
     * for it. A stream can be watched once at a time.
     *
     * Call cancelWatch() before closing the stream. The watch of a stream that was closed reports nothing more, and
     * keeps its identifier until cancelWatch().
     *
     * @param resource $stream Anything stream_select() takes; on Windows only sockets.
     *
     * @return int The identifier of the watch, from 1. That of a cancelled watch is given out again.
     *
     * @throws \TypeError When $stream is not an open stream.
     * @throws \ValueError When $stream cannot be selected.
     * @throws TransportException When the system cannot watch it, or TransportStatus::LimitReached when the runtime has
     *     no room for another watch.
     */
    public function watch($stream): int {}

    /**
     * Sets what a watch waits for.
     *
     * @param int $interest WATCH_READABLE, WATCH_WRITABLE or both joined with |; 0 pauses the watch.
     *
     * @throws \ValueError When $watch is not a watch of this runtime, its stream was closed (unless $interest is 0),
     *     or $interest has other bits.
     * @throws TransportException When the system refuses the change.
     */
    public function setWatchInterest(int $watch, int $interest): void {}

    /**
     * Stops watching. The stream stays open.
     *
     * @throws \ValueError When $watch is not a watch of this runtime.
     */
    public function cancelWatch(int $watch): void {}

    /** Makes a poll() that waits return now. Can be called from a handler of pcntl_signal(). */
    public function wake(): void {}

    /**
     * Suspends the calling Fiber for at least $milliseconds; 0 waits for the next round.
     *
     * @throws \ValueError When $milliseconds is negative.
     * @throws \Error Outside a Fiber or from a callback.
     */
    public function sleep(int $milliseconds): void {}

    /**
     * Opens a listener and waits until it serves. At least one of "endpoint", "lan" and "xbox" is needed.
     *
     * Where it listens:
     *  - endpoint: string. Address of the HTTP or HTTPS endpoint players dial. Not served by default.
     *  - lan: bool|string. Answer the discovery of the local network: true on "0.0.0.0:7551", the port the game asks,
     *    or an address. False by default.
     *  - xbox: XboxAccount. Accept players through Xbox Live with this account, which stays open while the listener is
     *    held. None by default.
     *  - sessionAddress: string. UDP address of the sessions, "0.0.0.0:0" by default. All sessions of the listener
     *    share its port, which must be reachable too, so behind a firewall give one. Two listeners cannot have the
     *    same.
     *  - networkId: string|int. Numeric ID for LAN and Xbox, from 0 to 18446744073709551615. 0, the default, picks a
     *    random one. Pass those above PHP_INT_MAX as decimal strings.
     *
     * Reaching it from outside:
     *  - publicAddresses: list<string>. Up to 4 addresses to announce besides those of the machine. None by default.
     *  - stunServers: list<string>. Up to 4 "stun:host[:port]" URLs asked for the public address. None by default.
     *  - turnServers: list<array>. Up to 4 relays, each an array of url: string, "turn:host[:port][?transport=udp|tcp]"
     *    or "turns:host[:port]", which is required, username: string, password: string, and trustAnchors: string, PEM
     *    certificates trusted for "turns:" instead of those of the system. None by default.
     *  - relayOnly: bool. Use only the relays, which hides the address of the machine. Needs "turnServers" or "xbox".
     *    False by default.
     *
     * Limits:
     *  - maxSessions: int, from 1 to 4294967295. Sessions open at once, 4096 by default.
     *  - offerRatePerAddress: int, from 0 to 100000. Joins a second that one address may try over the endpoint and the
     *    LAN, with bursts of as many; 5 by default, 0 is no limit. The addresses of one IPv6 /64 network count as one.
     *    Behind a proxy or a tunnel all players have the same address: raise it there, or set it to 0. Joins through
     *    Xbox come without an address, so only offerRateTotal limits them.
     *  - offerRateTotal: int, from 0 to 100000. Joins a second that all players together may try, with bursts of as
     *    many; 30 by default, 0 is no limit. The endpoint, the LAN and Xbox have a count each, and joins that
     *    offerRatePerAddress refused do not count.
     *  - limits: array. Limits of each session, all int from 0 to 4294967295, where 0 is the default:
     *     - handshakeTimeoutMs: longest setup of a session, 15000.
     *     - closeTimeoutMs: longest wait for the peer in a close, 3000.
     *     - sendQueueBytes: bytes queued before Session::send() returns false, 4194304.
     *     - receiveWindowBytes: bytes the peer may send ahead, 1048576.
     *     - receiveMessageBytes: largest reliable message accepted, 2560000.
     *     - maxMessageBytes: size of the SCTP messages announced to the peer, 262144.
     *
     * Joins past a rate are refused before "filter" is asked and before any signature is checked. Checking the identity
     * of one player takes several milliseconds on the thread that calls poll() or run(), and nothing else happens on it
     * meanwhile, so a server does well to drive the runtime on a thread of its own. The endpoint takes requests of up
     * to 64 KiB, and up to 16 connections at once from one address or one IPv6 /64 network.
     *
     * What players see, which announce() changes later:
     *  - name, level, version: string. Server name, world name and game version, empty by default.
     *  - protocol, players, maxPlayers, gameType: int, from 0 to 2147483647, 0 by default. gameType is 0 for survival,
     *    1 for creative and 2 for adventure.
     *
     * Identity of the server:
     *  - identityKey: string. Key of generateIdentityKey(), by which clients recognize the server. Without it the
     *    listener makes one that lasts as long as it does.
     *  - identityDomain: string. Domain shown with the key, "self" by default.
     *  - tlsCertificate, tlsPrivateKey: string. PEM certificate chain and key; with both, the endpoint is HTTPS. None
     *    by default.
     *
     * Identity of the players:
     *  - requirePlayerIdentity: bool. Refuse players whose identity the authentication service did not sign. False by
     *    default.
     *  - downloadServiceKeys: bool. Download the keys that check those signatures. True by default; without keys no
     *    player is verified.
     *  - serviceKeys: string. The keys, as a JWK Set in JSON, instead of downloading them.
     *  - serviceDiscoveryUrl: string. Document that says where the keys are, an https URL; that of the game by default.
     *  - serviceIssuer: string. Issuer the player tokens must name; taken from the document by default. It must be an
     *    https URL when the keys are downloaded.
     *  - serviceKeysRefreshMs: int, from 1 to 4294967295. Time between downloads, 1800000 by default.
     *  - trustAnchors: string. PEM certificates trusted for the downloads instead of those of the system.
     *  - filter: callable(JoinRequest $join): bool. Whether to admit a player; see the rules for callbacks above. Every
     *    player is admitted by default.
     *
     * With "xbox":
     *  - publishXboxSession: bool. Publish the server to the friends of the account. True by default.
     *  - xboxJoinability: XboxJoinability. Who may find and join it, XboxJoinability::FriendsOfFriends by default.
     *  - xboxSignaling: XboxSignaling. Protocol of the signaling service, XboxSignaling::JsonRpc by default.
     *
     * @throws \ValueError For an unknown option or a value that is not valid.
     * @throws \TypeError For an option of the wrong type.
     * @throws \Error Outside a Fiber or from a callback.
     * @throws TransportException When it cannot serve: TransportStatus::AddressInUse for a port that is taken,
     *     InvalidArgument for options that do not go together, a certificate or a URL that cannot be read, Closed for
     *     an Xbox account that was closed.
     */
    public function listen(array $options): Listener {}

    /**
     * Opens a session to the endpoint of a server and waits until it is open.
     *
     * Options:
     *  - host: string. Name for the Host header and for the certificate over HTTPS; $address by default.
     *  - https: bool. Use HTTPS. False by default.
     *  - trustAnchors: string. PEM certificates trusted for HTTPS instead of those of the system.
     *  - networkId: string. ID to go by, 1 to 64 characters without "/". A random number by default.
     *  - playerToken: string. Token of the authentication service; without it the player signs its own identity. Needs
     *    "playerKey".
     *  - playerKey: string. The key the token names, in the format of generateIdentityKey(). A new one by default.
     *  - playerDomain: string. Issuer of the token; that of the game by default.
     *  - trust: callable(string $thumbprint, string $domain): bool. Whether to trust the key of a server reached over
     *    plain HTTP, given its hexadecimal thumbprint, see identityThumbprint(), and its domain; see the rules for
     *    callbacks above. Every server is trusted by default, which does not protect from who can alter the traffic.
     *  - timeoutMs: int, from 1 to 4294967295. Longest wait for the answer of the server, 10000 by default. The setup
     *    that follows has its own limit, "handshakeTimeoutMs".
     *  - localAddress: string. UDP address of the session, "0.0.0.0:0" by default.
     *  - limits: array. As for listen().
     *  - turnServers: list<array>. As for listen().
     *  - relayOnly: bool. Use only the relays. False by default.
     *
     * @throws \ValueError When $address is not an address, for an unknown option or a value that is not valid.
     * @throws \TypeError For an option of the wrong type.
     * @throws \Error Outside a Fiber or from a callback.
     * @throws TransportException When the session does not open; its $closeReason says why.
     */
    public function dial(string $address, array $options = []): Session {}

    /**
     * Opens a session to a server of the local network and waits until it is open.
     *
     * Options:
     *  - networkId: string|int. Numeric ID to go by, from 0 to 18446744073709551615. 0, the default, picks a random
     *    one.
     *  - signalingAddress: string. UDP address of the negotiation, "0.0.0.0:0" by default.
     *  - trust: callable(string $thumbprint, string $domain): bool. As for dial(); $domain is "". With it, a server
     *    that shows no identity is refused without asking.
     *  - playerToken, playerKey, playerDomain, timeoutMs, localAddress, limits, turnServers, relayOnly: as for dial().
     *
     * @param string $address "address" of a server of scanLan().
     * @param string $serverNetworkId "networkId" of that server, a decimal number from 1 to 18446744073709551615.
     *
     * @throws \ValueError When $address or $serverNetworkId is not valid, for an unknown option or a value that is not
     *     valid.
     * @throws \TypeError For an option of the wrong type.
     * @throws \Error Outside a Fiber or from a callback.
     * @throws TransportException When the session does not open; its $closeReason says why.
     */
    public function dialLan(string $address, string $serverNetworkId, array $options = []): Session {}

    /**
     * Opens a session to a server published on Xbox Live and waits until it is open.
     *
     * Options:
     *  - networkId: string. ID to go by. A random one by default.
     *  - xboxSignaling: XboxSignaling. Protocol of the signaling service, which must be that of the server;
     *    XboxSignaling::JsonRpc by default.
     *  - serviceIdentity: bool. Prove the player with a token of the authentication service. True by default.
     *  - timeoutMs: int, from 1 to 4294967295. Longest wait for the service and the server, 30000 by default.
     *  - trust: callable(string $thumbprint, string $domain): bool. As for dial(); $domain is $serverNetworkId. With it,
     *    a server that shows no identity is refused without asking.
     *  - localAddress, limits, turnServers, relayOnly: as for dial(). The relays of the service are used too.
     *
     * @param string $serverNetworkId Address of the server as its Xbox session names it: "PmsgId" with
     *     XboxSignaling::JsonRpc, "NetherNetId" with XboxSignaling::WebSocket.
     *
     * @throws \ValueError When $serverNetworkId has a null byte, for an unknown option or a value that is not valid.
     * @throws \TypeError For an option of the wrong type.
     * @throws \Error Outside a Fiber or from a callback.
     * @throws TransportException When the account is closed or the session does not open; its $closeReason says why.
     */
    public function dialXbox(XboxAccount $account, string $serverNetworkId, array $options = []): Session {}

    /**
     * Looks for servers on the local network and waits until the scan ends. Each is listed once, up to 256 of them.
     *
     * Options:
     *  - durationMs: int, from 1 to 4294967295. Length of the scan, 3000 by default.
     *  - intervalMs: int, from 1 to 4294967295. Time between requests, 1000 by default.
     *  - localAddress: string. UDP address to ask from, "0.0.0.0:0" by default.
     *  - broadcastAddress: string. Address to ask, "255.255.255.255:7551" by default.
     *
     * @return list<array{
     *     networkId: string, address: string, name: string, level: string, version: string, protocol: int,
     *     players: int, maxPlayers: int, gameType: int, editorWorld: bool, hardcore: bool, acceptsOnlineAuth: bool,
     *     acceptsSelfSignedAuth: bool
     * }>
     *
     * @throws \ValueError For an unknown option or a value that is not valid.
     * @throws \TypeError For an option of the wrong type.
     * @throws \Error Outside a Fiber or from a callback.
     * @throws TransportException When the scan cannot start.
     */
    public function scanLan(array $options = []): array {}

    /**
     * Asks the endpoint of a server what it announces and waits for the answer.
     *
     * Options:
     *  - host: string. As for dial().
     *  - https: bool. Use HTTPS. False by default.
     *  - trustAnchors: string. PEM certificates trusted for HTTPS instead of those of the system.
     *  - timeoutMs: int, from 1 to 4294967295. Longest wait, 10000 by default.
     *
     * @return array{
     *     name: string, level: string, version: string, protocol: int, players: int, maxPlayers: int, gameType: int
     * }
     *
     * @throws \ValueError When $address is not an address, for an unknown option or a value that is not valid.
     * @throws \TypeError For an option of the wrong type.
     * @throws \Error Outside a Fiber or from a callback.
     * @throws TransportException When the server does not answer, or not with an announcement.
     */
    public function query(string $address, array $options = []): array {}

    /**
     * Signs an Xbox account in and waits until it is ready, which without a refresh token is as long as a person takes
     * to enter a code. "refreshToken" or "onDeviceCode" is needed.
     *
     * Options:
     *  - refreshToken: string. Token "onRefreshToken" received in an earlier sign-in.
     *  - onDeviceCode: callable(string $verificationUri, string $userCode, int $expiresIn): void. Told the page to
     *    open, the code to enter there and the seconds it is valid.
     *  - onRefreshToken: callable(string $refreshToken): void. Told every new token, also long after the sign-in.
     *    Whoever has the token has the account.
     *  - onSignedOut: callable(): void. Told, after the sign-in was complete, that the service refused the saved token,
     *    so a person has to sign in again. With "onDeviceCode" a new code follows at once. Without it the account does
     *    nothing more: listeners that use it work until their tokens expire, so close it and call signInXbox() again
     *    with a new token.
     *  - clientId, deviceType, deviceVersion, userAgent, gameVersion: string. What the sign-in goes by; the game for
     *    Android by default.
     *  - trustAnchors: string. PEM certificates trusted for the services instead of those of the system.
     *  - timeoutMs: int, from 1 to 4294967295. Longest wait for each request, 30000 by default.
     *  - endpoints: array. Addresses of services to use instead of the real ones, all string: liveDeviceCode,
     *    liveToken, deviceAuthenticate, sisuAuthorize, xstsAuthorize, playfab, discovery, sessionDirectory and
     *    realTimeActivity. The secrets of the account are sent to them.
     *
     * The callables follow the rules for callbacks above.
     *
     * @throws \ValueError For an unknown option or a value that is not valid.
     * @throws \TypeError For an option of the wrong type.
     * @throws \Error Outside a Fiber or from a callback.
     * @throws TransportException When the sign-in fails: TransportStatus::AuthFailed when it is refused, TimedOut when
     *     the code expired, InvalidArgument without "refreshToken" and "onDeviceCode".
     */
    public function signInXbox(array $options = []): XboxAccount {}

    /**
     * Returns the bytes the network holds, the most it held, the times the budget refused it memory and the tasks it
     * ran.
     *
     * @return array{memoryInUse: int, memoryPeak: int, memoryRefusals: int, tasksExecuted: int}
     */
    public function metrics(): array {}

    /**
     * Makes the private key of an identity, as binary, for "identityKey" and "playerKey". Keep it secret.
     *
     * @throws TransportException When the system has no randomness to give.
     */
    public static function generateIdentityKey(): string {}

    /**
     * Returns the hexadecimal thumbprint of the public half of an identity key, as "trust" receives it.
     *
     * @throws \ValueError When $identityKey is not the size of a key.
     * @throws TransportException When it is not a key.
     */
    public static function identityThumbprint(string $identityKey): string {}
}

/**
 * Accepts players. Runtime::listen() makes it. A listener that nobody holds is closed.
 *
 * @strict-properties
 * @not-serializable
 */
final class Listener
{
    private function __construct() {}

    /**
     * Waits for the next session that opened; null once the listener is closed.
     *
     * @throws \Error Outside a Fiber, from a callback, or while another Fiber waits in accept().
     */
    public function accept(): ?Session {}

    /** Stops accepting and closes the sessions it accepted. */
    public function close(): void {}

    /** Whether it finished closing. */
    public function isClosed(): bool {}

    /** Address the endpoint is served on, or "" when it is not served or the listener is closed. */
    public function endpointAddress(): string {}

    /** Address LAN discovery is answered on, or "" when it is not answered or the listener is closed. */
    public function lanAddress(): string {}

    /** Network ID of LAN and Xbox, a decimal number, or "" once the listener is closed. */
    public function networkId(): string {}

    /**
     * Changes what players see. The keys are "name", "level", "version", "protocol", "players", "maxPlayers" and
     * "gameType", as for Runtime::listen(). What is left out goes back to what listen() was given.
     *
     * @throws \ValueError For an unknown key or a value that is not valid.
     * @throws \TypeError For a value of the wrong type.
     * @throws TransportException When the listener is closed.
     */
    public function announce(array $announcement): void {}
}

/**
 * A connection to one peer. The dial methods of Runtime and Listener::accept() return it. A session that nobody holds
 * is closed.
 *
 * @strict-properties
 * @not-serializable
 */
final class Session
{
    private function __construct() {}

    /**
     * Waits for the next message; null once the session is closed and its messages are read. A session that lets 64 MiB
     * of messages pile up unread is closed.
     *
     * @param MessageChannel|null $channel Receives the channel the message came on.
     *
     * @throws \Error Outside a Fiber, from a callback, or while another Fiber waits in receive().
     */
    public function receive(?MessageChannel &$channel = null): ?string {}

    /**
     * Queues a message. It does not wait, so it can be called anywhere, callbacks included.
     *
     * @return bool False when the send queue is full and the message was not queued: wait with drain() and send again.
     *
     * @throws TransportException When the session is closed (TransportStatus::Closed) or the message is too large for
     *     the channel (TransportStatus::MessageTooLarge).
     */
    public function send(string $message, MessageChannel $channel = MessageChannel::Reliable): bool {}

    /**
     * Waits until the send queue has room again.
     *
     * @return bool False when the session closed meanwhile.
     *
     * @throws \Error Outside a Fiber, from a callback, or while another Fiber waits in drain().
     */
    public function drain(): bool {}

    /** Sends what is queued and closes; receive() returns null once that is done. */
    public function close(): void {}

    public function isOpen(): bool {}

    /** Why it closed, or null while it is open. */
    public function closeReason(): ?CloseReason {}

    /** How it was negotiated. */
    public function form(): SignalingForm {}

    /** Address of the peer, or "" once it is closed. */
    public function remoteAddress(): string {}

    /** Network ID of the peer, or "" once it is closed. */
    public function networkId(): string {}

    /** Claims of the player token as JSON, as in JoinRequest::$playerClaims; null in a session that was dialed. */
    public function playerClaims(): ?string {}

    /** Whether the authentication service of the game signed the identity of the player. */
    public function isPlayerVerified(): bool {}

    /**
     * Returns the round trip in milliseconds, the bytes queued and not yet acknowledged, and the messages and bytes of
     * each direction. All are 0 once the session is closed.
     *
     * @return array{
     *     roundTripMs: int, sendQueueBytes: int, messagesReceived: int, messagesSent: int, bytesReceived: int,
     *     bytesSent: int
     * }
     */
    public function metrics(): array {}
}
