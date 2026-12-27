--TEST--
leveldb - write batch without a constructor call
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-batch-not-constructed.test-db';

$db = new LevelDB($leveldb_path);
$batch = unserialize("O:17:\"LevelDBWriteBatch\":0:{}");
$calls = array(
	function() use ($batch) { $batch->put("key", "value"); },
	function() use ($batch) { $batch->delete("key"); },
	function() use ($batch) { $batch->clear(); },
	function() use ($batch, $db) { $db->write($batch); },
);
foreach($calls as $call) {
	try {
		$call();
		echo "accepted\n";
	} catch(LevelDBException $e) {
		echo $e->getMessage() . "\n";
	}
}
unset($calls, $call, $db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-batch-not-constructed.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
Write batch is not initialized
Write batch is not initialized
Write batch is not initialized
Write batch is not initialized
==DONE==
