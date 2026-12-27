--TEST--
Test that PalettedBlockArray rejects values of the wrong type or size
--SKIPIF--
<?php
if(!extension_loaded("chunkutils2")) die("skip extension not loaded");
if(PHP_INT_SIZE !== 8) die("skip only for 64-bit");
?>
--FILE--
<?php

use pocketmine\world\format\PalettedBlockArray;

function attempt(string $name, \Closure $call) : void{
	try{
		$call();
		echo "$name: accepted\n";
	}catch(\Throwable $e){
		echo "$name: ", get_class($e), ": ", $e->getMessage(), "\n";
	}
}

$words = str_repeat("\x00", 512);
foreach(["abc", 1.5, null, [1]] as $entry){
	attempt("palette entry " . gettype($entry), static fn() => PalettedBlockArray::fromData(1, $words, [1, $entry]));
}

$reference = 7;
$array = PalettedBlockArray::fromData(1, $words, [&$reference]);
var_dump($array->get(0, 0, 0));

$words = str_repeat("\x00", PalettedBlockArray::getExpectedWordArraySize(4));
foreach([260, -252, 7] as $bits){
	attempt("bits per block $bits", static fn() => PalettedBlockArray::fromData($bits, $words, [1]));
}

$array = new PalettedBlockArray(1);
foreach([-1, (1 << 32) + 5] as $value){
	attempt("set $value", static fn() => $array->set(0, 0, 0, $value));
	attempt("replace $value", static fn() => $array->replaceAll($value, 9));
	attempt("replace with $value", static fn() => $array->replaceAll(1, $value));
}
var_dump($array->get(0, 0, 0), $array->getPalette());
?>
--EXPECT--
palette entry string: TypeError: palette entries must be of type int, string given
palette entry double: TypeError: palette entries must be of type int, float given
palette entry NULL: TypeError: palette entries must be of type int, null given
palette entry array: TypeError: palette entries must be of type int, array given
int(7)
bits per block 260: InvalidArgumentException: invalid bits-per-block: 260
bits per block -252: InvalidArgumentException: invalid bits-per-block: -252
bits per block 7: RuntimeException: invalid bits-per-block: 7
set -1: InvalidArgumentException: value -1 is too large to be used as a palette entry
replace -1: InvalidArgumentException: value -1 is too large to be used as a palette entry
replace with -1: InvalidArgumentException: value -1 is too large to be used as a palette entry
set 4294967301: InvalidArgumentException: value 4294967301 is too large to be used as a palette entry
replace 4294967301: InvalidArgumentException: value 4294967301 is too large to be used as a palette entry
replace with 4294967301: InvalidArgumentException: value 4294967301 is too large to be used as a palette entry
int(1)
array(1) {
  [0]=>
  int(1)
}
