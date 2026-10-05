@echo off
rem ===========================================================================
rem  [CSGO2019] Build the minimal x64 AES replacement for OpenSSL's libeay32
rem  (only AES_set_decrypt_key / AES_decrypt, used by panorama_text_pango).
rem
rem  Output: src\lib\win64\release\libeay32.lib  (path expected by the VPC)
rem ===========================================================================
setlocal
call "E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
if errorlevel 1 exit /b 1

set "REPO=%~dp0.."
set "OUT=%REPO%\src\lib\win64\release"
if not exist "%OUT%" mkdir "%OUT%"

pushd "%OUT%"
cl /nologo /c /O2 /MT "%~dp0openssl_aes_stub\aes_stub.c" /Fo:aes_stub.obj
if errorlevel 1 ( popd & exit /b 1 )
lib /nologo /out:libeay32.lib aes_stub.obj
if errorlevel 1 ( popd & exit /b 1 )
popd

echo OK: %OUT%\libeay32.lib
endlocal
exit /b 0
