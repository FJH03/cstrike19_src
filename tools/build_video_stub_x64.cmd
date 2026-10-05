@echo off
rem [CSGO2019] Build the x64 video.dll stub + video64.lib import library.
rem   Outputs:
rem     src\lib\common\win64\video64.lib  (and src\lib\common\x64\video64.lib)
rem     game\bin\x64\video.dll            (stub, staged next to the other modules)
rem
rem   Builds in a temp dir so no DLL/obj droppings end up under src\lib
rem   (32-bit src\lib\common\win32 only carries video.lib as well).
setlocal
call "E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
if errorlevel 1 exit /b 1

set "SRC=%~dp0video_stub"
set "LIBDIR=%~dp0..\src\lib\common\win64"
set "LIBDIR64=%~dp0..\src\lib\common\x64"
set "GAMEBIN=%~dp0..\game\bin\x64"
if not exist "%LIBDIR%" mkdir "%LIBDIR%"
if not exist "%LIBDIR64%" mkdir "%LIBDIR64%"
if not exist "%GAMEBIN%" mkdir "%GAMEBIN%"

set "BUILD=%TEMP%\csgo2019_work\video_stub_x64"
if not exist "%BUILD%" mkdir "%BUILD%"

pushd "%BUILD%"
cl /nologo /LD /O2 /MT /EHsc "%SRC%\video_stub.cpp" /Fe:video.dll /link /NOLOGO /IMPLIB:video64.lib /OUT:video.dll kernel32.lib
if errorlevel 1 ( popd & exit /b 1 )
popd

copy /Y "%BUILD%\video64.lib" "%LIBDIR%\video64.lib" >nul
copy /Y "%BUILD%\video64.lib" "%LIBDIR64%\video64.lib" >nul
copy /Y "%BUILD%\video.dll" "%GAMEBIN%\video.dll" >nul
rd /s /q "%BUILD%"
echo OK: video stub (game\bin\x64\video.dll) + video64.lib
endlocal
exit /b 0
