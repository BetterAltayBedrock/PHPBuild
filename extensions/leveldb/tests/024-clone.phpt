--TEST--
leveldb - objects can not be cloned
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-clone.test-db';

$db = new LevelDB($leveldb_path);
foreach(array($db, $db->getIterator(), $db->getSnapshot(), new LevelDBWriteBatch()) as $object) {
	try {
		$clone = clone $object;
		echo "cloned\n";
	} catch(Error $e) {
		echo $e->getMessage() . "\n";
	}
}
unset($object, $db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-clone.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
Trying to clone an uncloneable object of class LevelDB
Trying to clone an uncloneable object of class LevelDBIterator
Trying to clone an uncloneable object of class LevelDBSnapshot
Trying to clone an uncloneable object of class LevelDBWriteBatch
==DONE==
