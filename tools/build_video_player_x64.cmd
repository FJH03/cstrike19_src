@echo off
rem ===========================================================================
rem  [CSGO2019] Build the x64 video.dll (FFmpeg-backed IVideoPlayer) and the
rem  video64.lib import library that panorama links against.
rem
rem  Outputs (builds in a temp dir, nothing lands under src\lib):
rem    src\lib\common\win64\video64.lib     (+ ..\common\x64\ copy)
rem    game\bin\x64\video.dll
rem    game\bin\x64\avcodec-58.dll / avformat-58.dll / avutil-56.dll / swscale-5.dll
rem
rem  Needs the FFmpeg 4.2 headers (tools\video_player\ffmpeg\include) and the
rem  x64 runtime DLLs; set FFMPEG_DLL_DIR to the folder holding them, e.g.
rem    set FFMPEG_DLL_DIR=O:\LenovoSoftstore\Install\EVluping
rem  Import libraries are generated from those DLLs when missing.
rem ===========================================================================
setlocal
call "E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
if errorlevel 1 exit /b 1

set "ROOT=%~dp0.."
set "SRCDIR=%~dp0video_player"
set "OUT=%TEMP%\csgo2019_work\video_player_x64"
set "GAMEBIN=%ROOT%\game\bin\x64"
set "LIBDIR=%ROOT%\src\lib\common\win64"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%LIBDIR%" mkdir "%LIBDIR%"
if not exist "%GAMEBIN%" mkdir "%GAMEBIN%"

if "%FFMPEG_DLL_DIR%"=="" set "FFMPEG_DLL_DIR=O:\LenovoSoftstore\Install\EVluping"
set "FFMPEG_LIB=%SRCDIR%\ffmpeg\lib"

if not exist "%SRCDIR%\ffmpeg\include\libavcodec\avcodec.h" (
	echo ERROR: FFmpeg headers missing under %SRCDIR%\ffmpeg\include
	exit /b 1
)

if not exist "%FFMPEG_LIB%\avcodec.lib" (
	echo Generating import libraries from "%FFMPEG_DLL_DIR%" ...
	powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\tools\gen_implib_from_dll.ps1" -Dll "%FFMPEG_DLL_DIR%\avcodec-58.dll"  -OutLib "%FFMPEG_LIB%\avcodec.lib"  || exit /b 1
	powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\tools\gen_implib_from_dll.ps1" -Dll "%FFMPEG_DLL_DIR%\avformat-58.dll" -OutLib "%FFMPEG_LIB%\avformat.lib" || exit /b 1
	powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\tools\gen_implib_from_dll.ps1" -Dll "%FFMPEG_DLL_DIR%\avutil-56.dll"   -OutLib "%FFMPEG_LIB%\avutil.lib"   || exit /b 1
	powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\tools\gen_implib_from_dll.ps1" -Dll "%FFMPEG_DLL_DIR%\swscale-5.dll"   -OutLib "%FFMPEG_LIB%\swscale.lib"  || exit /b 1
)

pushd "%OUT%"
cl /nologo /LD /O2 /MT /EHsc /W3 ^
   /I"%SRCDIR%\ffmpeg\include" ^
   "%SRCDIR%\video_player.cpp" ^
   /Fe:video.dll /Fo:video_player.obj ^
   /link /NOLOGO ^
   /LIBPATH:"%FFMPEG_LIB%" avformat.lib avcodec.lib avutil.lib swscale.lib ^
   /IMPLIB:video64.lib /OUT:video.dll
if errorlevel 1 ( popd & exit /b 1 )
popd

if not exist "%ROOT%\src\lib\common\x64" mkdir "%ROOT%\src\lib\common\x64"
copy /Y "%OUT%\video64.lib" "%LIBDIR%\video64.lib" >nul
copy /Y "%OUT%\video64.lib" "%ROOT%\src\lib\common\x64\video64.lib" >nul

copy /Y "%OUT%\video.dll" "%GAMEBIN%\video.dll" >nul
for %%F in (avcodec-58.dll avformat-58.dll avutil-56.dll swscale-5.dll swresample-3.dll) do (
	if not exist "%GAMEBIN%\%%F" copy /Y "%FFMPEG_DLL_DIR%\%%F" "%GAMEBIN%\%%F" >nul
)

echo OK: video.dll (FFmpeg player) + video64.lib + runtime DLLs staged to game\bin\x64
endlocal
exit /b 0
