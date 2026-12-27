--TEST--
Test that ByteBufferReader can't be unserialized with an offset outside of its buffer
--FILE--
<?php

use pmmp\encoding\ByteBufferReader;

$buffer = new ByteBufferReader("hello world");

foreach([0, 6, 11] as $offset){
	$buffer->setOffset($offset);
	$buffer2 = unserialize(serialize($buffer));
	var_dump($buffer2->getOffset(), $buffer2->getUnreadLength());
}

foreach([12, 64, -1, PHP_INT_MIN, PHP_INT_MAX] as $offset){
	try{
		$buffer2 = unserialize(str_replace("i:11;", "i:$offset;", serialize($buffer)));
		echo "accepted $offset\n";
	}catch(\ValueError $e){
		echo $e->getMessage() . PHP_EOL;
	}
	try{
		$buffer->__unserialize(["buffer" => "abc", "offset" => $offset]);
		echo "accepted $offset\n";
	}catch(\ValueError $e){
		echo $e->getMessage() . PHP_EOL;
	}
}
//failed calls don't change the object
var_dump($buffer->getData(), $buffer->getOffset());

$buffer->__unserialize(["buffer" => str_repeat("ab", 2), "offset" => 1]);
var_dump($buffer->getData(), $buffer->readByteArray(3));

try{
	$buffer->__unserialize(["buffer" => "abc", "offset" => "1"]);
}catch(\Exception $e){
	echo $e->getMessage() . PHP_EOL;
}

?>
--EXPECT--
int(0)
int(11)
int(6)
int(5)
int(11)
int(0)
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
Offset must not be less than zero or greater than the available data size
string(11) "hello world"
int(11)
string(4) "abab"
string(3) "bab"
"offset" in serialized data should be of type int, but have string
