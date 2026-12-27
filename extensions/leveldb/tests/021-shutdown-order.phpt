--TEST--
leveldb - iterators and snapshots freed after their db on shutdown
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-shutdown-order.test-db';

// objects are freed on shutdown from the highest number to the lowest, so the db goes first here
$first = new stdClass;
$second = new stdClass;
$db = new LevelDB($leveldb_path);
for($i = 0; $i < 1000; ++$i) {
	$db->put("key$i", str_repeat("v", 100));
}
unset($first, $second);

$it = $db->getIterator();
$snapshot = $db->getSnapshot();
var_dump(spl_object_id($it) < spl_object_id($db), spl_object_id($snapshot) < spl_object_id($db));
$it->next();

// arrays are not destroyed before the objects are
$cycle = array($db, $it, $snapshot);
$cycle[] = &$cycle;
unset($db, $it, $snapshot, $cycle);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-shutdown-order.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
bool(true)
bool(true)
==DONE==
