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
 * Runs a NetherNet server in one thread and its clients in others, with the server restarted every round, and checks
 * that every message comes back unchanged. Usage: nethernet.php [rounds] [clients]
 */

declare(strict_types=1);

use parallel\Channel;
use parallel\Runtime as Thread;

const MESSAGES = 300;

$server = static function(Channel $address, Channel $stop) : int{
	$network = new BetterAltay\Nethernet\Runtime();
	$echoed = 0;
	$network->spawn(function() use ($network, $address, $stop, &$echoed) : void{
		$listener = $network->listen(["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false,
			"offerRatePerAddress" => 0, "offerRateTotal" => 0]);
		$address->send($listener->endpointAddress());
		$network->spawn(function() use ($network, $listener, $stop) : void{
			$events = new parallel\Events();
			$events->setBlocking(false);
			$events->addChannel($stop);
			while($events->poll() === null){
				$network->sleep(20);
			}
			$listener->close();
		});
		while(($session = $listener->accept()) !== null){
			$network->spawn(function() use ($session, &$echoed) : void{
				while(($message = $session->receive()) !== null){
					$session->send($message);
					$echoed++;
				}
			});
		}
	});
	$network->run();
	return $echoed;
};

$client = static function(string $address, int $id, int $messages) : int{
	$network = new BetterAltay\Nethernet\Runtime();
	$intact = 0;
	$network->spawn(function() use ($network, $address, $id, $messages, &$intact) : void{
		$session = $network->dial($address);
		for($i = 0; $i < $messages; $i++){
			$message = pack("NN", $id, $i) . str_repeat(chr($i & 0xff), $i * 37 % 5000);
			while(!$session->send($message)){
				$session->drain();
			}
			$intact += $session->receive() === $message ? 1 : 0;
		}
		$session->close();
	});
	$network->run();
	return $intact;
};

$rounds = (int) ($argv[1] ?? 10);
$clients = (int) ($argv[2] ?? 3);
$intact = $echoed = 0;
$start = microtime(true);
for($round = 0; $round < $rounds; $round++){
	$address = new Channel(1);
	$stop = new Channel(1);
	$threads = [$serverThread = new Thread()];
	$serverResult = $serverThread->run($server, [$address, $stop]);
	$where = $address->recv();
	$results = [];
	for($id = 0; $id < $clients; $id++){
		$threads[] = $thread = new Thread();
		$results[] = $thread->run($client, [$where, $id, MESSAGES]);
	}
	foreach($results as $result){
		$intact += $result->value();
	}
	$stop->send(true);
	$echoed += $serverResult->value();
	foreach($threads as $thread){
		$thread->close();
	}
}

$expected = $rounds * $clients * MESSAGES;
printf("%d of %d messages intact, %d answered by the server, %d server restarts, JIT: %s, %.1f s\n", $intact, $expected, $echoed, $rounds, ini_get("opcache.jit"), microtime(true) - $start);
exit($intact === $expected && $echoed === $expected ? 0 : 1);
