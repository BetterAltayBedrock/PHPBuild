dnl Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
dnl
dnl Licensed under the Apache License, Version 2.0 (the "License");
dnl you may not use this file except in compliance with the License.
dnl You may obtain a copy of the License at
dnl
dnl     http://www.apache.org/licenses/LICENSE-2.0
dnl
dnl Unless required by applicable law or agreed to in writing, software
dnl distributed under the License is distributed on an "AS IS" BASIS,
dnl WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
dnl See the License for the specific language governing permissions and
dnl limitations under the License.
dnl
dnl Recipe of the nethernet extension for Linux.

PHP_ARG_WITH([nethernet],
  [for the NetherNet transport],
  [AS_HELP_STRING([--with-nethernet=DIR],
    [Include the NetherNet transport; DIR is where extensions/nethernet/lib was installed])])

if test "$PHP_NETHERNET" != "no"; then
  if test ! -f "$PHP_NETHERNET/include/nethernet/nethernet.h"; then
    AC_MSG_ERROR([nethernet/nethernet.h was not found under $PHP_NETHERNET/include])
  fi

  PHP_ADD_INCLUDE([$PHP_NETHERNET/include])

  dnl The linker reads these as one group. It travels as a single -Wl argument, because libtool moves separate archives
  dnl out of a group written as several arguments.
  NETHERNET_GROUP="-Wl,--start-group"
  for nethernet_library in nethernet mbedtls mbedx509 tfpsacrypto; do
    NETHERNET_GROUP="$NETHERNET_GROUP,$PHP_NETHERNET/lib/lib$nethernet_library.a"
  done
  NETHERNET_GROUP="$NETHERNET_GROUP,--end-group"

  if test "$ext_shared" = "yes"; then
    NETHERNET_SHARED_LIBADD="$NETHERNET_GROUP -lpthread -lm"
    PHP_SUBST([NETHERNET_SHARED_LIBADD])
  else
    EXTRA_LIBS="$EXTRA_LIBS $NETHERNET_GROUP -lpthread -lm"
  fi

  AC_DEFINE([HAVE_NETHERNET], [1], [Define to 1 if the nethernet extension is enabled.])
  PHP_NEW_EXTENSION([nethernet],
    m4_normalize([
      nethernet.c
      nethernet_core.c
      nethernet_dial.c
      nethernet_link.c
      nethernet_listener.c
      nethernet_log.c
      nethernet_options.c
      nethernet_runtime.c
      nethernet_session.c
      nethernet_watch.c
      nethernet_xbox.c
    ]),
    [$ext_shared],, [-DZEND_ENABLE_STATIC_TSRMLS_CACHE=1])
fi
