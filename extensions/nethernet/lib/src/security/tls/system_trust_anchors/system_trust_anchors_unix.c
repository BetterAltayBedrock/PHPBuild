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
 * @file system_trust_anchors_unix.c
 * @brief Trusted certificate authorities from the PEM bundle of the distribution.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>

#include "core/memory/allocation.h"
#include "security/tls/system_trust_anchors/system_trust_anchors_os.h"

#define UNIX_VALUE_SSL_CERT_FILE "SSL_CERT_FILE"

enum { bundle_limit = 8 * 1024 * 1024 };

static const char *const bundle_paths[] = {
    "/etc/ssl/certs/ca-certificates.crt",
    "/etc/pki/tls/certs/ca-bundle.crt",
    "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",
    "/etc/ssl/ca-bundle.pem",
    "/etc/ssl/cert.pem",
    "/usr/local/share/certs/ca-root-nss.crt",
};

/* Reads a whole file into a terminated buffer, as PEM parsing requires. */
static uint8_t *anchors_read_file(const nethernet_allocator *allocator, const char *path, size_t *out_capacity)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return NULL;
    }

    uint8_t *buffer = NULL;
    long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;

    if (length > 0 && length < bundle_limit && fseek(file, 0, SEEK_SET) == 0) {
        size_t size = (size_t)length;
        /* The zeroed extra byte terminates the text. */
        buffer = nethernet_allocate_zeroed(allocator, size + 1, 1);

        if (buffer != NULL && fread(buffer, 1, size, file) != size) {
            nethernet_release(allocator, buffer, size + 1);
            buffer = NULL;
        }

        if (buffer != NULL) {
            *out_capacity = size + 1;
        }
    }

    (void)fclose(file);

    return buffer;
}

static bool anchors_load_bundle(const nethernet_allocator *allocator, const char *path, mbedtls_x509_crt *chain)
{
    size_t capacity = 0;
    uint8_t *buffer = anchors_read_file(allocator, path, &capacity);

    if (buffer == NULL) {
        return false;
    }

    int result = mbedtls_x509_crt_parse(chain, buffer, capacity);
    nethernet_release(allocator, buffer, capacity);

    return result >= 0 && chain->raw.len > 0;
}

nethernet_status nethernet_system_trust_anchors_os_load(const nethernet_allocator *allocator, mbedtls_x509_crt *chain)
{
    const char *named = getenv(UNIX_VALUE_SSL_CERT_FILE);

    if (named != NULL && named[0] != '\0' && anchors_load_bundle(allocator, named, chain)) {
        return NETHERNET_STATUS_OK;
    }

    for (size_t index = 0; index < sizeof(bundle_paths) / sizeof(bundle_paths[0]); ++index) {
        if (anchors_load_bundle(allocator, bundle_paths[index], chain)) {
            return NETHERNET_STATUS_OK;
        }
    }

    return NETHERNET_STATUS_SYSTEM_FAILURE;
}
