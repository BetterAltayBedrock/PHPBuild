--TEST--
A runtime can be dropped with dials, scans, queries and sign-ins in flight, whatever they had come to
--EXTENSIONS--
nethernet
--SKIPIF--
<?php if (getenv("SKIP_SLOW_TESTS")) die("skip slow test"); ?>
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

// two servers that take what they are sent and never answer
$tcp = stream_socket_server("tcp://127.0.0.1:0");
$udp = stream_socket_server("udp://127.0.0.1:0", $code, $message, STREAM_SERVER_BIND);
$tcpAddress = stream_socket_get_name($tcp, false);
$udpAddress = stream_socket_get_name($udp, false);

$never = function() : bool{
	echo "a callback ran\n";
	return true;
};
$operations = [
	"scan" => fn(Runtime $runtime) => $runtime->scanLan(["durationMs" => 60000, "broadcastAddress" => $udpAddress]),
	"query" => fn(Runtime $runtime) => $runtime->query($tcpAddress, ["timeoutMs" => 60000]),
	"failing query" => fn(Runtime $runtime) => $runtime->query("127.0.0.1:1", ["timeoutMs" => 60000]),
];
$sessions = [
	"dial" => fn(Runtime $runtime) => $runtime->dial($tcpAddress, ["timeoutMs" => 60000, "trust" => $never]),
	"LAN dial" => fn(Runtime $runtime) => $runtime->dialLan($udpAddress, 7, ["timeoutMs" => 60000, "trust" => $never]),
	"sign-in" => fn(Runtime $runtime) => $runtime->signInXbox(["onDeviceCode" => $never, "onRefreshToken" => $never,
		"endpoints" => ["liveDeviceCode" => "https://$tcpAddress/", "liveToken" => "https://$tcpAddress/", "discovery" => "https://$tcpAddress/"]]),
];

/** Starts everything, polls some rounds, and drops the runtime, with the waiting Fibers still held or not. */
function drop(array $starts, int $rounds, bool $holdFibers) : void{
	$runtime = new Runtime(0, function(){}, BetterAltay\Nethernet\LogLevel::Trace);
	$fibers = [];
	$ended = 0;
	foreach($starts as $start){
		$fibers[] = $runtime->spawn(function() use ($start, $runtime, &$ended) : void{
			try{
				$start($runtime);
			}catch(BetterAltay\Nethernet\NethernetException){
			}finally{
				$ended++;
			}
		});
	}
	for($i = 0; $i < $rounds; $i++){
		$runtime->poll(1);
	}
	if(!$holdFibers){
		$fibers = [];
	}
	$begin = hrtime(true);
	unset($runtime, $start);
	$fibers = [];
	gc_collect_cycles();
	$seconds = (hrtime(true) - $begin) / 1e9;
	if($seconds > 1){
		echo "the drop took $seconds s\n";
	}
	if($ended !== count($starts)){
		echo "only $ended ended\n";
	}
}

// before their first task ran, which costs nothing, and once they wait for an answer
for($i = 0; $i < 40; $i++){
	drop($operations, 0, $i % 2 === 0);
}
drop($operations, 3, true);
echo "operations\n";
drop($sessions + $operations, 0, true);
drop($sessions + $operations, 5, true);
echo "sessions\n";

// dials whose Fiber stopped waiting, at different points of a server answering them
$server = new Runtime();
$address = null;
$listener = null;
$server->spawn(function() use ($server, &$address, &$listener) : void{
	$listener = $server->listen(["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false]);
	$address = $listener->endpointAddress();
	while(($session = $listener->accept()) !== null){
		$server->spawn(fn() => $session->receive());
	}
});
while($address === null){
	$server->poll(10);
}
$client = new Runtime();
foreach([1, 2, 5, 10] as $rounds){
	$fiber = $client->spawn(fn() => $client->dial($address));
	for($i = 0; $i < 40 && !$fiber->isTerminated(); $i++){
		$client->poll(1);
		$server->poll(1);
		if($i === $rounds){
			try{
				$fiber->throw(new LogicException("not needed any more"));
			}catch(LogicException){
				echo "interrupted\n";
			}
		}
	}
}
$client->spawn(fn() => $client->dial($address));
$client->poll(1);
$server->poll(1);
unset($client, $fiber);
gc_collect_cycles();
$listener->close();
$server->run();
echo "done\n";
?>
--EXPECT--
operations
sessions
interrupted
interrupted
interrupted
interrupted
done
