--TEST--
A client sees the thumbprint of the host key and decides whether to trust it
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

$runtime = new Runtime();
$runtime->spawn(function() use ($runtime) : void{
	$key = Runtime::generateIdentityKey();
	$expected = Runtime::identityThumbprint($key);
	$listener = $runtime->listen([
		"endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false, "identityKey" => $key
	]);
	$session = $runtime->dial($listener->endpointAddress(), [
		"trust" => fn(string $thumbprint) => $thumbprint === $expected
	]);
	var_dump($session->isOpen());
	$session->close();
	try{
		$runtime->dial($listener->endpointAddress(), ["trust" => fn() => false]);
	}catch(BetterAltay\Nethernet\TransportException $e){
		echo "not trusted\n";
		var_dump($e->status, $e->closeReason, $e->getCode() === $e->status->value);
	}
	$listener->close();
});
$runtime->run();
?>
--EXPECT--
bool(true)
not trusted
enum(BetterAltay\Nethernet\TransportStatus::Closed)
enum(BetterAltay\Nethernet\CloseReason::IdentityRejected)
bool(true)
