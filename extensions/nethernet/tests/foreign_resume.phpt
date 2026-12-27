--TEST--
A Fiber that waits on the runtime and is resumed by the script gets an error, and nothing stays waiting for it
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

$runtime = new Runtime();
$runtime->spawn(function() use ($runtime) : void{
	$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false]);
	$client = $runtime->dial($listener->endpointAddress());
	$server = $listener->accept();

	$reader = $runtime->spawn(function() use ($server, $runtime) : void{
		foreach(["resumed", "thrown at"] as $how){
			try{
				$server->receive();
				echo "received\n";
			}catch(Throwable $e){
				echo "$how: ", get_class($e), ": ", $e->getMessage(), "\n";
			}
		}
		$before = hrtime(true);
		try{
			$runtime->sleep(100);
		}catch(Throwable $e){
			echo "sleeping: ", get_class($e), "\n";
		}
		// neither the interrupted waits nor the interrupted sleep wake this one early
		$runtime->sleep(200);
		var_dump(hrtime(true) - $before > 190e6);
		var_dump($server->receive());
	});
	$reader->resume();
	$reader->throw(new LogicException("mine"));
	$reader->resume();

	$client->send("hello");
	$runtime->sleep(400);
	var_dump($reader->isTerminated());

	// a Fiber the runtime was about to resume is not resumed again for the wait that ended
	$first = $second = null;
	$first = $runtime->spawn(function() use ($runtime, &$second) : void{
		$runtime->sleep(10);
		$second->resume();
	});
	$second = $runtime->spawn(function() use ($runtime) : void{
		try{
			$runtime->sleep(10);
		}catch(Error){
			echo "interrupted\n";
		}
		Fiber::suspend();
		echo "not reached\n";
	});
	$runtime->sleep(50);
	var_dump($first->isTerminated(), $second->isSuspended());
	$listener->close();
});
$runtime->run();
var_dump($runtime->isActive());
echo "done\n";
?>
--EXPECT--
resumed: Error: A Fiber that waits on the runtime may only be resumed by the runtime
thrown at: LogicException: mine
sleeping: Error
bool(true)
string(5) "hello"
bool(true)
interrupted
bool(true)
bool(true)
bool(false)
done
