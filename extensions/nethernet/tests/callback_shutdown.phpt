--TEST--
Nothing starts outside a Fiber, and no callback runs while the runtime is being destroyed
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

$server = new Runtime();
$address = null;
$joins = 0;
$server->spawn(function() use ($server, &$address, &$joins) : void{
	$listener = $server->listen([
		"endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false,
		"filter" => function() use (&$joins) : bool{
			$joins++;
			return true;
		}
	]);
	$address = $listener->endpointAddress();
	$listener->accept();
});
while($address === null){
	$server->poll(10);
}

// a dial that could not wait does not reach the server either
$client = new Runtime();
try{
	$client->dial($address);
}catch(Error $e){
	echo $e->getMessage(), "\n";
}
for($i = 0; $i < 10; $i++){
	$client->poll(5);
	$server->poll(5);
}
var_dump($joins);

// the answer of the server arrives while the client is destroyed
$client->spawn(function() use ($client, $address) : void{
	$client->dial($address, ["trust" => function() : bool{
		echo "trust called\n";
		return true;
	}]);
});
for($i = 0; $i < 200 && $joins === 0; $i++){
	$client->poll(5);
	$server->poll(5);
}
for($i = 0; $i < 10; $i++){
	$server->poll(5);
}
var_dump($joins);
unset($client);
gc_collect_cycles();
echo "done\n";
?>
--EXPECT--
This method waits: call it inside a Fiber started with BetterAltay\Nethernet\Runtime::spawn()
int(0)
int(1)
done
