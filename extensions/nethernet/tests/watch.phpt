--TEST--
BetterAltay\Nethernet\Runtime watches streams of the script, wakes up and tells whether it has work, for other event loops
--EXTENSIONS--
nethernet
--SKIPIF--
<?php if (PHP_OS_FAMILY === 'Windows') die('skip socket pairs of AF_UNIX are not selectable on Windows'); ?>
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

$rt = new Runtime();
var_dump(Runtime::WATCH_READABLE, Runtime::WATCH_WRITABLE, $rt->isActive(), $rt->poll());

[$a, $b] = stream_socket_pair(STREAM_PF_UNIX, STREAM_SOCK_STREAM, STREAM_IPPROTO_IP);
stream_set_blocking($a, false);
stream_set_blocking($b, false);
$watch = $rt->watch($b);
var_dump($watch);

// A watch reports nothing until it is asked for something.
var_dump($rt->poll(10));
$rt->setWatchInterest($watch, Runtime::WATCH_READABLE);
var_dump($rt->poll(10));
fwrite($a, 'ping');
var_dump($rt->poll(1000));
// Readiness is reported while it holds.
var_dump($rt->poll(0));
echo fread($b, 10), "\n";
var_dump($rt->poll(0));

$rt->setWatchInterest($watch, Runtime::WATCH_READABLE | Runtime::WATCH_WRITABLE);
var_dump($rt->poll(0));
$rt->setWatchInterest($watch, 0);
var_dump($rt->poll(0));

// A second stream gets the next identifier; a cancelled one may be reused.
$second = $rt->watch($a);
$rt->setWatchInterest($second, Runtime::WATCH_WRITABLE);
var_dump($second, $rt->poll(0));
$rt->cancelWatch($second);
var_dump($rt->poll(0), $rt->watch($a));

foreach ([
    fn () => $rt->cancelWatch($second + 10),
    fn () => $rt->setWatchInterest($watch, 4),
    fn () => $rt->watch(opendir(__DIR__)),
    fn () => $rt->setWatchInterest(0, 1),
] as $attempt) {
    try {
        $attempt();
    } catch (Throwable $e) {
        echo get_class($e), ': ', $e->getMessage(), "\n";
    }
}

// wake() makes a waiting poll return; a sleeping Fiber makes the runtime active.
$rt->wake();
$t = hrtime(true);
$rt->poll(2000);
var_dump((hrtime(true) - $t) < 1e9);
$rt->spawn(fn () => $rt->sleep(20));
var_dump($rt->isActive());
$rt->run();
var_dump($rt->isActive());

// The runtime keeps the streams it watches open and lets go of them when it goes.
fclose($a);
unset($rt);
var_dump(is_resource($b));
echo "done\n";
?>
--EXPECTF--
int(1)
int(2)
bool(false)
array(0) {
}
int(1)
array(0) {
}
array(0) {
}
array(1) {
  [1]=>
  int(1)
}
array(1) {
  [1]=>
  int(1)
}
ping
array(0) {
}
array(1) {
  [1]=>
  int(2)
}
array(0) {
}
int(2)
array(1) {
  [2]=>
  int(2)
}
array(0) {
}
int(2)
ValueError: BetterAltay\Nethernet\Runtime::cancelWatch(): Argument #1 ($watch) is not a watch of this runtime
ValueError: BetterAltay\Nethernet\Runtime::setWatchInterest(): Argument #2 ($interest) must be a combination of WATCH_READABLE and WATCH_WRITABLE
ValueError: BetterAltay\Nethernet\Runtime::watch(): Argument #1 ($stream) must be a stream that can be selected
ValueError: BetterAltay\Nethernet\Runtime::setWatchInterest(): Argument #1 ($watch) is not a watch of this runtime
bool(true)
bool(true)
bool(false)
bool(true)
done
