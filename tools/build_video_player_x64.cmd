@echo off
rem ===========================================================================
rem  [CSGO2019] Build the x64 video.dll (FFmpeg-backed IVideoPlayer) and the
rem  video64.lib import library that panorama links against.
rem
rem  Outputs (builds in a temp dir, nothing lands under src\lib):
rem    src\lib\common\win64\video64.lib     (+ ..\common\x64\ copy)
rem    game\bin\x64\video.dll
rem
rem  Needs only what is checked in: FFmpeg 8.1 x64 headers + MSVC import
rem  libraries under tools\video_player\ffmpeg (BtbN lgpl-shared-8.1 build).
rem  The matching runtime DLLs (avcodec-62 / avformat-62 / avutil-60 /
rem  swscale-9 / swresample-6) are NOT staged here - they ship inside
rem  extra-pak\CSGO-2019-Libs-x64-add.zip and deploy_x64.ps1 unpacks them.
rem  After rebuilding video.dll, refresh the zip with tools\make_x64_add_zip.py.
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

set "FFMPEG_LIB=%SRCDIR%\ffmpeg\lib"

if not exist "%SRCDIR%\ffmpeg\include\libavcodec\avcodec.h" (
	echo ERROR: FFmpeg headers missing under %SRCDIR%\ffmpeg\include
	exit /b 1
)
if not exist "%FFMPEG_LIB%\avcodec.lib" (
	echo ERROR: FFmpeg import libraries missing under %FFMPEG_LIB%
	exit /b 1
)

pushd "%OUT%"
cl /nologo /LD /O2 /MT /EHsc /W3 ^
   /wd4819 ^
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

echo OK: video.dll (FFmpeg player) + video64.lib
echo Deploy with tools\deploy_x64.ps1 (video.dll goes into the install from game\bin\x64).
endlocal
exit /b 0
