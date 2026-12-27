--TEST--
Test that ByteBufferWriter can't be unserialized with an offset outside of its buffer
--FILE--
<?php

use pmmp\encoding\ByteBufferWriter;

$buffer = new ByteBufferWriter("hello world");

foreach([0, 6, 11] as $offset){
	$buffer->setOffset($offset);
	$buffer2 = unserialize(serialize($buffer));
	var_dump($buffer2->getOffset());
	$buffer2->writeByteArray("X");
	var_dump($buffer2->getData());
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

try{
	$buffer->__unserialize(["buffer" => "abc", "offset" => "1"]);
}catch(\Exception $e){
	echo $e->getMessage() . PHP_EOL;
}

?>
--EXPECT--
int(0)
string(11) "Xello world"
int(6)
string(11) "hello Xorld"
int(11)
string(12) "hello worldX"
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
Offset must not be less than zero or greater than the buffer size
string(11) "hello world"
int(11)
"offset" in serialized data should be of type int, but have string
