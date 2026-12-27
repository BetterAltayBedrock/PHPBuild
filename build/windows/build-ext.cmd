@echo off
rem PHPBuild - PHP binaries and extensions for BetterAltay
rem https://github.com/BetterAltayBedrock/PHPBuild
rem
rem Developed and maintained by the BetterAltay contributors.
rem
rem SPDX-License-Identifier: Apache-2.0
rem See the LICENSE file for the full license text.

rem build-ext.cmd <vcvars64.bat> <work> <ext> <prefix> <configure args...>
setlocal
set "WORK=%~2"
set "EXT=%~3"
set "PREFIX=%~4"
call "%~1" >nul || exit /b 10
set "PATH=%WORK%\src\php-sdk\msys2\usr\bin;%WORK%\src\php-sdk\bin;%PATH%"
cd /d "%WORK%\src\%EXT%" || exit /b 11
rem configure writes into the devel pack, so each extension uses its own copy and they can build in parallel
xcopy /e /i /q /y "%WORK%\devel" "%WORK%\devel-%EXT%" >nul || exit /b 15
call "%WORK%\devel-%EXT%\phpize.bat" || exit /b 12
set "D=%WORK%\deps"
call .\configure.bat --with-prefix=%PREFIX% --enable-debug-pack "--with-php-build=%D%" "--with-extra-includes=%D%\include" "--with-extra-libs=%D%\lib" %5 %6 || exit /b 13
nmake /nologo || exit /b 14
