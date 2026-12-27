# Contributing

## Layout

| Path | Contents |
|---|---|
| `sources.lock` | Every download, with its version and hash |
| `build/windows`, `build/unix` | Build scripts |
| `config` | The `php.ini` that ships with the binary |
| `extensions` | Extensions maintained here because upstream archived them |
| `patches` | Fixes applied to a `git` entry of `sources.lock`, as `<name>.patch` |
| `tests` | Checks that run against the finished binary |

## Tests

CI runs all of them on every platform. To run one yourself, use the `php` you built:

| Test | Checks |
|---|---|
| `php tests/check.php` | Extensions, thread safety and JIT mode |
| `php tests/threads.php 30 4` | 30 seconds of work in 4 threads, compared with results computed without JIT |
| `php tests/webrtc.php` | A WebRTC connection between two threads |
| `php tests/extensions.php <run-tests.php> <sources>` | The test suites of the extensions |

A test may only be added to `tests/known-failures.txt` with the reason it fails and why that is harmless.

## Updating a version

1. Change the version, URL and hash in `sources.lock`. Use a commit for `git` entries and the SHA-256 of the file for `archive` entries, taken from the project's own release page when it publishes one.
2. PHP, OpenSSL, zlib and `parallel` have separate Unix and Windows entries. Keep them on the same version.
3. Open a pull request and wait for every platform to pass.

For a new PHP minor version (8.7, for example), also check that every extension supports it and that the compiler named in the Windows URLs has not changed.

## Adding an extension

Add it to `sources.lock`, to both build scripts, to `config/windows.ini` and to the list in `tests/check.php`. If it has a test suite, add it to `tests/extensions.php`.

## Releasing

Push a tag named `php-<PHP version>-<build number>`, such as `php-8.6.1-1`. CI builds and tests every platform and publishes the release only if all of them pass.
