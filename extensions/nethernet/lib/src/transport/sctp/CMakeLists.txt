# Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SCTP module: packet format, delivery tracking and the association state machine.
#
# Author: https://github.com/BetterAltayBedrock by JoseLuisHD

nethernet_add_objects(nethernet_objects sctp_association.c sctp_association_handshake.c sctp_association_heartbeat.c
                      sctp_association_reconfig.c sctp_association_teardown.c sctp_association_transfer.c
                      sctp_congestion.c sctp_data_chunk.c sctp_forward_tsn_chunk.c sctp_init_chunk.c
                      sctp_outbound_queue.c sctp_packet_reader.c sctp_packet_writer.c sctp_reassembly.c
                      sctp_receive_tracker.c sctp_reconfig_chunk.c sctp_rto.c sctp_sack_chunk.c sctp_state_cookie.c
                      sctp_stream_table.c)
