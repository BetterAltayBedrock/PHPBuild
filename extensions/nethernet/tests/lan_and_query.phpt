--TEST--
A listener is found on the local network, answers queries with its announcement and takes LAN sessions
--EXTENSIONS--
nethernet
--FILE--
<?php
$runtime = new BetterAltay\Nethernet\Runtime();
$runtime->spawn(function() use ($runtime) : void{
	$listener = $runtime->listen([
		"endpoint" => "127.0.0.1:0", "lan" => true, "name" => "LanWorld", "level" => "Nivel", "maxPlayers" => 7
	]);
	$listener->announce(["name" => "Renamed", "level" => "Nivel", "players" => 3, "maxPlayers" => 8]);

	$answer = $runtime->query($listener->endpointAddress());
	echo $answer["name"], " ", $answer["level"], " ", $answer["players"], "/", $answer["maxPlayers"], "\n";

	$servers = $runtime->scanLan(["durationMs" => 600, "broadcastAddress" => "127.0.0.1:7551"]);
	var_dump(count($servers), $servers[0]["name"], $servers[0]["networkId"] === $listener->networkId());

	$session = $runtime->dialLan($servers[0]["address"], $servers[0]["networkId"]);
	$accepted = $listener->accept();
	var_dump($accepted->form(), $session->form(), $listener->lanAddress());
	$session->send("over the LAN");
	var_dump($accepted->receive());
	$session->close();
	var_dump($accepted->receive());
	$listener->close();
});
$runtime->run();
?>
--EXPECT--
Renamed Nivel 3/8
int(1)
string(7) "Renamed"
bool(true)
enum(BetterAltay\Nethernet\SignalingForm::Lan)
enum(BetterAltay\Nethernet\SignalingForm::Lan)
string(12) "0.0.0.0:7551"
string(12) "over the LAN"
NULL
