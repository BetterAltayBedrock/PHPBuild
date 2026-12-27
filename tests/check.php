<?php

/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/* Checks that the binary has everything BetterAltay needs, and that threads and the configured JIT mode work. */

declare(strict_types=1);

const REQUIRED = [
	"bcmath", "chunkutils2", "crypto", "ctype", "curl", "encoding", "fileinfo", "gd", "gmp", "hash", "igbinary", "json",
	"leveldb", "libdeflate", "mbstring", "mysqli", "openssl", "parallel", "pdo_mysql", "pdo_sqlite", "phar", "sockets",
	"sodium", "sqlite3", "yaml", "zip", "zlib"
];

$required = REQUIRED;
if(PHP_OS_FAMILY !== "Darwin"){
	$required[] = "nethernet"; // its library has no macOS version yet
}

$errors = [];
foreach($required as $extension){
	if(!extension_loaded($extension)){
		$errors[] = "missing extension: $extension";
	}
}
if(!PHP_ZTS){
	$errors[] = "PHP was built without thread safety";
}
if($errors === [] && (new \parallel\Runtime())->run(static fn() : int => 41 + 1)->value() !== 42){
	$errors[] = "threads do not work";
}

$mode = ini_get("opcache.jit");
$status = opcache_get_status(false);
$jit = $status !== false && $status["jit"]["on"];
if($status === false){
	$errors[] = "OPcache is not running";
}elseif($jit !== ($mode !== "disable" && $mode !== "off")){
	$errors[] = "opcache.jit is \"$mode\" but the JIT is " . ($jit ? "on" : "off");
}

echo "PHP ", PHP_VERSION, " ", PHP_OS_FAMILY, " ", php_uname("m"), ", JIT: ", $mode, ", ", OPENSSL_VERSION_TEXT, "\n";
foreach($errors as $error){
	echo "ERROR: $error\n";
}
exit($errors === [] ? 0 : 1);
