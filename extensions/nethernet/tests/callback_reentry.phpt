--TEST--
A callback of the runtime cannot suspend its Fiber, wait or run another round, and what refuses it does not stop the network
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

/** The uncaught exceptions of callbacks are warnings, which PHP does not give to an error handler. */
ob_start(function(string $output) : string{
	return preg_replace('/\n(?:PHP )?Warning: +Uncaught (\w+: .*) in .*:\d+\n(?:(?!  thrown in ).*\n)*  thrown in .*\n/', "warning: $1\n", $output);
});

/** Joins a listener with a filter, driving the runtime from a Fiber, where a filter could try to suspend. */
function tryJoin(callable $filter) : void{
	$runtime = new Runtime();
	$runtime->spawn(function() use ($runtime, $filter) : void{
		$listener = $runtime->listen([
			"endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false,
			"filter" => fn() => $filter($runtime)
		]);
		try{
			$runtime->dial($listener->endpointAddress());
			echo "joined\n";
		}catch(BetterAltay\Nethernet\NethernetException){
			echo "refused\n";
		}
		$listener->close();
	});
	$driver = new Fiber(fn() => $runtime->run());
	$driver->start();
	var_dump($driver->isTerminated());
}

tryJoin(fn() => Fiber::suspend());
tryJoin(fn(Runtime $runtime) => $runtime->poll());
tryJoin(fn(Runtime $runtime) => $runtime->run());
tryJoin(fn(Runtime $runtime) => $runtime->sleep(1));
tryJoin(fn(Runtime $runtime) => $runtime->listen(["endpoint" => "127.0.0.1:0"]));
tryJoin(fn(Runtime $runtime) => $runtime->isActive());

// what the callback returns is freed under the same rules
tryJoin(fn() => new class{
	public function __destruct(){
		Fiber::suspend();
	}
});

// the logger follows the same rules
$calls = 0;
$runtime = new Runtime(0, function() use (&$runtime, &$calls) : void{
	if($calls++ === 0){
		$runtime->poll();
	}
});
$runtime->poll();
var_dump($calls > 0);

// a Fiber that the round resumed may wait, but it cannot run a round inside the round
$runtime = new Runtime();
$runtime->spawn(function() use ($runtime) : void{
	$runtime->sleep(1);
	try{
		$runtime->poll();
	}catch(Error $e){
		echo $e->getMessage(), "\n";
	}
	$runtime->sleep(1);
	echo "slept\n";
});
$runtime->run();
?>
--EXPECT--
warning: FiberError: Cannot switch fibers in current execution context
refused
bool(true)
warning: Error: The runtime is already running: poll() and run() cannot be called from a callback or a Fiber of the runtime
refused
bool(true)
warning: Error: The runtime is already running: poll() and run() cannot be called from a callback or a Fiber of the runtime
refused
bool(true)
warning: Error: This method waits and cannot be called from a callback of the runtime
refused
bool(true)
warning: Error: This method waits and cannot be called from a callback of the runtime
refused
bool(true)
joined
bool(true)
warning: FiberError: Cannot switch fibers in current execution context
refused
bool(true)
warning: Error: The runtime is already running: poll() and run() cannot be called from a callback or a Fiber of the runtime
bool(true)
The runtime is already running: poll() and run() cannot be called from a callback or a Fiber of the runtime
slept
