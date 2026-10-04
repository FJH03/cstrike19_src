@echo off
rem [CSGO2019] Build the x64 video.dll stub + video64.lib import library.
rem   Outputs:
rem     src\lib\common\win64\video64.lib  (and src\lib\common\x64\video64.lib)
rem     game\bin\x64\video.dll            (stub, staged)
setlocal
call "E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
if errorlevel 1 exit /b 1

set "SRC=%~dp0video_stub"
set "OUT=%~dp0..\src\lib\common\win64"
if not exist "%OUT%" mkdir "%OUT%"

pushd "%OUT%"
cl /nologo /LD /O2 /MT /EHsc "%SRC%\video_stub.cpp" /Fe:video.dll /link /NOLOGO /IMPLIB:video64.lib /OUT:video.dll kernel32.lib
if errorlevel 1 ( popd & exit /b 1 )
popd

if not exist "%~dp0..\src\lib\common\x64" mkdir "%~dp0..\src\lib\common\x64"
copy /Y "%OUT%\video64.lib" "%~dp0..\src\lib\common\x64\video64.lib" >nul
echo OK: video stub + video64.lib
endlocal
exit /b 0
