--TEST--
exit() in a callback of the runtime ends the script with its status
--EXTENSIONS--
nethernet
--FILE--
<?php
/** Runs a script in a process of its own and prints its output and status. */
function run(string $code) : void{
	$command = [PHP_BINARY];
	if(php_ini_loaded_file() !== false){
		array_push($command, "-c", php_ini_loaded_file());
	}
	$file = __DIR__ . "/callback_exit_script.php";
	file_put_contents($file, "<?php\n" . $code);
	$process = proc_open([...$command, $file], [1 => ["pipe", "w"], 2 => ["redirect", 1]], $pipes);
	echo trim(stream_get_contents($pipes[1])), " / ", proc_close($process), "\n";
}

$listener = '$runtime = new BetterAltay\Nethernet\Runtime();
register_shutdown_function(function(){ echo " shutdown"; });
$runtime->spawn(function() use ($runtime){
	$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "downloadServiceKeys" => false, "filter" => function(){
		%s
	}]);
	try{
		$runtime->dial($listener->endpointAddress());
	}finally{
		echo " finally";
	}
	echo " still running";
});
$runtime->run();
echo " after run";';

run(sprintf($listener, 'echo "filter"; exit(7);'));
run(sprintf($listener, 'echo "filter"; return new class{ function __destruct(){ echo " destructor"; exit(8); } };'));
run('$runtime = new BetterAltay\Nethernet\Runtime(0, function(){ echo "logger"; exit(9); });
$runtime->poll();
echo " still running";');
?>
--CLEAN--
<?php @unlink(__DIR__ . "/callback_exit_script.php"); ?>
--EXPECT--
filter shutdown finally / 7
filter destructor shutdown finally / 8
logger / 9
