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
 * @file nethernet_keys.h
 * @brief Names of the options, of the keys of the arrays, of the properties and of the PHP methods the extension uses.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_KEYS_H
#define NETHERNET_KEYS_H

#define NETHERNET_KEY_ACCEPTS_ONLINE_AUTH      "acceptsOnlineAuth"
#define NETHERNET_KEY_ACCEPTS_SELF_SIGNED_AUTH "acceptsSelfSignedAuth"
#define NETHERNET_KEY_ADDRESS                  "address"
#define NETHERNET_KEY_BROADCAST_ADDRESS        "broadcastAddress"
#define NETHERNET_KEY_BYTES_RECEIVED           "bytesReceived"
#define NETHERNET_KEY_BYTES_SENT               "bytesSent"
#define NETHERNET_KEY_CLIENT_ID                "clientId"
#define NETHERNET_KEY_CLOSE_TIMEOUT_MS         "closeTimeoutMs"
#define NETHERNET_KEY_DEVICE_AUTHENTICATE      "deviceAuthenticate"
#define NETHERNET_KEY_DEVICE_TYPE              "deviceType"
#define NETHERNET_KEY_DEVICE_VERSION           "deviceVersion"
#define NETHERNET_KEY_DISCOVERY                "discovery"
#define NETHERNET_KEY_DOWNLOAD_SERVICE_KEYS    "downloadServiceKeys"
#define NETHERNET_KEY_DURATION_MS              "durationMs"
#define NETHERNET_KEY_EDITOR_WORLD             "editorWorld"
#define NETHERNET_KEY_ENDPOINT                 "endpoint"
#define NETHERNET_KEY_ENDPOINTS                "endpoints"
#define NETHERNET_KEY_FILTER                   "filter"
#define NETHERNET_KEY_GAMERTAG                 "gamertag"
#define NETHERNET_KEY_GAME_TYPE                "gameType"
#define NETHERNET_KEY_GAME_VERSION             "gameVersion"
#define NETHERNET_KEY_HANDSHAKE_TIMEOUT_MS     "handshakeTimeoutMs"
#define NETHERNET_KEY_HARDCORE                 "hardcore"
#define NETHERNET_KEY_HOST                     "host"
#define NETHERNET_KEY_HTTPS                    "https"
#define NETHERNET_KEY_IDENTITY_DOMAIN          "identityDomain"
#define NETHERNET_KEY_IDENTITY_KEY             "identityKey"
#define NETHERNET_KEY_INTERVAL_MS              "intervalMs"
#define NETHERNET_KEY_LAN                      "lan"
#define NETHERNET_KEY_LEVEL                    "level"
#define NETHERNET_KEY_LIMITS                   "limits"
#define NETHERNET_KEY_LIVE_DEVICE_CODE         "liveDeviceCode"
#define NETHERNET_KEY_LIVE_TOKEN               "liveToken"
#define NETHERNET_KEY_LOCAL_ADDRESS            "localAddress"
#define NETHERNET_KEY_MAX_MESSAGE_BYTES        "maxMessageBytes"
#define NETHERNET_KEY_MAX_PLAYERS              "maxPlayers"
#define NETHERNET_KEY_MAX_SESSIONS             "maxSessions"
#define NETHERNET_KEY_MEMORY_IN_USE            "memoryInUse"
#define NETHERNET_KEY_MEMORY_PEAK              "memoryPeak"
#define NETHERNET_KEY_MEMORY_REFUSALS          "memoryRefusals"
#define NETHERNET_KEY_MESSAGES_RECEIVED        "messagesReceived"
#define NETHERNET_KEY_MESSAGES_SENT            "messagesSent"
#define NETHERNET_KEY_NAME                     "name"
#define NETHERNET_KEY_NETWORK_ID               "networkId"
#define NETHERNET_KEY_OFFER_RATE_PER_ADDRESS   "offerRatePerAddress"
#define NETHERNET_KEY_OFFER_RATE_TOTAL         "offerRateTotal"
#define NETHERNET_KEY_ON_DEVICE_CODE           "onDeviceCode"
#define NETHERNET_KEY_ON_REFRESH_TOKEN         "onRefreshToken"
#define NETHERNET_KEY_ON_SIGNED_OUT            "onSignedOut"
#define NETHERNET_KEY_PASSWORD                 "password"
#define NETHERNET_KEY_PLAYERS                  "players"
#define NETHERNET_KEY_PLAYER_DOMAIN            "playerDomain"
#define NETHERNET_KEY_PLAYER_KEY               "playerKey"
#define NETHERNET_KEY_PLAYER_TOKEN             "playerToken"
#define NETHERNET_KEY_PLAYFAB                  "playfab"
#define NETHERNET_KEY_PROTOCOL                 "protocol"
#define NETHERNET_KEY_PUBLIC_ADDRESSES         "publicAddresses"
#define NETHERNET_KEY_PUBLISH_XBOX_SESSION     "publishXboxSession"
#define NETHERNET_KEY_REAL_TIME_ACTIVITY       "realTimeActivity"
#define NETHERNET_KEY_RECEIVE_MESSAGE_BYTES    "receiveMessageBytes"
#define NETHERNET_KEY_RECEIVE_WINDOW_BYTES     "receiveWindowBytes"
#define NETHERNET_KEY_REFRESH_TOKEN            "refreshToken"
#define NETHERNET_KEY_RELAY_ONLY               "relayOnly"
#define NETHERNET_KEY_REQUIRE_PLAYER_IDENTITY  "requirePlayerIdentity"
#define NETHERNET_KEY_ROUND_TRIP_MS            "roundTripMs"
#define NETHERNET_KEY_SEND_QUEUE_BYTES         "sendQueueBytes"
#define NETHERNET_KEY_SERVICE_DISCOVERY_URL    "serviceDiscoveryUrl"
#define NETHERNET_KEY_SERVICE_IDENTITY         "serviceIdentity"
#define NETHERNET_KEY_SERVICE_ISSUER           "serviceIssuer"
#define NETHERNET_KEY_SERVICE_KEYS             "serviceKeys"
#define NETHERNET_KEY_SERVICE_KEYS_REFRESH_MS  "serviceKeysRefreshMs"
#define NETHERNET_KEY_SESSION_ADDRESS          "sessionAddress"
#define NETHERNET_KEY_SESSION_DIRECTORY        "sessionDirectory"
#define NETHERNET_KEY_SIGNALING_ADDRESS        "signalingAddress"
#define NETHERNET_KEY_SISU_AUTHORIZE           "sisuAuthorize"
#define NETHERNET_KEY_STUN_SERVERS             "stunServers"
#define NETHERNET_KEY_TASKS_EXECUTED           "tasksExecuted"
#define NETHERNET_KEY_TIMEOUT_MS               "timeoutMs"
#define NETHERNET_KEY_TLS_CERTIFICATE          "tlsCertificate"
#define NETHERNET_KEY_TLS_PRIVATE_KEY          "tlsPrivateKey"
#define NETHERNET_KEY_TRUST                    "trust"
#define NETHERNET_KEY_TRUST_ANCHORS            "trustAnchors"
#define NETHERNET_KEY_TURN_SERVERS             "turnServers"
#define NETHERNET_KEY_URL                      "url"
#define NETHERNET_KEY_USERNAME                 "username"
#define NETHERNET_KEY_USER_AGENT               "userAgent"
#define NETHERNET_KEY_USER_HASH                "userHash"
#define NETHERNET_KEY_VERSION                  "version"
#define NETHERNET_KEY_XBOX                     "xbox"
#define NETHERNET_KEY_XBOX_JOINABILITY         "xboxJoinability"
#define NETHERNET_KEY_XBOX_SIGNALING           "xboxSignaling"
#define NETHERNET_KEY_XSTS_AUTHORIZE           "xstsAuthorize"
#define NETHERNET_KEY_XUID                     "xuid"
#define NETHERNET_PROPERTY_CLOSE_REASON        "closeReason"
#define NETHERNET_PROPERTY_CODE                "code"
#define NETHERNET_PROPERTY_FORM                "form"
#define NETHERNET_PROPERTY_IS_PLAYER_VERIFIED  "isPlayerVerified"
#define NETHERNET_PROPERTY_MESSAGE             "message"
#define NETHERNET_PROPERTY_NETWORK_ID          "networkId"
#define NETHERNET_PROPERTY_PLAYER_CLAIMS       "playerClaims"
#define NETHERNET_PROPERTY_REMOTE_ADDRESS      "remoteAddress"
#define NETHERNET_PROPERTY_STATUS              "status"
#define NETHERNET_METHOD_RESUME                "resume"
#define NETHERNET_METHOD_START                 "start"
#define NETHERNET_METHOD_SUSPEND               "suspend"

#endif /* NETHERNET_KEYS_H */
