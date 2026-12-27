--TEST--
A server and its clients exchange messages from different threads
--EXTENSIONS--
nethernet
parallel
--FILE--
<?php
$channel = parallel\Channel::make("address", 1);
$server = (new parallel\Runtime())->run(static function(int $clients) : int{
	$runtime = new BetterAltay\Nethernet\Runtime();
	$echoed = 0;
	$runtime->spawn(function() use ($runtime, $clients, &$echoed) : void{
		$listener = $runtime->listen(["endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false]);
		$address = $listener->endpointAddress();
		for($i = 0; $i < $clients; $i++){
			parallel\Channel::open("address")->send($address);
		}
		$open = $clients;
		for($i = 0; $i < $clients; $i++){
			$session = $listener->accept();
			$runtime->spawn(function() use ($session, $listener, &$echoed, &$open) : void{
				while(($message = $session->receive()) !== null){
					$session->send($message);
					$echoed++;
				}
				if(--$open === 0){
					$listener->close();
				}
			});
		}
	});
	$runtime->run();
	return $echoed;
}, [3]);

$clients = [];
for($i = 0; $i < 3; $i++){
	$clients[] = (new parallel\Runtime())->run(static function(int $id) : int{
		$runtime = new BetterAltay\Nethernet\Runtime();
		$good = 0;
		$runtime->spawn(function() use ($runtime, $id, &$good) : void{
			$session = $runtime->dial(parallel\Channel::open("address")->recv());
			for($i = 0; $i < 200; $i++){
				$message = str_repeat("$id:$i;", 1 + $i * 7 % 300);
				$session->send($message);
				$good += $session->receive() === $message ? 1 : 0;
			}
			$session->close();
		});
		$runtime->run();
		return $good;
	}, [$i]);
}
foreach($clients as $client){
	var_dump($client->value());
}
var_dump($server->value());
?>
--EXPECT--
int(200)
int(200)
int(200)
int(600)
