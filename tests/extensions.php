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
 * Runs the test suites that come with the extensions. Usage:
 *   extensions.php <run-tests.php> <directory with one folder per extension>
 * Tests listed in known-failures.txt may fail; any other failure is an error. run-tests.php repeats a failed test once if
 * it depends on time or the network. If it then passes, that is shown as a warning and is not an error.
 */

declare(strict_types=1);

const SUITES = ["chunkutils2", "crypto", "encoding", "igbinary", "leveldb", "libdeflate", "nethernet", "parallel", "yaml"];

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

/** Prints a failure, and also shows it on the summary page when running in GitHub Actions. */
function report(string $title, string $details) : void{
	echo "FAILED $title\n$details\n";
	if(getenv("GITHUB_ACTIONS") !== false){
		$details = $details === "" ? "No details" : substr($details, -1500);
		echo "::error title=$title::", str_replace(["%", "\r", "\n"], ["%25", "", "%0A"], $details), "\n";
	}
}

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
	if(!extension_loaded($suite)){
		echo "$suite is not part of this binary\n"; // check.php decides which ones are required
		continue;
	}
	$failures = "$directory/$suite.failed";
	touch($failures);
	$log = "$directory/$suite.log";
	// each suite gets its own runner copy, since the runner keeps temporary files next to itself
	mkdir("$directory/$suite");
	copy($runner, "$directory/$suite/run-tests.php");
	// parallel's own tests already count on that object
	copy_suite("$sources/$suite/tests", "$directory/$suite/tests", $suite === "parallel" ? 0 : $shift);
	// -j1: the suites already run side by side. By default each would also start several workers of its own, and on a
	// busy machine some fail to connect in time, which stops the whole suite.
	$command = [
		PHP_BINARY, "-n", "$directory/$suite/run-tests.php", "-q", "-j1", "-p", PHP_BINARY, "-c", "$directory/php.ini",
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
	preg_match_all('/([^\\\\\/\[\]]+\.phpt)\] \(warn: Test passed on retry attempt\)/', $output, $m);
	$retried = array_flip($m[1]);
	$new = $old = $repeated = [];
	foreach(file("$directory/$suite.failed", FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES) as $test){
		$name = "$suite/" . basename($test);
		if(isset($known[$name])){
			$old[] = $name;
		}elseif(isset($retried[basename($test)])){
			$repeated[] = $name;
		}else{
			$new[$name] = $test;
		}
	}
	printf("%-12s %3d passed, %d skipped, %d known failures, %d new failures\n", $suite, $passed, $skipped, count($old), count($new));
	foreach($repeated as $name){
		echo "$name failed once and passed when repeated\n";
		if(getenv("GITHUB_ACTIONS") !== false){
			echo "::warning title=$name::Failed once and passed when repeated\n";
		}
	}
	foreach($new as $name => $test){
		$diff = preg_replace('/\.phpt$/', ".diff", $test);
		report($name, is_file($diff) ? file_get_contents($diff) : "");
	}
	if($passed === 0){
		report("$suite did not run", substr($output, -2000));
		$unexpected++;
	}
	$unexpected += count($new);
}
remove($directory);
exit($unexpected === 0 ? 0 : 1);
