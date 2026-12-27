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

/*
 * Runs the same deterministic work in several threads at once, reopening them now and then, and compares every result
 * with one computed without JIT. Usage: threads.php [seconds] [threads]
 */

declare(strict_types=1);

use parallel\Runtime;

const SEEDS = 16;
const JOBS_PER_THREAD = 40;

$work = static function(int $seed) : string{
	$hash = hash_init("sha256");

	// integers, arrays and strings, in the style of chunk and light code
	$blocks = "";
	$state = $seed * 7919 + 1;
	for($i = 0; $i < 16384; $i++){
		$state = ($state * 1103515245 + 12345) & 0x7fffffff;
		$blocks .= chr([0, 1, 1, 3, 16][$state % 5]);
	}
	$light = array_fill(0, 256, 15);
	for($y = 63; $y >= 0; $y--){
		for($xz = 0; $xz < 256; $xz++){
			$light[$xz] = max(0, $light[$xz] - (ord($blocks[$y << 8 | $xz]) === 0 ? 0 : 1));
		}
		hash_update($hash, implode(",", $light));
	}

	// floating point, in the style of terrain noise
	$sum = 0.0;
	for($x = 0; $x < 48; $x++){
		for($z = 0; $z < 48; $z++){
			$a = sin(($x + $seed) * 0.13) * cos($z * 0.07);
			$b = $a - floor($a);
			$sum += $b * $b * (3.0 - 2.0 * $b);
		}
		hash_update($hash, sprintf("%.9e", $sum));
	}

	// extensions
	$compressed = libdeflate_deflate_compress($blocks, 6);
	hash_update($hash, gzinflate($compressed));
	hash_update($hash, igbinary_unserialize(igbinary_serialize(["blocks" => $blocks]))["blocks"]);
	hash_update($hash, json_encode(yaml_parse(yaml_emit(["seed" => $seed, "list" => [1, 2.5, true, null, "x"]]))));
	$cipher = new \Crypto\Cipher("AES-256-CTR");
	$cipher->encryptInit(str_repeat("k", 32), str_repeat("i", 16));
	hash_update($hash, $cipher->encryptUpdate($blocks));
	$palette = new \pocketmine\world\format\PalettedBlockArray($seed);
	for($i = 0; $i < 4096; $i++){
		$palette->set($i & 15, ($i >> 4) & 15, $i >> 8, ($i * $seed) % 97);
	}
	hash_update($hash, $palette->getWordArray() . implode(",", $palette->getPalette()));
	$directory = sys_get_temp_dir() . "/phpbuild-" . getmypid() . "-" . bin2hex(random_bytes(6));
	$db = new \LevelDB($directory, ["compression" => LEVELDB_ZLIB_RAW_COMPRESSION]);
	$db->put("blocks", $blocks);
	hash_update($hash, $db->get("blocks"));
	unset($db); // closes it
	\LevelDB::destroy($directory);
	@rmdir($directory);

	return hash_final($hash);
};

if(($argv[1] ?? "") === "--reference"){
	$results = [];
	for($seed = 1; $seed <= SEEDS; $seed++){
		$results[$seed] = $work($seed);
	}
	echo json_encode($results);
	exit(0);
}

$seconds = (int) ($argv[1] ?? 20);
$threads = (int) ($argv[2] ?? 4);

$process = proc_open([PHP_BINARY, "-d", "opcache.jit=disable", "-d", "opcache.cache_id=reference", __FILE__, "--reference"], [1 => ["pipe", "w"]], $pipes);
$expected = json_decode(stream_get_contents($pipes[1]), true);
if(proc_close($process) !== 0 || !is_array($expected)){
	fwrite(STDERR, "Could not compute the reference\n");
	exit(1);
}

$runtimes = $futures = $jobs = [];
$done = $reopened = $wrong = $next = 0;
$end = microtime(true) + $seconds;
do{
	$running = microtime(true) < $end;
	for($i = 0; $i < $threads; $i++){
		if(isset($futures[$i])){
			[$future, $seed] = $futures[$i];
			if(!$future->done()){
				continue;
			}
			$wrong += $future->value() === $expected[$seed] ? 0 : 1;
			$done++;
			unset($futures[$i]);
			if(++$jobs[$i] >= JOBS_PER_THREAD){
				$runtimes[$i]->close();
				unset($runtimes[$i]);
				$reopened++;
			}
		}
		if($running){
			if(!isset($runtimes[$i])){
				$runtimes[$i] = new Runtime();
				$jobs[$i] = 0;
			}
			$seed = $next++ % SEEDS + 1;
			$futures[$i] = [$runtimes[$i]->run($work, [$seed]), $seed];
		}
	}
	// the main thread works too, as the server's does
	$seed = $done % SEEDS + 1;
	$wrong += $work($seed) === $expected[$seed] ? 0 : 1;
}while($running || $futures !== []);
foreach($runtimes as $runtime){
	$runtime->close();
}

echo "$done jobs in $threads threads, $reopened threads reopened, $wrong wrong results, JIT: ", ini_get("opcache.jit"), "\n";
exit($wrong === 0 && $done > 0 ? 0 : 1);
