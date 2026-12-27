--TEST--
A session whose peer was lost while the script did not poll can be dropped, also with its runtime
--EXTENSIONS--
nethernet
--SKIPIF--
<?php if (getenv("SKIP_SLOW_TESTS")) die("skip slow test"); ?>
--FILE--
<?php
/** Opens two sessions, stops polling for longer than a connection lives without an answer, and drops them. */
function stall(bool $dropRuntimeFirst) : Closure{
	$runtime = new BetterAltay\Nethernet\Runtime();
	$kept = [];
	$runtime->spawn(function() use ($runtime, &$kept) : void{
		$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false]);
		for($i = 0; $i < 2; $i++){
			$kept[] = $runtime->dial($listener->endpointAddress());
			$kept[] = $listener->accept();
		}
		$kept[] = $listener;
		$runtime->stop();
	});
	$runtime->run();
	return function() use (&$runtime, &$kept, $dropRuntimeFirst) : void{
		if($dropRuntimeFirst){
			$runtime = null;
			$kept = [];
		}else{
			$kept = [];
			$runtime = null;
		}
	};
}

$drops = [stall(false), stall(true)];
sleep(31);
foreach($drops as $drop){
	$drop();
	// what was freed twice shows when its memory is used again
	$reused = [];
	for($i = 0; $i < 2000; $i++){
		$reused[] = str_repeat("a", 100 + $i);
	}
	echo count($reused), "\n";
}
echo "done\n";
?>
--EXPECT--
2000
2000
done
