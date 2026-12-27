# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# SCTP module: packet format, delivery tracking and the association state machine.

nethernet_add_objects(nethernet_objects sctp_association.c sctp_association_handshake.c sctp_association_heartbeat.c
                      sctp_association_reconfig.c sctp_association_teardown.c sctp_association_transfer.c
                      sctp_congestion.c sctp_data_chunk.c sctp_forward_tsn_chunk.c sctp_init_chunk.c
                      sctp_outbound_queue.c sctp_packet_reader.c sctp_packet_writer.c sctp_reassembly.c
                      sctp_receive_tracker.c sctp_reconfig_chunk.c sctp_rto.c sctp_sack_chunk.c sctp_state_cookie.c
                      sctp_stream_table.c)
