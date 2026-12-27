--TEST--
The objects of the extension cannot be serialized, cloned, made by the script or given properties; a join request is read-only
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\JoinRequest;
use BetterAltay\Nethernet\Listener;
use BetterAltay\Nethernet\Runtime;
use BetterAltay\Nethernet\Session;
use BetterAltay\Nethernet\XboxAccount;

function attempt(callable $call) : void{
	try{
		$call();
		echo "accepted\n";
	}catch(Throwable $e){
		echo get_class($e), ": ", $e->getMessage(), "\n";
	}
}

function inspect(object $object) : void{
	attempt(fn() => serialize($object));
	attempt(fn() => clone $object);
	attempt(fn() => $object->extra = 1);
}

$runtime = new Runtime();
inspect($runtime);
$runtime->spawn(function() use ($runtime) : void{
	$kept = null;
	$listener = $runtime->listen([
		"endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false,
		"filter" => function(JoinRequest $join) use (&$kept) : bool{
			$kept = $join;
			return true;
		}
	]);
	$session = $runtime->dial($listener->endpointAddress(), ["networkId" => "somebody"]);
	inspect($listener);
	inspect($session);
	var_dump($kept->form, $kept->networkId, str_starts_with($kept->remoteAddress, "127.0.0.1:"), $kept->isPlayerVerified);
	var_dump(is_array(json_decode($kept->playerClaims ?? "[]", true)));
	attempt(fn() => serialize($kept));
	attempt(fn() => $kept->isPlayerVerified = true);
	$listener->close();
});
$runtime->run();

foreach([JoinRequest::class, Listener::class, Session::class, XboxAccount::class] as $class){
	attempt(fn() => new $class());
}
?>
--EXPECT--
Exception: Serialization of 'BetterAltay\Nethernet\Runtime' is not allowed
Error: Trying to clone an uncloneable object of class BetterAltay\Nethernet\Runtime
Error: Cannot create dynamic property BetterAltay\Nethernet\Runtime::$extra
Exception: Serialization of 'BetterAltay\Nethernet\Listener' is not allowed
Error: Trying to clone an uncloneable object of class BetterAltay\Nethernet\Listener
Error: Cannot create dynamic property BetterAltay\Nethernet\Listener::$extra
Exception: Serialization of 'BetterAltay\Nethernet\Session' is not allowed
Error: Trying to clone an uncloneable object of class BetterAltay\Nethernet\Session
Error: Cannot create dynamic property BetterAltay\Nethernet\Session::$extra
enum(BetterAltay\Nethernet\SignalingForm::Endpoint)
string(8) "somebody"
bool(true)
bool(false)
bool(true)
Exception: Serialization of 'BetterAltay\Nethernet\JoinRequest' is not allowed
Error: Cannot modify readonly property BetterAltay\Nethernet\JoinRequest::$isPlayerVerified
Error: Call to private BetterAltay\Nethernet\JoinRequest::__construct() from global scope
Error: Call to private BetterAltay\Nethernet\Listener::__construct() from global scope
Error: Call to private BetterAltay\Nethernet\Session::__construct() from global scope
Error: Call to private BetterAltay\Nethernet\XboxAccount::__construct() from global scope
