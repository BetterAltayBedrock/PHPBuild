PHP {{version}} for [BetterAltay](https://github.com/BetterAltayBedrock/BetterAltay), with thread safety (ZTS), JIT and every extension the server needs. All files were built and tested by GitHub Actions from the commit of this release.

> [!IMPORTANT]
> BetterAltay's support for PHP 8.6 is still in development. Servers in production should stay on the PHP 8.2 binary for now.

## Downloads

| Platform | File | JIT by default |
|---|---|---|
| Windows x64 | `betteraltay-php-{{version}}-windows-x64.zip` | On (`tracing`) |
| Linux x64 | `betteraltay-php-{{version}}-linux-x64.tar.gz` | On (`tracing`) |
| Linux arm64 | `betteraltay-php-{{version}}-linux-arm64.tar.gz` | Off |
| macOS arm64 | `betteraltay-php-{{version}}-macos-arm64.tar.gz` | Off |

- **Windows** needs the latest [Microsoft Visual C++ Redistributable](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist) for x64.
- **Linux** needs glibc 2.35 or newer, as in Ubuntu 22.04 and Debian 12.
- **macOS** does not have the `nethernet` extension yet, so players cannot connect through NetherNet.
- The `-debug` archives only add debugging symbols, to investigate crashes. You do not need them to run a server.

## Installation

Extract the archive in the folder of your server. It creates `bin/php` on Windows and `bin/php7` on Linux and macOS, where BetterAltay's start scripts look for it.

## About JIT

JIT compiles the PHP code that runs most often to machine code. The x64 binaries use the `tracing` mode, the fastest one.

The arm64 binaries include JIT, but it is turned off as a precaution. PHP has two open bugs in the `tracing` mode on arm64 processors that can crash the server or produce wrong values: [php-src#26520](https://github.com/php/php-src/issues/26520) and [php-src#26394](https://github.com/php/php-src/issues/26394). JIT will be turned on there by default once both are fixed and our tests pass with it.

To change the mode, edit `opcache.jit` in the `php.ini` next to the PHP binary, and change `opcache.cache_id` with it. The [README](https://github.com/BetterAltayBedrock/PHPBuild/blob/{{tag}}/README.md#why-jit-is-off-on-macos-and-linux-arm64) has the details.

## Verify your download

`SHA256SUMS` has the checksum of every file. To confirm that a file was built by this repository, use the [GitHub CLI](https://cli.github.com):

```
gh attestation verify <file> --repo BetterAltayBedrock/PHPBuild
```

The exact version of PHP and of each library is pinned in [`sources.lock`](https://github.com/BetterAltayBedrock/PHPBuild/blob/{{tag}}/sources.lock).
