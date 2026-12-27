--TEST--
The logger receives the records of its level and above, and what it throws does not stop the network
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\LogLevel;
use BetterAltay\Nethernet\Runtime;

function play(Runtime $runtime) : void{
	$runtime->spawn(function() use ($runtime) : void{
		$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false]);
		$session = $runtime->dial($listener->endpointAddress());
		$listener->accept();
		$session->close();
		$runtime->sleep(50);
		$listener->close();
	});
	$runtime->run();
}

$records = [];
play(new Runtime(logger: function(string $level, string $category, string $message, array $fields) use (&$records) : void{
	$records["$category $level"] = $fields;
}));
var_dump(isset($records["net.runtime info"], $records["net.listener info"], $records["net.session info"]));
var_dump(count(preg_grep('/ (trace|debug)$/', array_keys($records))));

$records = [];
play(new Runtime(0, function(string $level, string $category) use (&$records) : void{
	$records[] = "$category $level";
}, LogLevel::Warning));
var_dump($records);

$calls = 0;
play(new Runtime(0, function() use (&$calls) : void{
	if(++$calls === 1){
		throw new RuntimeException("from the logger");
	}
}));
var_dump($calls > 1);

try{
	new Runtime(0, null, "warning");
}catch(TypeError $e){
	echo $e->getMessage(), "\n";
}

// a logger that holds its own runtime is collected
$weak = (function() : WeakReference{
	$holder = new stdClass();
	$holder->runtime = new Runtime(0, function() use ($holder) : void{});
	return WeakReference::create($holder->runtime);
})();
gc_collect_cycles();
var_dump($weak->get());
?>
--EXPECTF--
bool(true)
int(0)
array(0) {
}

Warning: Uncaught RuntimeException: from the logger in %s:%d
%A
bool(true)
BetterAltay\Nethernet\Runtime::__construct(): Argument #3 ($logLevel) must be of type BetterAltay\Nethernet\LogLevel, string given
NULL
