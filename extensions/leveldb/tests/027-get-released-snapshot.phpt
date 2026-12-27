--TEST--
leveldb - get with a released snapshot
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-get-released-snapshot.test-db';

$db = new LevelDB($leveldb_path);
$db->put("key", "value");
$snapshot = $db->getSnapshot();
$snapshot->release();
foreach(array($snapshot, "text") as $value) {
	try {
		var_dump($db->get("key", array("snapshot" => $value)));
	} catch(LevelDBException $e) {
		echo $e->getMessage() . "\n";
	}
}
unset($db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-get-released-snapshot.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
Invalid snapshot parameter, it has been released
Invalid snapshot parameter, it must be an instance of LevelDBSnapshot
==DONE==
