<?php

/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/*
 * Checks the fixes of patches/parallel.patch: Events::poll() keeps to its timeout, and a channel without a name is freed
 * once nobody uses it. Usage: parallel.php [channels]
 */

declare(strict_types=1);

use parallel\Channel;
use parallel\Events;
use parallel\Runtime;

/** Memory of this process in bytes, including what PHP does not count in memory_get_usage(). */
function process_memory() : int{
	$pid = getmypid();
	if(PHP_OS_FAMILY === "Windows"){
		return (int) shell_exec("powershell -NoProfile -Command \"(Get-Process -Id $pid).PrivateMemorySize64\"");
	}
	if(PHP_OS_FAMILY === "Linux"){
		preg_match('/^VmRSS:\s+(\d+) kB/m', file_get_contents("/proc/self/status"), $m);
		return (int) $m[1] * 1024;
	}
	return (int) shell_exec("ps -o rss= -p $pid") * 1024;
}

function can_open(string $name) : bool{
	try{
		return (string) Channel::open($name) === $name;
	}catch(Channel\Error\Existence){
		return false;
	}
}

$errors = [];
$count = (int) ($argv[1] ?? 50000);

// A timeout that runs out at the very end of a second of the clock used to last until the end of a later one.
$longest = 0.0;
$channel = new Channel(1);
for($i = 0; $i < 3; $i++){
	$events = new Events();
	$events->addChannel($channel);
	$events->setTimeout(50000);
	$start = floor(microtime(true) + 0.051) + 0.949;
	while(($left = $start - microtime(true)) > 0){
		usleep($left > 0.05 ? 10000 : 0);
	}
	$before = hrtime(true);
	try{
		$events->poll();
		$errors[] = "poll() found a message in an empty channel";
	}catch(Events\Error\Timeout){
	}
	$took = (hrtime(true) - $before) / 1e6;
	$longest = max($longest, $took);
	if($took < 49 || $took > 500){
		$errors[] = sprintf("poll() with a timeout of 50 ms took %.1f ms", $took);
	}
}

$channel = new Channel(1);
$name = (string) $channel;
if(!can_open($name)){
	$errors[] = "a channel in use cannot be opened";
}
$copy = Channel::open($name);
unset($channel);
$copy->send("kept");
$events = new Events();
$events->addChannel($copy);
$event = $events->poll();
if($event->value !== "kept" || $event->source !== $name){
	$errors[] = "a channel lost its message or its name";
}
unset($copy, $events, $event);
if(can_open($name)){
	$errors[] = "a channel without a name was not freed";
}
Channel::make("named", 1);
if(!can_open("named")){
	$errors[] = "a channel with a name was freed before it was closed";
}
Channel::open("named")->close();
if(can_open("named")){
	$errors[] = "a closed channel can still be opened";
}

// One thread uses each channel while another tries to open it by its name, and all three let go of it at once.
$users = new Channel(64);
$openers = new Channel(64);
$threads = [new Runtime(), new Runtime()];
$used = $threads[0]->run(static function(Channel $users) : int{
	$received = 0;
	while(($channel = $users->recv()) !== null){
		$received += $channel->recv();
	}
	return $received;
}, [$users]);
$opened = $threads[1]->run(static function(Channel $openers) : int{
	$wrong = 0;
	while(($name = $openers->recv()) !== null){
		try{
			$wrong += (string) Channel::open($name) === $name ? 0 : 1;
		}catch(Channel\Error\Existence){
		}
	}
	return $wrong;
}, [$openers]);
$shared = 20000;
for($i = 0; $i < $shared; $i++){
	$channel = new Channel(1);
	$channel->send(1);
	$users->send($channel);
	$openers->send((string) $channel);
	unset($channel);
}
$users->send(null);
$openers->send(null);
if($used->value() !== $shared || $opened->value() !== 0){
	$errors[] = "threads that share channels got wrong messages or names";
}
foreach($threads as $thread){
	$thread->close();
}

$create = static function(int $count) : void{
	for($i = 0; $i < $count; $i++){
		$channel = new Channel(Channel::Infinite);
		$channel->send(["number" => $i, "text" => str_repeat("x", 200)]);
	}
};
$create(5000);
$before = process_memory();
$create($count);
$left = (process_memory() - $before) / $count;
if($before <= 0){
	$errors[] = "could not measure the memory of the process";
}elseif($left > 100){
	$errors[] = sprintf("each channel leaves %.0f bytes in memory", $left);
}

printf("poll() with a timeout of 50 ms took %.1f ms at most, %d channels shared by threads, %.0f bytes left by each of %d channels\n", $longest, $shared, max(0, $left), $count);
foreach($errors as $error){
	echo "ERROR: $error\n";
}
exit($errors === [] ? 0 : 1);
