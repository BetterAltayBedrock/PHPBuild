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
# HTTP module: HTTP/1.1 messages, server and client over plain or TLS streams.
#
# Author: https://github.com/BetterAltayBedrock by JoseLuisHD

nethernet_add_objects(nethernet_objects http_client.c http_date.c http_fetch.c http_form.c http_message.c http_reader.c
                      http_server.c http_url.c http_writer.c)
