--TEST--
Test that LightArray rejects bad light levels and payloads, and leaves the object as it was
--SKIPIF--
<?php if(!extension_loaded('chunkutils2')) die('skip: extension not loaded'); ?>
--FILE--
<?php declare(strict_types=1);

namespace pocketmine\world\format;

$array = LightArray::fill(3);
$expected = $array->getData();

$calls = [
	"short payload" => static fn() => $array->__construct(str_repeat("A", 8)),
	"long payload" => static fn() => $array->__construct(str_repeat("A", 2049)),
];
foreach([-1, 16, 256, PHP_INT_MIN, PHP_INT_MAX] as $level){
	$calls["fill $level"] = static fn() => LightArray::fill($level);
	$calls["set $level"] = static fn() => $array->set(0, 0, 0, $level);
	$calls["isUniform $level"] = static fn() => $array->isUniform($level);
}

foreach($calls as $name => $call){
	try{
		$call();
		echo "$name: accepted\n";
	}catch(\InvalidArgumentException $e){
		echo "$name: ", $e->getMessage(), "\n";
	}
}

var_dump($array->getData() === $expected);
?>
--EXPECT--
short payload: Payload size must be 2048 bytes, but got 8 bytes
long payload: Payload size must be 2048 bytes, but got 2049 bytes
fill -1: Light level must be in range 0-15
set -1: Light level must be in range 0-15
isUniform -1: Light level must be in range 0-15
fill 16: Light level must be in range 0-15
set 16: Light level must be in range 0-15
isUniform 16: Light level must be in range 0-15
fill 256: Light level must be in range 0-15
set 256: Light level must be in range 0-15
isUniform 256: Light level must be in range 0-15
fill -9223372036854775808: Light level must be in range 0-15
set -9223372036854775808: Light level must be in range 0-15
isUniform -9223372036854775808: Light level must be in range 0-15
fill 9223372036854775807: Light level must be in range 0-15
set 9223372036854775807: Light level must be in range 0-15
isUniform 9223372036854775807: Light level must be in range 0-15
bool(true)
