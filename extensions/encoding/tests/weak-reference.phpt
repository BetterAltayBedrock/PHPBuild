--TEST--
Test that weak references to ByteBufferReader and ByteBufferWriter are cleared when the object is destroyed
--FILE--
<?php

use pmmp\encoding\ByteBufferReader;
use pmmp\encoding\ByteBufferWriter;

foreach([ByteBufferReader::class, ByteBufferWriter::class] as $class){
	$buffer = new $class("abc");
	$reference = WeakReference::create($buffer);
	$map = new WeakMap();
	$map[$buffer] = 1;
	unset($buffer);
	var_dump($reference->get(), count($map));
}

?>
--EXPECT--
NULL
int(0)
NULL
int(0)
