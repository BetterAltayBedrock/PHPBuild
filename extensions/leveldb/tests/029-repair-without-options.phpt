--TEST--
leveldb - repair without options
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-repair.test-db';

$db = new LevelDB($leveldb_path);
$db->put("key", "value");
unset($db);

var_dump(LevelDB::repair($leveldb_path));
$db = new LevelDB($leveldb_path);
var_dump($db->get("key"));
unset($db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-repair.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
bool(true)
string(5) "value"
==DONE==
