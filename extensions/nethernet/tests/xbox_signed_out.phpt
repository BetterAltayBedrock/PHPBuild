--TEST--
An account whose saved sign-in is refused later says so, and asks for a new code when it can
--EXTENSIONS--
nethernet
--SKIPIF--
<?php
if(getenv("SKIP_SLOW_TESTS")){
	die("skip the shortest time between renewals is a minute");
}
?>
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;

require __DIR__ . "/xbox_services.inc";

$runtime = new Runtime();
$services = new XboxServices($runtime);
$services->lifetime = 1;
$events = [];
$runtime->spawn(function() use ($runtime, $services, &$events) : void{
	$options = ["endpoints" => $services->endpoints(), "refreshToken" => "saved"];
	$silent = $runtime->signInXbox($options + ["onSignedOut" => function() use (&$events) : void{
		$events[] = "without onDeviceCode: signed out";
	}]);
	$asking = $runtime->signInXbox($options + [
		"onSignedOut" => function() use (&$events) : void{
			$events[] = "with onDeviceCode: signed out";
			throw new RuntimeException("from the callback");
		},
		"onDeviceCode" => function(string $uri, string $code) use (&$events) : void{
			$events[] = "with onDeviceCode: $code";
		}
	]);
	echo "signed in\n";
	$services->refusesRefresh = true;
	for($i = 0; $i < 900 && count($events) < 3; $i++){
		$runtime->sleep(100);
		if($i % 100 === 99){
			echo "waiting\n"; // run-tests.php takes a minute of silence for a hang
		}
	}
	var_dump($silent->isClosed(), $asking->isClosed());
	$silent->close();
	$asking->close();
});
$services->run(100);
sort($events);
print_r($events);
?>
--EXPECTF--
signed in
%AWarning: Uncaught RuntimeException: from the callback in %s:%d
%A
bool(false)
bool(false)
Array
(
    [0] => with onDeviceCode: ABCD-1234
    [1] => with onDeviceCode: signed out
    [2] => without onDeviceCode: signed out
)
