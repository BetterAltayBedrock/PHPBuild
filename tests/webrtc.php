<?php

/*
 * Connects two WebRTC peers, one of them in another thread, and checks that messages come back intact.
 * This is the transport NetherNet runs on.
 */

declare(strict_types=1);

use parallel\Channel;
use parallel\Runtime;
use pmmp\webrtc\DataChannelOptions;
use pmmp\webrtc\GatheringState;
use pmmp\webrtc\PeerConnection;
use pmmp\webrtc\PeerConnectionOptions;

const TIMEOUT = 30.0;
const MESSAGES = 100;

$offers = Channel::make("offers", 1);
$answers = Channel::make("answers", 1);
$stop = Channel::make("stop", 1);

$server = (new Runtime())->run(static function() : int{
	$peer = new PeerConnection(PeerConnectionOptions::create()->setBindAddress("127.0.0.1"));
	$peer->setRemoteOffer(Channel::open("offers")->recv());
	while($peer->getGatheringState() !== GatheringState::COMPLETE){
		usleep(1000);
	}
	Channel::open("answers")->send($peer->getLocalDescription());

	$events = new \parallel\Events();
	$events->setBlocking(false);
	$events->addChannel(Channel::open("stop"));
	$channels = [];
	$echoed = 0;
	while($events->poll() === null){
		array_push($channels, ...$peer->pollDataChannels());
		foreach($channels as $channel){
			while(($message = $channel->receive()) !== null){
				$channel->send(strrev($message));
				$echoed++;
			}
		}
		usleep(500);
	}
	$peer->close();
	return $echoed;
});

$peer = new PeerConnection(PeerConnectionOptions::create()->setBindAddress("127.0.0.1"));
$channels = [
	$peer->createDataChannel("ReliableDataChannel"),
	$peer->createDataChannel("UnreliableDataChannel", DataChannelOptions::create()->setUnordered(true)->setMaxRetransmits(0))
];
$deadline = microtime(true) + TIMEOUT;
$wait = static function(\Closure $condition, string $what) use ($deadline) : mixed{
	while(($result = $condition()) === null || $result === false){
		if(microtime(true) > $deadline){
			fwrite(STDERR, "Timed out waiting for $what\n");
			exit(1);
		}
		usleep(500);
	}
	return $result;
};

$wait(static fn() => $peer->getGatheringState() === GatheringState::COMPLETE, "local candidates");
$offers->send($peer->getLocalDescription());
$peer->setRemoteAnswer($answers->recv());
$wait(static fn() => $channels[0]->isOpen() && $channels[1]->isOpen(), "the channels to open");

$start = microtime(true);
for($i = 0; $i < MESSAGES; $i++){
	$message = random_bytes([1, 60, 900, 60000][$i % 4]);
	$channels[0]->send($message);
	if($wait(static fn() => $channels[0]->receive(), "message $i") !== strrev($message)){
		fwrite(STDERR, "Message $i came back changed\n");
		exit(1);
	}
}
$elapsed = microtime(true) - $start;
$stop->send(1);
$echoed = $server->value();
$peer->close();
if($echoed !== MESSAGES){
	fwrite(STDERR, "The server saw $echoed messages instead of " . MESSAGES . "\n");
	exit(1);
}
printf("%d messages intact, %.1f ms each\n", MESSAGES, $elapsed / MESSAGES * 1000);
