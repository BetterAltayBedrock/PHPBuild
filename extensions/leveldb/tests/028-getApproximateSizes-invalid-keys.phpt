--TEST--
leveldb - getApproximateSizes with keys that are not strings
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-sizes-invalid-keys.test-db';

$db = new LevelDB($leveldb_path);
foreach(array(array(array(1), array("b")), array(array("a"), array(null))) as list($start, $limit)) {
	try {
		var_dump($db->getApproximateSizes($start, $limit));
	} catch(TypeError $e) {
		echo $e->getMessage() . "\n";
	}
}
$key = "a";
var_dump($db->getApproximateSizes(array(&$key), array("b")));
unset($db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-sizes-invalid-keys.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
Range keys must be of type string, int given
Range keys must be of type string, null given
array(1) {
  [0]=>
  int(0)
}
==DONE==
