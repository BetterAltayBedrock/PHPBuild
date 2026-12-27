# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Xbox account: Microsoft account sign-in, Xbox Live, PlayFab and Minecraft service tokens.

nethernet_add_objects(nethernet_objects xbox_account.c xbox_account_chain.c xbox_clock.c xbox_service_documents.c
                      xbox_sign_in_documents.c xbox_signature.c)
