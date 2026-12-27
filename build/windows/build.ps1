# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

<#
.SYNOPSIS
Builds the Windows x64 PHP binary for BetterAltay.

.DESCRIPTION
Takes the official PHP build from sources.lock and compiles the extensions the server needs against it.
Requires Git and Visual Studio 2026 (or its Build Tools) with the C++ workload.

.PARAMETER Out
Where php.exe is placed. Must not exist.

.PARAMETER Work
Directory for downloads, sources and logs. Must not exist. It can be deleted afterwards.
#>
param([string]$Out = "$PSScriptRoot\..\..\out\bin\php", [string]$Work = "$PSScriptRoot\..\..\work")

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
$Root = [IO.Path]::GetFullPath("$PSScriptRoot\..\..")
$Out = [IO.Path]::GetFullPath($Out)
$Work = [IO.Path]::GetFullPath($Work)
$tar = "$env:SystemRoot\System32\tar.exe"

foreach ($d in $Out, $Work) { if (Test-Path $d) { throw "$d already exists. Move it or choose another directory." } }
if ("$Out$Work" -match " ") { throw "Paths must not contain spaces." }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -products * -version "[18,19)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
if (!$vs) { throw "Visual Studio 2026 with the C++ workload was not found." }

"downloads", "src", "deps", "log", "devel", "tmp" | ForEach-Object { New-Item -ItemType Directory -Force "$Work\$_" | Out-Null }

$lock = @{}
Get-Content "$Root\sources.lock" | Where-Object { $_ -and $_ -notmatch "^#" } | ForEach-Object {
    $f = $_ -split "\s+"
    if ($f[1] -ne "unix") { $lock[$f[0]] = [pscustomobject]@{ name = $f[0]; kind = $f[2]; hash = $f[4]; url = $f[5]; file = "$Work\downloads\$($f[0]).zip" } }
}

# Runs several processes at once and fails if any of them does.
function Invoke-Parallel($jobs) {
    $running = foreach ($j in $jobs) {
        $p = Start-Process -FilePath $j.exe -ArgumentList $j.args -NoNewWindow -PassThru -RedirectStandardOutput "$Work\log\$($j.name).log" -RedirectStandardError "$Work\log\$($j.name).err"
        $null = $p.Handle # keeps ExitCode available after the process ends
        [pscustomobject]@{ name = $j.name; process = $p }
    }
    $failed = @()
    foreach ($r in $running) {
        $r.process.WaitForExit()
        Write-Host ("  {0,-24} {1}" -f $r.name, $(if ($r.process.ExitCode) { "FAILED ($($r.process.ExitCode))" } else { "ok" }))
        if ($r.process.ExitCode) { $failed += $r.name }
    }
    foreach ($n in $failed) {
        $tail = Get-Content "$Work\log\$n.log", "$Work\log\$n.err" | Where-Object { $_ -match "error|fatal|not found|required" } | Select-Object -Last 15
        Write-Host "---- $n"; $tail | Write-Host
        if ($env:GITHUB_ACTIONS) { Write-Host "::error title=$n failed::$($tail -join '%0A')" }
    }
    if ($failed) { throw "Failed: $($failed -join ', '). See $Work\log" }
}

Write-Host "Downloading"
$archives = @($lock.Values | Where-Object kind -eq "archive")
Invoke-Parallel ($archives | ForEach-Object { @{ name = "get-$($_.name)"; exe = "$env:SystemRoot\System32\curl.exe"; args = "-fsSL --retry 3 -o `"$($_.file)`" `"$($_.url)`"" } })
$unpackTo = @{ "php-windows" = $Out; "php-devel" = "$Work\tmp"; "pthreads-windows" = "$Work\tmp\pthreads"; "openssl-windows" = "$Work\deps"; "zlib-windows" = "$Work\deps"; "cmake" = "$Work\tmp\cmake"; "mbedtls" = "$Work\src" }
foreach ($a in $archives) {
    if ((Get-FileHash $a.file -Algorithm SHA256).Hash -ne $a.hash) { throw "SHA-256 mismatch: $($a.name)" }
    New-Item -ItemType Directory -Force $unpackTo[$a.name] | Out-Null
    & $tar -xf $a.file -C $unpackTo[$a.name]
    if ($LASTEXITCODE) { throw "Could not extract $($a.name)" }
}
Copy-Item -Recurse "$Work\tmp\php-*-devel-*\*" "$Work\devel"
Rename-Item (Get-Item "$Work\src\mbedtls-*").FullName "mbedtls"
Copy-Item -Recurse -Force "$Work\tmp\pthreads\include", "$Work\tmp\pthreads\lib", "$Work\tmp\pthreads\bin" $Work\deps
$cmake = (Get-Item "$Work\tmp\cmake\cmake-*\bin\cmake.exe").FullName

Write-Host "Fetching sources"
Invoke-Parallel ($lock.Values | Where-Object kind -eq "git" | ForEach-Object {
        $d = "$Work\src\$($_.name)"
        @{ name = "git-$($_.name)"; exe = "cmd.exe"; args = "/c git init -q $d && cd /d $d && git config core.autocrlf false && git fetch -q --depth 1 $($_.url) $($_.hash) && git checkout -q FETCH_HEAD && git submodule update -q --init --recursive --depth 1" }
    })
Get-ChildItem "$Root\patches\*.patch" | ForEach-Object {
    git -C "$Work\src\$($_.BaseName)" apply $_.FullName
    if ($LASTEXITCODE) { throw "Could not apply $($_.Name)" }
}
Get-ChildItem "$Root\extensions" -Directory | ForEach-Object { Copy-Item -Recurse $_.FullName "$Work\src\$($_.Name)" }

Write-Host "Building libraries"
$deps = "$Work\deps"
Move-Item "$Work\src\nethernet\lib" "$Work\src\nethernet-lib"
$libs = [ordered]@{
    "lib-yaml"        = "-DBUILD_SHARED_LIBS=ON -DBUILD_TESTING=OFF"
    "lib-leveldb"     = "-DBUILD_SHARED_LIBS=ON -DLEVELDB_BUILD_BENCHMARKS=OFF -DLEVELDB_BUILD_TESTS=OFF -DZLIB_LIBRARY=$deps\lib\zlib_a.lib -DZLIB_INCLUDE_DIR=$deps\include"
    "lib-deflate"     = "-DLIBDEFLATE_BUILD_GZIP=OFF -DLIBDEFLATE_BUILD_SHARED_LIB=ON -DLIBDEFLATE_BUILD_STATIC_LIB=OFF"
    "nethernet-lib"   = "-DNETHERNET_MBEDTLS_SOURCE_DIR=$Work\src\mbedtls"
}
# RelWithDebInfo links incrementally unless told otherwise, which leaves unused code and jump tables in the DLLs.
$link = "-DCMAKE_SHARED_LINKER_FLAGS_RELWITHDEBINFO=`"/DEBUG /INCREMENTAL:NO /OPT:REF /OPT:ICF`""
Invoke-Parallel ($libs.Keys | ForEach-Object {
        $b = "$Work\build\$_"
        @{ name = $_; exe = "cmd.exe"; args = "/c $cmake -S $Work\src\$_ -B $b -G `"Visual Studio 18 2026`" -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_PREFIX_PATH=$deps -DCMAKE_INSTALL_PREFIX=$deps $link $($libs[$_]) && $cmake --build $b --config RelWithDebInfo -j 4 && $cmake --install $b --config RelWithDebInfo" }
    })

Write-Host "Building extensions"
$exts = [ordered]@{
    chunkutils2 = '"--enable-chunkutils2=shared"'
    encoding    = '"--enable-encoding=shared"'
    igbinary    = '"--enable-igbinary=shared"'
    leveldb     = '"--with-leveldb=shared"'
    yaml        = '"--with-yaml=shared"'
    libdeflate  = '"--with-libdeflate=shared"'
    crypto      = '"--with-crypto=shared"'
    parallel    = '"--with-parallel=shared"'
    nethernet   = "`"--with-nethernet=shared,$deps`""
}
Invoke-Parallel ($exts.Keys | ForEach-Object { @{ name = "ext-$_"; exe = "cmd.exe"; args = "/c $PSScriptRoot\build-ext.cmd `"$vs\VC\Auxiliary\Build\vcvars64.bat`" $Work $_ $Out $($exts[$_])" } })

Write-Host "Installing"
foreach ($e in $exts.Keys) { Copy-Item "$Work\src\$e\x64\Release_TS\php_$e.dll" "$Out\ext\" }
"deflate", "leveldb", "pthreadVC3", "yaml" | ForEach-Object { Copy-Item "$deps\bin\$_.dll" $Out }
[IO.File]::WriteAllText("$Out\php.ini", [IO.File]::ReadAllText("$Root\config\php.ini") + [IO.File]::ReadAllText("$Root\config\windows.ini"))

New-Item -ItemType Directory "$Out\licenses" | Out-Null
Copy-Item "$Work\src\nethernet\NOTICE" "$Out\licenses\nethernet-NOTICE.txt"
foreach ($n in @($exts.Keys) + @($libs.Keys) + "mbedtls") {
    Get-ChildItem "$Work\src\$n" -File | Where-Object Name -match "^(LICEN[SC]E|COPYING)" | Select-Object -First 1 | ForEach-Object { Copy-Item $_.FullName "$Out\licenses\$n.txt" }
}
Copy-Item "$Work\tmp\pthreads\LICENSE" "$Out\licenses\pthreads.txt"

& "$Out\php.exe" "$Root\tests\check.php"
if ($LASTEXITCODE) { throw "The finished binary failed its check." }
