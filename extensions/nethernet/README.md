# nethernet

The NetherNet transport of Minecraft: Bedrock Edition for PHP, in the namespace `BetterAltay\Nethernet`. The game has only accepted this transport since 1.26.60; RakLib no longer works for players.

It listens for players and connects to servers through a direct address, the local network or Xbox Live. ICE, DTLS, SCTP, signaling and the identity of the host and of the players are handled in C. PHP only sees whole messages on a reliable and an unreliable channel. Game packets, resource packs and NBT are not part of it.

```php
use BetterAltay\Nethernet\LogLevel;
use BetterAltay\Nethernet\Runtime;

$runtime = new Runtime(logger: function(string $level, string $category, string $message, array $fields) : void{
	echo "[$level] $category: $message ", json_encode($fields), "\n";
}, logLevel: LogLevel::Info);
$runtime->spawn(function() use ($runtime) : void{
	$listener = $runtime->listen(["endpoint" => "0.0.0.0:19132", "lan" => true, "name" => "My server"]);
	while(($session = $listener->accept()) !== null){
		$runtime->spawn(function() use ($session) : void{
			while(($message = $session->receive($channel)) !== null){
				$session->send($message, $channel);
			}
			echo "closed: ", $session->closeReason()->name, "\n";
		});
	}
});
$runtime->run();
```

A script that also uses `parallel` has two classes named `Runtime`; import one of them under another name, such as `use parallel\Runtime as Thread;`.

[`nethernet.stub.php`](nethernet.stub.php) and [`nethernet_xbox.stub.php`](nethernet_xbox.stub.php) document every class, option and exception.

## Limits

- Windows and Linux only. The event loop has no macOS version yet.
- A `Runtime` and its objects belong to the thread that created them. Each thread can have its own `Runtime`.
- Methods that wait must be called inside a Fiber started with `spawn()`.
- Closing a listener closes the sessions it accepted, and a listener that nobody holds is closed too.
- Checking who a player is takes several milliseconds on the thread that drives the runtime. Give a server a thread of its own.
- A listener takes 5 joins a second from one address and 30 from all. Behind a proxy or a tunnel all players share an address, so raise `offerRatePerAddress` there, or set it to 0.

## Layout

| Path | Contents |
|---|---|
| `lib` | The transport as a static C library, `libnethernet`, built with CMake. It needs the source of [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 4, which PHPBuild pins in [`sources.lock`](../../sources.lock) |
| `lib/include/nethernet` | Public headers of the library |
| `lib/src/core` | Status codes, encodings, threads, memory, time, addresses, JSON and logging |
| `lib/src/platform` | Sockets, the event loop, workers and name resolution |
| `lib/src/security` | Keys, certificates, TLS, DTLS, signed tokens and player identities |
| `lib/src/transport` | ICE, TURN, SCTP, data channels, SDP and the connection that joins them |
| `lib/src/web` | HTTP and WebSocket |
| `lib/src/signaling` | Endpoint, LAN and Xbox signaling, and the service keys |
| `lib/src/api` | Sessions, listeners and dials of the public headers |
| `lib/tests` | Unit tests of the library, built with `-DNETHERNET_BUILD_TESTS=ON` and run with `ctest` |
| `nethernet.c` | Entry of the extension, its classes, objects and exceptions |
| `nethernet_core.c`, `nethernet_link.c` | What waits on a runtime and its rounds; what a listener or a session keeps for the callbacks |
| `nethernet_runtime.c`, `nethernet_listener.c`, `nethernet_session.c`, `nethernet_dial.c`, `nethernet_xbox.c` | The classes, with `nethernet_dial.c` for the dials, scans and queries of `Runtime` |
| `nethernet_options.c`, `nethernet_watch.c`, `nethernet_log.c` | Options arrays, watches of streams and the logger |
| `nethernet_keys.h` | Every name of an option, key and property, once |
| `*_arginfo.h` | Generated from `*.stub.php` with `gen_stub.php`, from PHP's `build` folder |
| `tests` | Tests of the extension for PHP's `run-tests.php` |

Each group of `lib/src` uses only the ones above it.

By [JoseLuisHD](https://github.com/JoseLuisHD), under the [Apache License 2.0](LICENSE). [`NOTICE`](NOTICE) lists the work of others.
