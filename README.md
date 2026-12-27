# PHPBuild

Builds the PHP binary that [BetterAltay](https://github.com/BetterAltayBedrock/BetterAltay) runs on: PHP 8.6 with thread safety, JIT and every extension the server needs.

[![Build, test and publish the PHP binaries](https://github.com/BetterAltayBedrock/PHPBuild/actions/workflows/build-php-binaries.yml/badge.svg)](https://github.com/BetterAltayBedrock/PHPBuild/actions/workflows/build-php-binaries.yml)

> [!WARNING]
> BetterAltay itself does not run on PHP 8.6 yet. Its threads still use `pthreads`, which this binary replaces with `parallel`. Keep using the PHP 8.2 binary for servers until that move is finished.

## Platforms

| Platform | Built on | JIT by default |
|---|---|---|
| `windows-x64` | Windows Server 2025, Visual Studio 2026 | tracing |
| `linux-x64` | Ubuntu 22.04, needs glibc 2.35 or newer | tracing |
| `linux-arm64` | Ubuntu 22.04, needs glibc 2.35 or newer | off |
| `macos-arm64` | macOS 15 | off |

Android and Intel Macs are not built.

### Why JIT is off on macOS and Linux arm64

It is a precaution, not a missing feature: JIT is compiled into those binaries and PHP 8.6 supports it there. PHP has two open bugs in the `tracing` mode on arm64 processors:

| Bug | What can happen |
|---|---|
| [php-src#26520](https://github.com/php/php-src/issues/26520) | The process aborts without any message |
| [php-src#26394](https://github.com/php/php-src/issues/26394) | Compiled code jumps to the wrong place, then crashes or computes wrong values |

On a server that means random crashes or damaged worlds. The x64 platforms use `tracing`.

The tests of the arm64 binaries run with JIT off, so no JIT mode has been tested there. To try it anyway, change both lines in the `php.ini` next to the `php` binary, and do not use it in production:

```ini
opcache.jit=tracing
opcache.cache_id=betteraltay-tracing
```

JIT can be turned on by default once PHP fixes both bugs and the thread test passes on arm64 with it. The change is made in `install_php`, in [`build/unix/build.sh`](build/unix/build.sh).

## Install

Download the archive for your platform from [Releases](https://github.com/BetterAltayBedrock/PHPBuild/releases) and extract it in the server folder. It creates `bin/php` on Windows and `bin/php7` on Linux and macOS, which is where BetterAltay's start scripts look for it.

To confirm that a download was built by this repository:

```
gh attestation verify <file> --repo BetterAltayBedrock/PHPBuild
```

## Build it yourself

**Windows** needs Git and Visual Studio 2026 with the C++ workload:

```powershell
powershell -ExecutionPolicy Bypass -File build\windows\build.ps1
```

**Linux** needs these packages (Ubuntu names):

```sh
sudo apt-get install autoconf automake bison cmake curl g++ git libtool-bin make nasm pkg-config re2c
build/unix/build.sh
```

**macOS** needs the Xcode command line tools and Homebrew:

```sh
brew install autoconf automake cmake libtool nasm pkgconf
build/unix/build.sh
```

The result goes to `out/bin`, and downloads, sources and logs to `work`. Neither path may contain spaces.

## What is inside

| Extension | Used for | Source |
|---|---|---|
| `parallel` | Threads | [krakjoe/parallel](https://github.com/krakjoe/parallel) |
| `crypto` | Session encryption | [bukka/php-crypto](https://github.com/bukka/php-crypto) |
| `igbinary` | Fast serialization | [igbinary/igbinary](https://github.com/igbinary/igbinary) |
| `yaml` | Configuration files | [php/pecl-file_formats-yaml](https://github.com/php/pecl-file_formats-yaml) |
| `chunkutils2` | Chunk storage and light | [`extensions/chunkutils2`](extensions/chunkutils2) |
| `encoding` | Packet encoding | [`extensions/encoding`](extensions/encoding) |
| `leveldb` | World storage | [`extensions/leveldb`](extensions/leveldb) |
| `libdeflate` | Packet compression | [`extensions/libdeflate`](extensions/libdeflate) |
| `nethernet` | Player connections. Not on macOS yet | [`extensions/nethernet`](extensions/nethernet) |

Extensions that ship with PHP are included as well: bcmath, curl, fileinfo, gd, gmp, mbstring, mysqli, openssl, PDO (MySQL and SQLite), sockets, sodium, sqlite3, zip and zlib, among others.

Every version is pinned by hash in [`sources.lock`](sources.lock).

## License

The build scripts, the tests and the [`nethernet`](extensions/nethernet) extension are under the [Apache License 2.0](LICENSE). PHP, the libraries, the other extensions and the patches for them keep their own licenses, which are included in the `licenses` folder of each release.
