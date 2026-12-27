--TEST--
Test that a PalettedBlockArray can't be constructed again, however it was created
--SKIPIF--
<?php if(!extension_loaded("chunkutils2")) die("skip extension not loaded"); ?>
--FILE--
<?php

use pocketmine\world\format\io\SubChunkConverter;
use pocketmine\world\format\PalettedBlockArray;

$constructed = new PalettedBlockArray(1);
$arrays = [
	"constructed" => $constructed,
	"fromData" => PalettedBlockArray::fromData(0, "", [1]),
	"clone" => clone $constructed,
	"unserialize" => unserialize(serialize($constructed)),
	"converter" => SubChunkConverter::convertSubChunkXZY(str_repeat("\x00", 4096), str_repeat("\x00", 2048)),
];
foreach($arrays as $name => $array){
	$before = $array->get(0, 0, 0);
	try{
		$array->__construct(2);
		echo "$name: accepted\n";
	}catch(\Error $e){
		echo "$name: ", $e->getMessage(), "\n";
	}
	var_dump($array->get(0, 0, 0) === $before);
}

//objects whose constructor fails have nothing to free
foreach([-1, "x"] as $value){
	try{
		new PalettedBlockArray($value);
	}catch(\Throwable $e){
		echo get_class($e), "\n";
	}
}
//the data of an object that can't be unserialized
try{
	unserialize('C:42:"pocketmine\world\format\PalettedBlockArray":4:{i:0;}');
}catch(\Exception $e){
	echo $e->getMessage(), "\n";
}
?>
--EXPECT--
constructed: Object is already constructed
bool(true)
fromData: Object is already constructed
bool(true)
clone: Object is already constructed
bool(true)
unserialize: Object is already constructed
bool(true)
converter: Object is already constructed
bool(true)
InvalidArgumentException
TypeError
Failed to unserialize word array
