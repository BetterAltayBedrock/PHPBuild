--TEST--
leveldb - destroyed iterators and released snapshots do not keep the db open
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-destroy-releases-db.test-db';

$db = new LevelDB($leveldb_path);
$db->put("key", "value");
$it = $db->getIterator();
$it->destroy();
unset($it, $db);

$db = new LevelDB($leveldb_path);
$snapshot = $db->getSnapshot();
$snapshot->release();
unset($snapshot, $db);

$db = new LevelDB($leveldb_path);
var_dump($db->get("key"));

// the iterator is the last one that uses the db
$it = $db->getIterator();
unset($db);
var_dump($it->current());
unset($it);
$db = new LevelDB($leveldb_path);
var_dump($db->get("key"));
unset($db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-destroy-releases-db.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
string(5) "value"
string(5) "value"
string(5) "value"
==DONE==
