@echo off
rem ===========================================================================
rem  [CSGO2019] Build the x64 zlib static library -> src\lib\public\x64\libz.lib
rem
rem  Why this script exists: "zlib" is listed in the csgo_partner VPC group but
rem  VPC does not emit a win64 project for it (see src\thirdparty\zlib-1.2.5\
rem  zlib.vpc / make_valve_win64.bat).  libz.lib is linked by server / panorama
rem  / vrad / vvis, so after a clean checkout the sources have to be compiled
rem  by hand with the nmake makefile shipped inside zlib.
rem
rem  Paths come from tools\build_env.cmd (override via environment variables,
rem  see the header there).
rem ===========================================================================
setlocal
call "%~dp0build_env.cmd"
if not exist "%VCVARS_2015_X64%" (
	echo ERROR: VS2015 vcvarsall not found: "%VCVARS_2015_X64%"
	echo        Set VS2015_DIR ^(see tools\build_env.cmd^) and retry.
	exit /b 1
)
call "%VCVARS_2015_X64%" amd64
if errorlevel 1 exit /b 1

set "ZLIBDIR=%~dp0..\src\thirdparty\zlib-1.2.5"
set "OUTLIB=%~dp0..\src\lib\public\x64"
if not exist "%ZLIBDIR%\zlib.vpc" (
	echo ERROR: zlib sources not found under "%ZLIBDIR%"
	echo        Restore src\thirdparty from CSGO-2019-Libs.zip first.
	exit /b 1
)

pushd "%ZLIBDIR%"
nmake -f win32\Makefile.msc clean >nul 2>&1
nmake -f win32\Makefile.msc zlib.lib AS=ml64 LOC="-I. -MT -DASMV -DASMINF" OBJA="inffasx64.obj gvmat64.obj inffas8664.obj"
if errorlevel 1 ( popd & echo zlib build failed & exit /b 1 )
if not exist "%OUTLIB%" mkdir "%OUTLIB%"
copy /Y zlib.lib "%OUTLIB%\libz.lib" >nul
rem don't leave *.obj / zlib.lib droppings inside thirdparty
nmake -f win32\Makefile.msc clean >nul 2>&1
popd

echo OK: %OUTLIB%\libz.lib
endlocal
exit /b 0
