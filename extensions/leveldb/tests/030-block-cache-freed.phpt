--TEST--
leveldb - the block cache is freed when the db is closed
--SKIPIF--
<?php
include 'skipif.inc';
if(!in_array(PHP_OS_FAMILY, array("Windows", "Linux"))) die("skip no way to read the memory of the process");
?>
--FILE--
<?php

$leveldb_path = dirname(__FILE__) . '/leveldb-block-cache.test-db';
$options = array("block_cache_size" => 16 << 20, "compression" => LEVELDB_ZLIB_RAW_COMPRESSION);

function process_memory_mib() {
	if(PHP_OS_FAMILY === "Windows") {
		$columns = str_getcsv(shell_exec('tasklist /FI "PID eq ' . getmypid() . '" /FO CSV /NH'), ",", '"', "");
		return (int) preg_replace('/\D/', '', $columns[4]) / 1024;
	}
	preg_match('/^VmRSS:\s*(\d+)/m', file_get_contents("/proc/self/status"), $match);
	return $match[1] / 1024;
}

$db = new LevelDB($leveldb_path, $options);
// compressible, because blocks that are stored as they are do not go through the cache
for($i = 0; $i < 1000; ++$i) {
	$db->put("key$i", bin2hex(random_bytes(3000)));
}
unset($db);

function read_all($path, $options) {
	$db = new LevelDB($path, $options);
	$size = 0;
	foreach($db->getIterator() as $value) {
		$size += strlen($value);
	}
	return $size;
}
var_dump(read_all($leveldb_path, $options));

// each open fills its cache with the 6 MB of the db
$before = process_memory_mib();
for($i = 0; $i < 30; ++$i) {
	read_all($leveldb_path, $options);
}
$grown = process_memory_mib() - $before;
var_dump($before > 1, $grown < 60 ? "stable" : "grew by $grown MiB");

// the cache of a db that can not be opened, and the ones of the static methods
foreach(array(array(), array("comparator" => "not_a_function")) as $extra) {
	try {
		new LevelDB($leveldb_path . "/missing/directory", $options + $extra);
	} catch(LevelDBException $e) {
		echo "not opened\n";
	}
	try {
		var_dump(LevelDB::repair($leveldb_path, $options + $extra));
	} catch(LevelDBException $e) {
		echo "not repaired\n";
	}
}
var_dump(LevelDB::destroy($leveldb_path, $options));
?>
==DONE==
--CLEAN--
<?php
$leveldb_path = dirname(__FILE__) . '/leveldb-block-cache.test-db';
LevelDB::destroy($leveldb_path);
?>
--EXPECT--
int(6000000)
bool(true)
string(6) "stable"
not opened
bool(true)
not opened
not repaired
bool(true)
==DONE==
