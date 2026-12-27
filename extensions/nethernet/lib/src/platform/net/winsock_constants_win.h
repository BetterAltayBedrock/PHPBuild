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
 * @file winsock_constants_win.h
 * @brief Winsock control codes and flags as unsigned constants.
 */

#ifndef NETHERNET_PLATFORM_NET_WINSOCK_CONSTANTS_WIN_H
#define NETHERNET_PLATFORM_NET_WINSOCK_CONSTANTS_WIN_H

/*
 * The SDK builds these values with signed arithmetic inside its macros (_IOW, _WSAIORW, MAKEWORD). The values are part
 * of the Winsock ABI and never change.
 */

/** @brief Winsock version 2.2, as MAKEWORD(2, 2) encodes it for WSAStartup. */
#define NETHERNET_WINSOCK_VERSION_2_2 0x0202u

/** @brief FIONBIO: ioctlsocket command that switches a socket to non-blocking mode. */
#define NETHERNET_WINSOCK_FIONBIO 0x8004667Eu

/** @brief SIO_UDP_CONNRESET: WSAIoctl code that controls reporting of ICMP port unreachable on UDP sockets. */
#define NETHERNET_WINSOCK_SIO_UDP_CONNRESET 0x9800000Cu

/** @brief SIO_UDP_NETRESET: WSAIoctl code that controls reporting of ICMP time exceeded on UDP sockets. */
#define NETHERNET_WINSOCK_SIO_UDP_NETRESET 0x9800000Fu

/** @brief SIO_GET_EXTENSION_FUNCTION_POINTER: WSAIoctl code that returns an extension function such as AcceptEx. */
#define NETHERNET_WINSOCK_SIO_GET_EXTENSION_FUNCTION_POINTER 0xC8000006u

#endif /* NETHERNET_PLATFORM_NET_WINSOCK_CONSTANTS_WIN_H */
