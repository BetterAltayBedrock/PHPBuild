--TEST--
Closing a watched stream stops its watch, and the identifier is free again after cancelWatch()
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

/** @return resource[] */
function pair() : array{
	$family = PHP_OS_FAMILY === "Windows" ? STREAM_PF_INET : STREAM_PF_UNIX;
	return stream_socket_pair($family, STREAM_SOCK_STREAM, 0);
}

$runtime = new Runtime();
[$a, $b] = pair();
$watch = $runtime->watch($a);
$runtime->setWatchInterest($watch, Runtime::WATCH_READABLE);
fwrite($b, "x");
var_dump($runtime->poll(1000));
fclose($a);

// on Linux the new stream gets the number of the closed descriptor
[$c, $d] = pair();
$second = $runtime->watch($c);
var_dump($second);
$runtime->setWatchInterest($second, Runtime::WATCH_READABLE);
var_dump($runtime->poll(50));
$runtime->setWatchInterest($watch, 0);
try{
	$runtime->setWatchInterest($watch, Runtime::WATCH_READABLE);
}catch(ValueError $e){
	echo $e->getMessage(), "\n";
}
$runtime->cancelWatch($watch);
fwrite($d, "y");
var_dump($runtime->poll(1000));

// the identifier of a cancelled watch is used again
[$e, $f] = pair();
var_dump($runtime->watch($e));

// a stream closed after its watch became ready, by a Fiber of the same round
$runtime->spawn(function() use ($runtime, $c) : void{
	$runtime->sleep(0);
	fclose($c);
});
var_dump($runtime->poll(50));

// what the runtime opens next may get the number of a stream closed since the last round
$runtime->setWatchInterest($watch, Runtime::WATCH_READABLE);
fclose($e);
$runtime->spawn(function() use ($runtime, $watch) : void{
	$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false]);
	$runtime->cancelWatch($watch);
	var_dump($runtime->dial($listener->endpointAddress())->isOpen());
	$listener->close();
});
$runtime->run();
echo "done\n";
?>
--EXPECT--
array(1) {
  [1]=>
  int(1)
}
int(2)
array(0) {
}
BetterAltay\Nethernet\Runtime::setWatchInterest(): Argument #1 ($watch) is a watch whose stream was closed
array(1) {
  [2]=>
  int(1)
}
int(1)
array(0) {
}
bool(true)
done
