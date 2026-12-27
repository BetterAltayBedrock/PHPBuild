<?php

/*
 * Runs the test suites that come with the extensions. Usage:
 *   extensions.php <run-tests.php> <directory with one folder per extension>
 * Tests listed in known-failures.txt may fail; any other failure is an error.
 */

declare(strict_types=1);

const SUITES = ["chunkutils2", "crypto", "encoding", "igbinary", "leveldb", "libdeflate", "webrtc", "yaml"];

[, $runner, $sources] = $argv;
$known = [];
foreach(file(__DIR__ . "/known-failures.txt", FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES) as $line){
	if($line[0] !== "#"){
		$known[strtok($line, " ")] = true;
	}
}

// Same extensions as the real php.ini, but without OPcache, because some suites look at reference counts.
$lines = ["opcache.enable_cli=0"];
if(PHP_OS_FAMILY === "Windows"){
	$lines[] = 'extension_dir="' . dirname(PHP_BINARY) . '\ext"';
	array_push($lines, ...preg_grep('/^extension=/', file(php_ini_loaded_file(), FILE_IGNORE_NEW_LINES)));
}
$directory = sys_get_temp_dir() . "/phpbuild-suites-" . getmypid();
mkdir($directory);
file_put_contents("$directory/php.ini", implode("\n", $lines) . "\n");

function remove(string $path) : void{
	if(is_dir($path) && !is_link($path)){
		foreach(new \FilesystemIterator($path) as $file){
			remove($file->getPathname());
		}
		@rmdir($path);
	}else{
		@unlink($path);
	}
}

/**
 * Copies a suite, adjusting the object numbers it expects: parallel keeps object #1 for itself in every process, so
 * the first object a test creates is not #1 as its author assumed.
 */
function copy_suite(string $from, string $to, int $shift) : void{
	mkdir($to);
	foreach(new \FilesystemIterator($from) as $file){
		$target = $to . "/" . $file->getFilename();
		if($file->isDir()){
			copy_suite($file->getPathname(), $target, $shift);
			continue;
		}
		$contents = file_get_contents($file->getPathname());
		if($file->getExtension() === "phpt" && preg_match('/^--EXPECT(F|REGEX)?--\r?$/m', $contents, $m, PREG_OFFSET_CAPTURE) === 1){
			$start = $m[0][1];
			$contents = substr($contents, 0, $start) . preg_replace_callback(
				'/(?<=\)#)\d+(?= \\\\?\()/',
				static fn(array $id) : string => (string) ((int) $id[0] + $shift),
				substr($contents, $start)
			);
		}
		file_put_contents($target, $contents);
	}
}

$shift = (int) shell_exec(escapeshellarg(PHP_BINARY) . " -c " . escapeshellarg("$directory/php.ini") . " -r " . escapeshellarg("echo spl_object_id(new stdClass) - 1;"));

$processes = [];
foreach(SUITES as $suite){
	$failures = "$directory/$suite.failed";
	touch($failures);
	$log = "$directory/$suite.log";
	// each suite gets its own runner copy, since the runner keeps temporary files next to itself
	mkdir("$directory/$suite");
	copy($runner, "$directory/$suite/run-tests.php");
	copy_suite("$sources/$suite/tests", "$directory/$suite/tests", $shift);
	$command = [
		PHP_BINARY, "-n", "$directory/$suite/run-tests.php", "-q", "-p", PHP_BINARY, "-c", "$directory/php.ini",
		"-w", $failures, "$directory/$suite/tests"
	];
	$processes[$suite] = proc_open($command, [1 => ["file", $log, "w"], 2 => ["file", $log, "a"]], $pipes, "$directory/$suite",
		["NO_INTERACTION" => "1", "TEST_PHP_EXECUTABLE" => PHP_BINARY] + getenv());
}

$unexpected = 0;
foreach($processes as $suite => $process){
	proc_close($process);
	$output = file_get_contents("$directory/$suite.log");
	$passed = preg_match('/^Tests passed\s*:\s*(\d+)/m', $output, $m) === 1 ? (int) $m[1] : 0;
	$skipped = preg_match('/^Tests skipped\s*:\s*(\d+)/m', $output, $m) === 1 ? (int) $m[1] : 0;
	$new = $old = [];
	foreach(file("$directory/$suite.failed", FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES) as $test){
		$name = "$suite/" . basename($test);
		if(isset($known[$name])){
			$old[] = $name;
		}else{
			$new[$name] = $test;
		}
	}
	printf("%-12s %3d passed, %d skipped, %d known failures, %d new failures\n", $suite, $passed, $skipped, count($old), count($new));
	foreach($new as $name => $test){
		$diff = preg_replace('/\.phpt$/', ".diff", $test);
		$details = is_file($diff) ? file_get_contents($diff) : "";
		echo "FAILED $name\n$details\n";
		if(getenv("GITHUB_ACTIONS") !== false){
			echo "::error title=$name::", str_replace(["%", "\r", "\n"], ["%25", "", "%0A"], substr($details, 0, 1500)), "\n";
		}
	}
	if($passed === 0){
		echo "$suite did not run:\n", substr($output, -2000), "\n";
		$unexpected++;
	}
	$unexpected += count($new);
}
remove($directory);
exit($unexpected === 0 ? 0 : 1);
