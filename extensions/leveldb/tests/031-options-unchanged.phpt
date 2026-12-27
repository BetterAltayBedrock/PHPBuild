--TEST--
leveldb - the given options are not changed
--SKIPIF--
<?php include 'skipif.inc'; ?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-options-unchanged.test-db';

// a literal without variables, which is shared by every use of it
function open_options() {
	return array(
		"write_buffer_size" => "65536",
		"max_open_files" => "100",
		"block_size" => 4096.0,
		"block_cache_size" => "1048576",
		"block_restart_interval" => "16",
		"compression" => "0",
	);
}
$read_options = array("verify_check_sum" => "1", "fill_cache" => "0", "snapshot" => null);
$write_options = array("sync" => "0");

$db = new LevelDB($leveldb_path, open_options(), $read_options, $write_options);
$db->put("key", "value", $write_options);
var_dump($db->get("key", $read_options));
$db->delete("key", $write_options);
$it = $db->getIterator($read_options);
unset($it, $db);
LevelDB::repair($leveldb_path, open_options());
LevelDB::destroy($leveldb_path, open_options());

var_dump(open_options(), $read_options, $write_options);
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-options-unchanged.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
string(5) "value"
array(6) {
  ["write_buffer_size"]=>
  string(5) "65536"
  ["max_open_files"]=>
  string(3) "100"
  ["block_size"]=>
  float(4096)
  ["block_cache_size"]=>
  string(7) "1048576"
  ["block_restart_interval"]=>
  string(2) "16"
  ["compression"]=>
  string(1) "0"
}
array(3) {
  ["verify_check_sum"]=>
  string(1) "1"
  ["fill_cache"]=>
  string(1) "0"
  ["snapshot"]=>
  NULL
}
array(1) {
  ["sync"]=>
  string(1) "0"
}
==DONE==
