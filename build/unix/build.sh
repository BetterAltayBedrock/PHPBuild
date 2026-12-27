#!/usr/bin/env bash
# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Builds the Linux or macOS PHP binary for BetterAltay. Run with --help for options.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# BetterAltay's start scripts look for bin/php7 on Linux and macOS, whatever the PHP version is.
OUT="$ROOT/out/bin/php7"
WORK="$ROOT/work"
JOBS="$(getconf _NPROCESSORS_ONLN)"
SYMBOLS="no"

usage() {
	cat <<-EOF
	Usage: build/unix/build.sh [options]

	  --out DIR      Where bin/php is placed (default: out/bin/php7)
	  --work DIR     Downloads, sources, libraries and logs (default: work).
	                 Finished libraries are reused on the next run, unless
	                 sources.lock or this script has changed.
	  --jobs N       Parallel compiler processes (default: $JOBS)
	  --symbols      Also keep the debugging symbols, in DIR/../php7-debug
	EOF
}

while [ $# -gt 0 ]; do
	case "$1" in
		--out) OUT="$2"; shift 2 ;;
		--work) WORK="$2"; shift 2 ;;
		--jobs) JOBS="$2"; shift 2 ;;
		--symbols) SYMBOLS="yes"; shift ;;
		--help|-h) usage; exit 0 ;;
		*) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
	esac
done

case "$(uname -s)" in
	Linux) OS="linux" ;;
	Darwin) OS="macos" ;;
	*) echo "Unsupported system: $(uname -s)" >&2; exit 1 ;;
esac
ARCH="$(uname -m)"

mkdir -p "$OUT" "$WORK"
OUT="$(cd "$OUT" && pwd)"
WORK="$(cd "$WORK" && pwd)"
case "$OUT$WORK" in *" "*) echo "Paths must not contain spaces." >&2; exit 1 ;; esac

DEPS="$WORK/deps"
SRC="$WORK/src"
LOGS="$WORK/log"
mkdir -p "$WORK/downloads" "$SRC" "$LOGS"

missing=()
for tool in autoconf cmake curl git make pkg-config perl cc c++; do
	command -v "$tool" >/dev/null || missing+=("$tool")
done
if [ ${#missing[@]} -gt 0 ]; then
	echo "Please install: ${missing[*]}" >&2
	exit 1
fi

sha256() {
	if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1
}

# The libraries are compiled against each other, so a change of any version or option makes all of them outdated.
RECIPE="$(sha256 "$ROOT/sources.lock") $(sha256 "$ROOT/build/unix/build.sh")"
if [ ! -f "$DEPS/recipe" ] || [ "$(cat "$DEPS/recipe")" != "$RECIPE" ]; then rm -rf "$DEPS"; fi
mkdir -p "$DEPS/lib" "$DEPS/include" "$DEPS/done" "$DEPS/licenses"
echo "$RECIPE" >"$DEPS/recipe"

# Runs a function with its output in a log, and shows the end of that log if it fails.
step() {
	local name="$1" start=$SECONDS status
	shift
	printf '  %-18s' "$name"
	# Not written as "if (...)", because bash ignores set -e inside a condition.
	set +e
	(set -e; "$@") >"$LOGS/$name.log" 2>&1
	status=$?
	set -e
	if [ $status -eq 0 ]; then
		echo "ok ($((SECONDS - start))s)"
		return
	fi
	echo "FAILED"
	tail -n 60 "$LOGS/$name.log"
	if [ -n "${GITHUB_ACTIONS:-}" ]; then
		local tail_text
		tail_text="$( { grep -nE "error|Error|undefined|not found" "$LOGS/$name.log" | tail -n 12; echo ...; tail -n 8 "$LOGS/$name.log"; } | cut -c1-300 | sed 's/%/%25/g' | awk '{printf "%s%%0A", $0}')"
		echo "::error title=$name failed on $OS $ARCH::$tail_text"
	fi
	exit 1
}

# fetch NAME: downloads the source pinned in sources.lock into $SRC/NAME and checks its hash.
fetch() {
	local name="$1" platform kind version hash url file _
	# read fails if there is no such line, which must reach the message below instead of ending the script.
	read -r _ platform kind version hash url < <(awk -v n="$name" '$1 == n' "$ROOT/sources.lock") || true
	[ -n "${url:-}" ] || { echo "$name is not in sources.lock"; return 1; }
	rm -rf "${SRC:?}/$name"
	mkdir -p "$SRC/$name"
	if [ "$kind" = "git" ]; then
		cd "$SRC/$name"
		git init -q
		git fetch -q --depth 1 "$url" "$hash"
		git -c advice.detachedHead=false checkout -q FETCH_HEAD
		git submodule update -q --init --recursive --depth 1
		if [ -f "$ROOT/patches/$name.patch" ]; then git apply "$ROOT/patches/$name.patch"; fi
		return
	fi
	file="$WORK/downloads/$name-$version.${url##*.}"
	if [ ! -f "$file" ] || [ "$(sha256 "$file")" != "$hash" ]; then
		curl -fsSL --retry 3 -o "$file" "$url"
	fi
	if [ "$(sha256 "$file")" != "$hash" ]; then
		echo "SHA-256 mismatch: $name"
		return 1
	fi
	tar -xf "$file" -C "$SRC/$name" --strip-components 1
}

# copy_licenses NAME FROM TO: copies the license files in the directory FROM to TO, as NAME-<file>.txt.
copy_licenses() {
	local f
	for f in "$2"/LICEN[SC]E* "$2"/COPYING* "$2"/Copyright* "$2"/NOTICE*; do
		if [ -f "$f" ]; then cp "$f" "$3/$1-$(basename "$f" .txt).txt"; fi
	done
}

# lib NAME: fetches and builds a library, unless an earlier run finished it; the function build_NAME does the work.
lib() {
	local name="$1" stamp="$DEPS/done/$1"
	if [ -f "$stamp" ]; then
		printf '  %-18s%s\n' "$name" "cached"
		return
	fi
	step "$name" build_lib "$name"
	touch "$stamp"
}

build_lib() {
	fetch "$1"
	cd "$SRC/$1"
	"build_${1//-/_}"
	# Kept with the library, because its source is not there when the library comes from an earlier run in CI.
	copy_licenses "$1" "$SRC/$1" "$DEPS/licenses"
}

cmake_install() {
	cmake -S . -B build-out -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
		-DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_INSTALL_PREFIX="$DEPS" -DCMAKE_PREFIX_PATH="$DEPS" \
		-DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF "$@"
	cmake --build build-out --parallel "$JOBS"
	cmake --install build-out
}

make_install() {
	make -j "$JOBS"
	make "${1:-install}"
}

# Libraries are static, so the result is a single binary that only needs the system C and C++ libraries.
export CFLAGS="-O2 -g -fPIC"
HARDENED_LDFLAGS=""
if [ "$OS" = "linux" ]; then
	# Some distributions define _FORTIFY_SOURCE themselves, and defining it twice is a warning.
	CFLAGS="$CFLAGS -fstack-protector-strong -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2"
	HARDENED_LDFLAGS="-Wl,-z,relro,-z,now"
fi
export CXXFLAGS="$CFLAGS"
export PKG_CONFIG_LIBDIR="$DEPS/lib/pkgconfig"
unset PKG_CONFIG_PATH || true

build_zlib() { ./configure --static --prefix="$DEPS"; make_install; }
build_openssl() {
	# /etc/ssl is where Debian, Ubuntu, Alpine, Arch and macOS keep their certificates.
	./config no-shared no-tests no-docs no-module --prefix="$DEPS" --libdir=lib --openssldir=/etc/ssl
	make_install install_sw
}
build_curl() {
	./configure --prefix="$DEPS" --disable-shared --enable-static --disable-dependency-tracking \
		--with-openssl="$DEPS" --with-zlib="$DEPS" --with-ca-fallback --without-ca-bundle --without-ca-path \
		--without-brotli --without-zstd --without-nghttp2 --without-libidn2 --without-libpsl --without-libssh2 \
		--disable-ldap --disable-ldaps --disable-manual --disable-docs
	make_install
}
build_libxml2() {
	./configure --prefix="$DEPS" --disable-shared --enable-static --without-python --without-iconv --with-zlib="$DEPS"
	make_install
}
build_libzip() {
	cmake_install -DBUILD_TOOLS=OFF -DBUILD_REGRESS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_DOC=OFF -DBUILD_OSSFUZZ=OFF \
		-DENABLE_BZIP2=OFF -DENABLE_LZMA=OFF -DENABLE_ZSTD=OFF -DENABLE_COMMONCRYPTO=OFF -DENABLE_GNUTLS=OFF -DENABLE_MBEDTLS=OFF
}
build_libsodium() { ./configure --prefix="$DEPS" --disable-shared --enable-static --with-pic; make_install; }
build_libpng() { cmake_install -DPNG_SHARED=OFF -DPNG_STATIC=ON -DPNG_TESTS=OFF -DPNG_TOOLS=OFF -DPNG_FRAMEWORK=OFF; }
build_libjpeg_turbo() { cmake_install -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=OFF; }
build_gmp() { ./configure --prefix="$DEPS" --disable-shared --enable-static --with-pic; make_install; }
build_sqlite() { ./configure --prefix="$DEPS" --disable-shared --enable-static --disable-readline; make_install; }
build_lib_yaml() { cmake_install -DBUILD_TESTING=OFF; }
build_lib_leveldb() {
	cmake_install -DLEVELDB_BUILD_TESTS=OFF -DLEVELDB_BUILD_BENCHMARKS=OFF -DLEVELDB_SNAPPY=OFF -DLEVELDB_ZSTD=OFF -DLEVELDB_TCMALLOC=OFF
}
build_lib_deflate() { cmake_install -DLIBDEFLATE_BUILD_GZIP=OFF -DLIBDEFLATE_BUILD_SHARED_LIB=OFF -DLIBDEFLATE_BUILD_STATIC_LIB=ON; }

LIBRARIES="zlib openssl curl libxml2 libzip libsodium libpng libjpeg-turbo gmp sqlite lib-yaml lib-leveldb lib-deflate"
VENDORED="$(cd "$ROOT/extensions" && ls -d */ | tr -d /)"
# The event loop of the NetherNet library has no macOS version yet.
if [ "$OS" = "macos" ]; then VENDORED="${VENDORED/nethernet/}"; fi
EXTERNAL="parallel crypto igbinary yaml"

# Not kept between runs like the other libraries, because its source is in this repository.
build_nethernet() {
	fetch mbedtls
	cd "$ROOT/extensions/nethernet/lib"
	rm -rf "$WORK/nethernet"
	cmake -S . -B "$WORK/nethernet/build" -DCMAKE_BUILD_TYPE=Release -DNETHERNET_MBEDTLS_SOURCE_DIR="$SRC/mbedtls" \
		-DCMAKE_INSTALL_PREFIX="$WORK/nethernet" -DCMAKE_INSTALL_LIBDIR=lib
	cmake --build "$WORK/nethernet/build" --parallel "$JOBS"
	cmake --install "$WORK/nethernet/build"
}

get_php() {
	local e
	fetch php
	for e in $EXTERNAL; do
		fetch "$e"
		rm -rf "$SRC/php/ext/$e"
		cp -R "$SRC/$e" "$SRC/php/ext/$e"
	done
	for e in $VENDORED; do cp -R "$ROOT/extensions/$e" "$SRC/php/ext/$e"; done
	cd "$SRC/php"
	rm -f configure
	./buildconf --force
}

configure_php() {
	cd "$SRC/php"
	# Static libraries only list their own dependencies when pkg-config is asked for them.
	printf '#!/bin/sh\nexec %s --static "$@"\n' "$(command -v pkg-config)" >"$WORK/pkg-config"
	chmod +x "$WORK/pkg-config"

	local cxx="-lstdc++" system="-lpthread -lm -ldl" iconv="--with-iconv" nethernet="--with-nethernet=$WORK/nethernet"
	if [ "$OS" = "macos" ]; then
		cxx="-lc++"
		system="-lpthread -lm -lresolv -framework CoreFoundation -framework SystemConfiguration -framework CoreServices"
		iconv="--without-iconv"
		nethernet="--without-nethernet"
	fi
	# The linker reads static libraries in order, so everything the extensions need is repeated at the end.
	PKG_CONFIG="$WORK/pkg-config" CPPFLAGS="-I$DEPS/include" LDFLAGS="-L$DEPS/lib $HARDENED_LDFLAGS" \
	LIBS="-lleveldb -ldeflate -lyaml -lssl -lcrypto -lz $cxx $system" \
	./configure --prefix=/usr/local --disable-cgi --disable-phpdbg --without-pear \
		--enable-zts --enable-opcache-jit \
		--enable-bcmath --enable-calendar --enable-ftp --enable-mbstring --disable-mbregex --enable-pcntl --enable-shmop --enable-sockets \
		--enable-gd --with-jpeg --with-curl --with-gmp="$DEPS" --with-openssl --with-sodium --with-zip --with-zlib \
		--enable-mysqlnd --with-mysqli=mysqlnd --with-pdo-mysql=mysqlnd "$iconv" \
		--enable-parallel --with-crypto --enable-igbinary --with-yaml="$DEPS" \
		--with-leveldb="$DEPS" --with-libdeflate --enable-chunkutils2 --enable-encoding "$nethernet"
	if [ "$OS" = "macos" ]; then
		# PHP_REQUIRE_CXX always asks for libstdc++, which macOS does not have.
		sed -i.bak 's/-lstdc++/-lc++/g' Makefile
	fi
}

compile_php() { make -C "$SRC/php" -j "$JOBS" cli; }

install_php() {
	local n
	mkdir -p "$OUT/bin" "$OUT/licenses"
	cp "$SRC/php/sapi/cli/php" "$OUT/bin/php"
	if [ "$SYMBOLS" = "yes" ]; then
		mkdir -p "$OUT-debug/bin"
		cp "$OUT/bin/php" "$OUT-debug/bin/php"
	fi
	if [ "$OS" = "macos" ]; then
		strip -S "$OUT/bin/php"
		codesign --force --sign - "$OUT/bin/php"
	else
		strip --strip-debug "$OUT/bin/php"
	fi
	cp "$ROOT/config/php.ini" "$OUT/bin/php.ini"
	case "$ARCH" in arm64|aarch64)
		# php-src has open bugs in the tracing JIT on this architecture (php/php-src#26520, #26394).
		sed -i.bak -e 's/^opcache.jit=tracing/opcache.jit=disable/' -e 's/betteraltay-tracing/betteraltay-disable/' "$OUT/bin/php.ini"
		rm "$OUT/bin/php.ini.bak" ;;
	esac
	cp "$DEPS/licenses"/* "$OUT/licenses/"
	for n in php mbedtls $EXTERNAL; do copy_licenses "$n" "$SRC/$n" "$OUT/licenses"; done
	for n in $VENDORED; do copy_licenses "$n" "$SRC/php/ext/$n" "$OUT/licenses"; done
}

echo "Building for $OS $ARCH with $JOBS jobs. Logs: $LOGS"
echo "Libraries"
for l in $LIBRARIES; do lib "$l"; done
if [ "$OS" = "linux" ]; then step nethernet build_nethernet; fi
echo "PHP"
step sources get_php
step configure configure_php
step compile compile_php
step install install_php
"$OUT/bin/php" "$ROOT/tests/check.php"
