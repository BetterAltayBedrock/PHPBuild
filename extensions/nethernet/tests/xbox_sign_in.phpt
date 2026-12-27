--TEST--
An Xbox account signs in with a code or a refresh token, and what is refused says why
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\Runtime;
use BetterAltay\Nethernet\TransportException;

require __DIR__ . "/xbox_services.inc";

$runtime = new Runtime();
$services = new XboxServices($runtime);
$options = ["endpoints" => $services->endpoints(), "onSignedOut" => function() : void{
	echo "signed out\n";
}];
$runtime->spawn(function() use ($runtime, $options) : void{
	$account = $runtime->signInXbox($options + [
		"onDeviceCode" => function(string $uri, string $code, int $expiresIn) : void{
			echo "$uri $code $expiresIn\n";
		},
		"onRefreshToken" => function(string $token) : void{
			echo preg_replace('/\d+/', "N", $token), "\n";
		}
	]);
	var_dump($account->profile(), $account->isClosed());

	$other = $runtime->signInXbox($options + ["refreshToken" => "saved"]);
	echo $other->profile()["gamertag"], "\n";

	foreach([["refreshToken" => "revoked"], []] as $refused){
		try{
			$runtime->signInXbox($options + $refused);
		}catch(TransportException $e){
			echo $e->status->name, "\n";
		}
	}

	$account->close();
	try{
		$runtime->dialXbox($account, "server");
	}catch(TransportException $e){
		echo $e->status->name, ": ", $e->getMessage(), "\n";
	}
	unset($other);
	$runtime->sleep(50);
	var_dump($account->isClosed());
});
$services->run(20);
var_dump($runtime->isActive());
?>
--EXPECT--
https://www.microsoft.com/link ABCD-1234 900
refreshN
array(3) {
  ["xuid"]=>
  string(16) "2535400000000001"
  ["gamertag"]=>
  string(5) "Steve"
  ["userHash"]=>
  string(4) "hash"
}
bool(false)
Steve
AuthFailed
InvalidArgument
Closed: The Xbox account is closed
bool(true)
bool(false)
