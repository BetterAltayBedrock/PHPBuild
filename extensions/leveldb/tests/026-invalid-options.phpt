--TEST--
leveldb - options that are not an array
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-invalid-options.test-db';

$db = new LevelDB($leveldb_path);
$calls = array(
	function($options) use ($db) { return $db->get("key", $options); },
	function($options) use ($db) { return $db->put("key", "value", $options); },
	function($options) use ($db) { return $db->delete("key", $options); },
	function($options) use ($db) { return $db->write(new LevelDBWriteBatch(), $options); },
	function($options) use ($db) { return get_class(new LevelDBIterator($db, $options)); },
	function($options) use ($leveldb_path) { return LevelDB::repair($leveldb_path . "-other", $options); },
	function($options) use ($leveldb_path) { return LevelDB::destroy($leveldb_path . "-other", $options); },
);
foreach($calls as $call) {
	foreach(array(5, "text", null) as $options) {
		try {
			var_dump($call($options));
		} catch(TypeError $e) {
			echo $e->getMessage() . "\n";
		}
	}
}
unset($calls, $call, $db);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-invalid-options.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECTF--
LevelDB::get(): Argument #2%sint given
LevelDB::get(): Argument #2%sstring given
bool(false)
LevelDB::put(): Argument #3%sint given
LevelDB::put(): Argument #3%sstring given
bool(true)
LevelDB::delete(): Argument #2%sint given
LevelDB::delete(): Argument #2%sstring given
bool(true)
LevelDB::write(): Argument #2%sint given
LevelDB::write(): Argument #2%sstring given
bool(true)
LevelDBIterator::__construct(): Argument #2%sint given
LevelDBIterator::__construct(): Argument #2%sstring given
string(15) "LevelDBIterator"
LevelDB::repair(): Argument #2%sint given
LevelDB::repair(): Argument #2%sstring given
bool(true)
LevelDB::destroy(): Argument #2%sint given
LevelDB::destroy(): Argument #2%sstring given
bool(true)
==DONE==
