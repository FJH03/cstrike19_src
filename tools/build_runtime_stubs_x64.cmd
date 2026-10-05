@echo off
rem ===========================================================================
rem  [CSGO2019] Build x64 runtime stubs (phonon.dll / steamnetworkingsockets.dll)
rem
rem  Outputs to game\bin\x64\.  These are placeholders so engine.dll can load
rem  before the real x64 builds are in place (see X64_PORT.md).
rem ===========================================================================
setlocal
call "E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
if errorlevel 1 exit /b 1

set "REPO=%~dp0.."
set "OUT=%REPO%\game\bin\x64"
if not exist "%OUT%" mkdir "%OUT%"

pushd "%OUT%"
cl /nologo /LD /O2 /MT /EHsc /utf-8 "%~dp0phonon_stub\phonon_stub.cpp" /Fe:phonon.dll /link /NOLOGO /OUT:phonon.dll kernel32.lib
if errorlevel 1 ( popd & exit /b 1 )
cl /nologo /LD /O2 /MT /EHsc /utf-8 ^
  /DWIN32 /D_WIN32 /DWIN64 /D_WIN64 /DPLATFORM_64BITS /DCOMPILER_MSVC /DCOMPILER_MSVC64 /D_WINDOWS ^
  /I"%REPO%\src\public" /I"%REPO%\src\public\steam" ^
  "%~dp0sns_stub\steamnetworkingsockets_stub.cpp" /Fe:steamnetworkingsockets.dll ^
  /link /NOLOGO /OUT:steamnetworkingsockets.dll kernel32.lib
if errorlevel 1 ( popd & exit /b 1 )
popd

echo OK: phonon.dll + steamnetworkingsockets.dll stubs
endlocal
exit /b 0
