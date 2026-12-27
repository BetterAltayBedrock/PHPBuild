--TEST--
leveldb - objects can not be constructed twice
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-construct-twice.test-db';

$db = new LevelDB($leveldb_path);
$db->put("key", "value");
$batch = new LevelDBWriteBatch();
$batch->put("key2", "value2");
$destroyed = $db->getIterator();
$destroyed->destroy();
$objects = array(
	array($db, $leveldb_path . "/missing/directory"),
	array($db->getIterator(), $db),
	array($destroyed, $db),
	array($db->getSnapshot(), $db),
);
foreach($objects as list($object, $argument)) {
	try {
		$object->__construct($argument);
		echo "constructed again\n";
	} catch(Throwable $e) {
		echo get_class($object) . ": " . $e->getMessage() . "\n";
	}
}
try {
	$batch->__construct();
	echo "constructed again\n";
} catch(Error $e) {
	echo get_class($batch) . ": " . $e->getMessage() . "\n";
}

$db->write($batch);
var_dump($db->get("key"), $db->get("key2"));

unset($objects, $object, $argument, $destroyed, $db);
// nothing keeps the db open
$db = new LevelDB($leveldb_path, array("comparator" => null));
unset($db);

// a constructor that failed can be called again
$db = (new ReflectionClass("LevelDB"))->newInstanceWithoutConstructor();
foreach(array($leveldb_path . "/missing/directory", $leveldb_path) as $path) {
	try {
		$db->__construct($path);
		var_dump($db->get("key"));
	} catch(LevelDBException $e) {
		echo "not opened\n";
	}
}
unset($db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-construct-twice.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
LevelDB: Object is already constructed
LevelDBIterator: Object is already constructed
LevelDBIterator: Object is already constructed
LevelDBSnapshot: Object is already constructed
LevelDBWriteBatch: Object is already constructed
string(5) "value"
string(6) "value2"
not opened
string(5) "value"
==DONE==
