--TEST--
Options arrays are checked: unknown keys, wrong types and values out of range are errors that name the option
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;
use BetterAltay\Nethernet\XboxJoinability;
use BetterAltay\Nethernet\XboxSignaling;

final class TypedChannel{
	public int $channel = 0;
}

function attempt(callable $call) : void{
	try{
		$call();
		echo "accepted\n";
	}catch(BetterAltay\Nethernet\TransportException $e){
		echo "TransportException ", $e->status->name, ": ", $e->getMessage(), "\n";
	}catch(Throwable $e){
		echo get_class($e), ": ", preg_replace('/^BetterAltay\\\\Nethernet\\\\/', "", $e->getMessage()), "\n";
	}
}

$runtime = new Runtime();
$runtime->spawn(function() use ($runtime) : void{
	$base = ["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false];
	$listen = fn(array $options) => attempt(fn() => $runtime->listen($options + $base));

	echo "-- keys\n";
	$listen(["maxSesions" => 5]);
	$listen([5]);
	$listen(["sessions" => "127.0.0.1:0"]);
	$listen(["limits" => ["maxMessageSize" => 5]]);
	$listen(["limits" => [-1 => 5]]);
	$listen(["turnServers" => [["url" => "turn:127.0.0.1", "user" => "me"]]]);

	echo "-- types\n";
	$listen(["maxSessions" => "5"]);
	$listen(["maxSessions" => 5.0]);
	$listen(["relayOnly" => 1]);
	$listen(["name" => 5]);
	$listen(["endpoint" => 5]);
	$listen(["lan" => 1]);
	$listen(["limits" => 5]);
	$listen(["stunServers" => "stun:127.0.0.1"]);
	$listen(["stunServers" => ["stun:127.0.0.1", 5]]);
	$listen(["turnServers" => ["turn:127.0.0.1"]]);
	$listen(["filter" => "no such function"]);
	$listen(["identityKey" => 5]);
	$listen(["networkId" => 1.5]);
	$listen(["xbox" => new stdClass()]);
	$listen(["xboxJoinability" => 1]);
	$listen(["xboxSignaling" => XboxJoinability::Friends]);

	echo "-- values\n";
	$listen(["maxSessions" => -1]);
	$listen(["maxSessions" => 0]);
	$listen(["maxSessions" => 4294967296]);
	$listen(["offerRatePerAddress" => 100001]);
	$listen(["offerRateTotal" => 100001]);
	$listen(["players" => 2147483648]);
	$listen(["limits" => ["sendQueueBytes" => 2 ** 32 + 7]]);
	$listen(["networkId" => -5]);
	$listen(["networkId" => "-5"]);
	$listen(["networkId" => ""]);
	$listen(["networkId" => "18446744073709551616"]);
	$listen(["endpoint" => "localhost"]);
	$listen(["endpoint" => "127.0.0.1:0\0"]);
	$listen(["name" => "a\0b"]);
	$listen(["publicAddresses" => ["203.0.113.7:1", "nowhere"]]);
	$listen(["publicAddresses" => array_fill(0, 5, "203.0.113.7:1")]);
	$listen(["turnServers" => [["url" => "turn:127.0.0.1"], []]]);
	$listen(["identityKey" => "short"]);

	echo "-- accepted\n";
	$listen(["maxSessions" => null, "limits" => null, "filter" => null, "name" => null]);
	$name = "by reference";
	$listen(["name" => &$name, "limits" => ["closeTimeoutMs" => 0], "publicAddresses" => array_fill(0, 4, "203.0.113.7:1"),
		"xboxJoinability" => XboxJoinability::InviteOnly, "xboxSignaling" => XboxSignaling::WebSocket]);
	foreach(["18446744073709551615", "9223372036854775808", "7", 7] as $id){
		$listener = $runtime->listen(["networkId" => $id] + $base);
		var_dump($listener->networkId());
	}

	echo "-- what does not go together\n";
	attempt(fn() => $runtime->listen([]));
	$listen(["relayOnly" => true]);
	$address = $listener->endpointAddress();
	$listen(["endpoint" => $address]);
	$listen(["downloadServiceKeys" => true, "serviceDiscoveryUrl" => "http://127.0.0.1/"]);
	$listen(["downloadServiceKeys" => true, "serviceIssuer" => "http://127.0.0.1/"]);

	echo "-- other methods\n";
	attempt(fn() => $listener->announce(["motd" => "x"]));
	attempt(fn() => $listener->announce(["name" => "x", "players" => -1]));
	attempt(fn() => $runtime->dial("nowhere"));
	attempt(fn() => $runtime->dial($address, ["localAddress" => "bad"]));
	attempt(fn() => $runtime->dial($address, ["tlsAnchors" => "x"]));
	attempt(fn() => $runtime->dial($address, ["timeoutMs" => 0]));
	attempt(fn() => $runtime->dialLan($address, "0"));
	attempt(fn() => $runtime->dialLan($address, "one"));
	attempt(fn() => $runtime->dialLan($address, "1", ["networkId" => "me"]));
	attempt(fn() => $runtime->dialLan($address, "1", ["host" => "x"]));
	attempt(fn() => $runtime->scanLan(["durationMs" => 0]));
	attempt(fn() => $runtime->scanLan(["duration" => 5]));
	attempt(fn() => $runtime->query($address, ["https" => "yes"]));
	attempt(fn() => $runtime->signInXbox(["endpoints" => ["live" => "x"]]));
	attempt(fn() => $runtime->signInXbox(["onDeviceCode" => "no such function"]));
	attempt(fn() => $runtime->signInXbox(["onSignedOut" => "no such function"]));
	attempt(fn() => $runtime->signInXbox());

	$session = $runtime->dial($address);
	attempt(fn() => $session->send("x", 1));
	$typed = new TypedChannel();
	$session->send("x");
	$accepted = $listener->accept();
	attempt(fn() => $accepted->receive($typed->channel));
	$listener->close();
});
$runtime->run();
?>
--EXPECT--
-- keys
ValueError: Runtime::listen(): Argument #1 ($options) has an unknown key "maxSesions"
ValueError: Runtime::listen(): Argument #1 ($options) has an unknown key 0
ValueError: Runtime::listen(): Argument #1 ($options) has an unknown key "sessions"
ValueError: Runtime::listen(): Argument #1 ($options) has an unknown key "limits.maxMessageSize"
ValueError: Runtime::listen(): Argument #1 ($options) has an unknown key limits.-1
ValueError: Runtime::listen(): Argument #1 ($options) has an unknown key "turnServers.0.user"
-- types
TypeError: Runtime::listen(): Argument #1 ($options) has a "maxSessions" that must be of type int, string given
TypeError: Runtime::listen(): Argument #1 ($options) has a "maxSessions" that must be of type int, float given
TypeError: Runtime::listen(): Argument #1 ($options) has a "relayOnly" that must be of type bool, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "name" that must be of type string, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "endpoint" that must be of type string, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "lan" that must be of type string|bool, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "limits" that must be of type array, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "stunServers" that must be of type array, string given
TypeError: Runtime::listen(): Argument #1 ($options) has a "stunServers.1" that must be of type string, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "turnServers.0" that must be of type array, string given
TypeError: Runtime::listen(): Argument #1 ($options) has a "filter" that must be of type callable, string given
TypeError: Runtime::listen(): Argument #1 ($options) has a "identityKey" that must be of type string, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "networkId" that must be of type string|int, float given
TypeError: Runtime::listen(): Argument #1 ($options) has a "xbox" that must be of type BetterAltay\Nethernet\XboxAccount, stdClass given
TypeError: Runtime::listen(): Argument #1 ($options) has a "xboxJoinability" that must be of type BetterAltay\Nethernet\XboxJoinability, int given
TypeError: Runtime::listen(): Argument #1 ($options) has a "xboxSignaling" that must be of type BetterAltay\Nethernet\XboxSignaling, BetterAltay\Nethernet\XboxJoinability given
-- values
ValueError: Runtime::listen(): Argument #1 ($options) has a "maxSessions" that must be between 1 and 4294967295
ValueError: Runtime::listen(): Argument #1 ($options) has a "maxSessions" that must be between 1 and 4294967295
ValueError: Runtime::listen(): Argument #1 ($options) has a "maxSessions" that must be between 1 and 4294967295
ValueError: Runtime::listen(): Argument #1 ($options) has a "offerRatePerAddress" that must be between 0 and 100000
ValueError: Runtime::listen(): Argument #1 ($options) has a "offerRateTotal" that must be between 0 and 100000
ValueError: Runtime::listen(): Argument #1 ($options) has a "players" that must be between 0 and 2147483647
ValueError: Runtime::listen(): Argument #1 ($options) has a "limits.sendQueueBytes" that must be between 0 and 4294967295
ValueError: Runtime::listen(): Argument #1 ($options) has a "networkId" that must be an unsigned decimal number of 64 bits
ValueError: Runtime::listen(): Argument #1 ($options) has a "networkId" that must be an unsigned decimal number of 64 bits
ValueError: Runtime::listen(): Argument #1 ($options) has a "networkId" that must be an unsigned decimal number of 64 bits
ValueError: Runtime::listen(): Argument #1 ($options) has a "networkId" that must be an unsigned decimal number of 64 bits
ValueError: Runtime::listen(): Argument #1 ($options) has a "endpoint" that must be an address such as "0.0.0.0:19132"
ValueError: Runtime::listen(): Argument #1 ($options) has a "endpoint" that must be an address such as "0.0.0.0:19132"
ValueError: Runtime::listen(): Argument #1 ($options) has a "name" that must be a string without null bytes
ValueError: Runtime::listen(): Argument #1 ($options) has a "publicAddresses.1" that must be an address such as "0.0.0.0:19132"
ValueError: Runtime::listen(): Argument #1 ($options) has a "publicAddresses" that must have at most 4 elements
ValueError: Runtime::listen(): Argument #1 ($options) has a "turnServers.1" that must be an array that has a "url"
ValueError: Runtime::listen(): Argument #1 ($options) has a "identityKey" that must be a key of generateIdentityKey()
-- accepted
accepted
accepted
string(20) "18446744073709551615"
string(19) "9223372036854775808"
string(1) "7"
string(1) "7"
-- what does not go together
TransportException InvalidArgument: Network: invalid argument
TransportException InvalidArgument: Network: invalid argument
TransportException AddressInUse: Network: address in use
TransportException InvalidArgument: Network: invalid argument
TransportException InvalidArgument: Network: invalid argument
-- other methods
ValueError: Listener::announce(): Argument #1 ($announcement) has an unknown key "motd"
ValueError: Listener::announce(): Argument #1 ($announcement) has a "players" that must be between 0 and 2147483647
ValueError: Runtime::dial(): Argument #1 ($address) must be an address such as "203.0.113.7:19132"
ValueError: Runtime::dial(): Argument #2 ($options) has a "localAddress" that must be an address such as "0.0.0.0:19132"
ValueError: Runtime::dial(): Argument #2 ($options) has an unknown key "tlsAnchors"
ValueError: Runtime::dial(): Argument #2 ($options) has a "timeoutMs" that must be between 1 and 4294967295
ValueError: Runtime::dialLan(): Argument #2 ($serverNetworkId) must be an unsigned decimal number of 64 bits other than 0
ValueError: Runtime::dialLan(): Argument #2 ($serverNetworkId) must be an unsigned decimal number of 64 bits other than 0
ValueError: Runtime::dialLan(): Argument #3 ($options) has a "networkId" that must be an unsigned decimal number of 64 bits
ValueError: Runtime::dialLan(): Argument #3 ($options) has an unknown key "host"
ValueError: Runtime::scanLan(): Argument #1 ($options) has a "durationMs" that must be between 1 and 4294967295
ValueError: Runtime::scanLan(): Argument #1 ($options) has an unknown key "duration"
TypeError: Runtime::query(): Argument #2 ($options) has a "https" that must be of type bool, string given
ValueError: Runtime::signInXbox(): Argument #1 ($options) has an unknown key "endpoints.live"
TypeError: Runtime::signInXbox(): Argument #1 ($options) has a "onDeviceCode" that must be of type callable, string given
TypeError: Runtime::signInXbox(): Argument #1 ($options) has a "onSignedOut" that must be of type callable, string given
TransportException InvalidArgument: Network: invalid argument
TypeError: Session::send(): Argument #2 ($channel) must be of type BetterAltay\Nethernet\MessageChannel, int given
TypeError: Cannot assign BetterAltay\Nethernet\MessageChannel to reference held by property TypedChannel::$channel of type int
