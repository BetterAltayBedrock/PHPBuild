# Contributing

## Layout

| Path | Contents |
|---|---|
| `sources.lock` | Every download, with its version and hash |
| `build/windows`, `build/unix` | Build scripts |
| `config` | The `php.ini` that ships with the binary |
| `extensions` | Extensions maintained here: the NetherNet transport, and those that upstream archived |
| `patches` | Fixes applied to a `git` entry of `sources.lock`, as `<name>.patch` |
| `tests` | Checks that run against the finished binary |

## Tests

GitHub Actions runs all of them on every platform for each commit that reaches `release`, including merged pull requests. It does not run on other branches or on open pull requests, so run them yourself before merging. To run one yourself, use the `php` you built:

| Test | Checks |
|---|---|
| `php tests/check.php` | Extensions, thread safety and JIT mode |
| `php tests/threads.php 30 4` | 30 seconds of work in 4 threads, compared with results computed without JIT |
| `php tests/nethernet.php` | NetherNet server and clients in different threads (Windows and Linux) |
| `ctest` in a build of `extensions/nethernet/lib` with `-DNETHERNET_BUILD_TESTS=ON` | The C library of the NetherNet transport (Windows and Linux) |
| `php tests/extensions.php <run-tests.php> <sources>` | The test suites of the extensions |

A test may only be added to `tests/known-failures.txt` with the reason it fails and why that is harmless.

## Updating a version

1. Change the version, URL and hash in `sources.lock`. Use a commit for `git` entries and the SHA-256 of the file for `archive` entries, taken from the project's own release page when it publishes one.
2. PHP, OpenSSL, zlib and `parallel` have separate Unix and Windows entries. Keep them on the same version.
3. Build and test it on your platform, then open a pull request. After merging, check that every platform passes.

For a new PHP minor version (8.7, for example), also check that every extension supports it and that the compiler named in the Windows URLs has not changed.

## Adding an extension

Add it to `sources.lock`, to both build scripts, to `config/windows.ini` and to the list in `tests/check.php`. If it has a test suite, add it to `tests/extensions.php`.

## Releasing

When the latest commit in `release` has passed on every platform, open the Actions tab, choose "Publish a release with the PHP binaries", run it on `release` and enter a name such as `php-8.6.1-1` (PHP version and build number). Before publishing, the workflow checks the attestation of every file, so only files that the build workflow made from that commit are released.
