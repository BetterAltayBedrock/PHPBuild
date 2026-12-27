--TEST--
Joins past the rate of an address, or of all addresses, are refused before the filter sees them
--EXTENSIONS--
nethernet
--FILE--
<?php
use BetterAltay\Nethernet\JoinRequest;
use BetterAltay\Nethernet\Runtime;
use BetterAltay\Nethernet\TransportException;

$runtime = new Runtime();
$runtime->spawn(function() use ($runtime) : void{
	foreach([
		"one per address" => [["offerRatePerAddress" => 1, "offerRateTotal" => 0], 2],
		"one in total" => [["offerRatePerAddress" => 0, "offerRateTotal" => 1], 2],
		"no limit" => [["offerRatePerAddress" => 0, "offerRateTotal" => 0], 40]
	] as $name => [$rates, $dials]){
		$asked = $opened = 0;
		$listener = $runtime->listen($rates + [
			"endpoint" => "127.0.0.1:0", "sessionAddress" => "127.0.0.1:0", "downloadServiceKeys" => false,
			"filter" => function(JoinRequest $join) use (&$asked) : bool{
				$asked++;
				return true;
			}
		]);
		$sessions = [];
		$pending = $dials;
		for($i = 0; $i < $dials; $i++){
			$runtime->spawn(function() use ($runtime, $listener, &$sessions, &$pending) : void{
				try{
					$sessions[] = $runtime->dial($listener->endpointAddress());
				}catch(TransportException $e){
					echo $e->closeReason->name, "\n";
				}
				$pending--;
			});
			if($dials > 10){
				$runtime->sleep(10);
			}
		}
		while($pending > 0){
			$runtime->sleep(10);
		}
		echo "$name: asked $asked, opened ", count($sessions), "\n";
		$listener->close();
	}
});
$runtime->run();
?>
--EXPECT--
SignalingFailed
one per address: asked 1, opened 1
SignalingFailed
one in total: asked 1, opened 1
no limit: asked 40, opened 40
