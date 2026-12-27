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
# Xbox services: signaling, the session directory and multiplayer tokens of a signed-in account.
#
# Author: https://github.com/BetterAltayBedrock by JoseLuisHD

nethernet_add_objects(nethernet_objects xbox_messaging_message.c xbox_multiplayer_token.c xbox_session_publisher.c
                      xbox_signaling.c xbox_signaling_message.c)
