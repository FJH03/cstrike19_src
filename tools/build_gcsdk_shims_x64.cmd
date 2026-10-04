@echo off
rem [CSGO2019] Build the x64 gcsdk link shims -> src\lib\public\x64\gcsdk_shims.lib
setlocal
call "E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
if errorlevel 1 exit /b 1

set "SRC=%~dp0gcsdk_shims"
set "OUT=%TEMP%\csgo2019_work\gcsdk_shims_build"
if not exist "%OUT%" mkdir "%OUT%"
pushd "%OUT%"
cl /nologo /c /O2 /MT "%SRC%\gcsdk_shims.cpp" /Fogcsdk_shims.obj
if errorlevel 1 ( popd & exit /b 1 )
lib /nologo /out:gcsdk_shims.lib gcsdk_shims.obj
if errorlevel 1 ( popd & exit /b 1 )
popd

if not exist "%~dp0..\src\lib\public\x64" mkdir "%~dp0..\src\lib\public\x64"
copy /Y "%OUT%\gcsdk_shims.lib" "%~dp0..\src\lib\public\x64\gcsdk_shims.lib" >nul
echo OK: gcsdk_shims.lib
endlocal
exit /b 0
