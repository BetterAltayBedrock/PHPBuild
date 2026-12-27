--TEST--
A fatal error in a callback, or the memory limit met while messages arrive, ends the script cleanly
--EXTENSIONS--
nethernet
--SKIPIF--
<?php if (getenv("USE_ZEND_ALLOC") === "0") die("skip the memory limit needs the Zend allocator"); ?>
--FILE--
<?php
/** Runs a script in a process of its own and prints the lines of its output that matter, and its status. */
function run(string $code) : void{
	$command = [PHP_BINARY];
	if(php_ini_loaded_file() !== false){
		array_push($command, "-c", php_ini_loaded_file());
	}
	$file = __DIR__ . "/callback_fatal_script.php";
	file_put_contents($file, "<?php\n" . $code);
	$process = proc_open([...$command, "-d", "html_errors=0", $file], [1 => ["pipe", "w"], 2 => ["redirect", 1]], $pipes);
	foreach(explode("\n", stream_get_contents($pipes[1])) as $line){
		if(preg_match('/^(> .*|(?:PHP )?Fatal error: .*?)(?: in .*| of .*)?$/', rtrim($line), $m) === 1){
			echo $m[1], "\n";
		}
	}
	echo "status ", proc_close($process), "\n";
}

run('$runtime = new BetterAltay\Nethernet\Runtime();
$calls = 0;
register_shutdown_function(function() use (&$calls, $runtime){
	echo "> filter called $calls times\n";
	$runtime->run();
	echo "> the runtime still works\n";
});
$runtime->spawn(function() use ($runtime, &$calls){
	$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "downloadServiceKeys" => false, "filter" => function() use (&$calls){
		$calls++;
		eval("class Base{ final function f(){} } class Derived extends Base{ function f(){} }");
	}]);
	try{
		$runtime->dial($listener->endpointAddress());
	}catch(BetterAltay\Nethernet\NethernetException $e){
		echo "> refused\n";
	}
});
$runtime->run();');

run('$runtime = new BetterAltay\Nethernet\Runtime();
register_shutdown_function(function() use ($runtime){
	$runtime->poll();
	echo "> the runtime still works\n";
});
$runtime->spawn(function() use ($runtime){
	$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "downloadServiceKeys" => false]);
	$client = $runtime->dial($listener->endpointAddress());
	$server = $listener->accept();
	ini_set("memory_limit", memory_get_usage() + 3000000);
	$message = str_repeat("x", 200000);
	for($i = 0; $i < 1000; $i++){
		while(!$client->send($message)){
			$client->drain();
		}
	}
});
$runtime->run();');
?>
--CLEAN--
<?php @unlink(__DIR__ . "/callback_fatal_script.php"); ?>
--EXPECT--
Fatal error: Cannot override final method Base::f()
> filter called 1 times
> refused
> the runtime still works
status 255
Fatal error: Allowed memory size
> the runtime still works
status 255
