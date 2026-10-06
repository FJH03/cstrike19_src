@echo off
rem ===========================================================================
rem  [CSGO2019] Build the x64 vaudio_miles.dll (FFmpeg-backed IVAudio/VAudio002).
rem
rem  Output:
rem    game\bin\x64\vaudio_miles.dll
rem
rem  Uses the FFmpeg 8.1 x64 headers + MSVC import libraries checked in under
rem  tools\video_player\ffmpeg.  The runtime DLLs (avcodec-62 / avutil-60 /
rem  swresample-6) ship in extra-pak\CSGO-2019-Libs-x64-add.zip next to
rem  video.dll; deploy_x64.ps1 unpacks them.
rem ===========================================================================
setlocal
call "E:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat" amd64
if errorlevel 1 exit /b 1

set "ROOT=%~dp0.."
set "SRCDIR=%~dp0vaudio_miles"
set "FFMPEG=%~dp0video_player\ffmpeg"
set "OUT=%TEMP%\csgo2019_work\vaudio_miles_x64"
set "GAMEBIN=%ROOT%\game\bin\x64"

if not exist "%OUT%" mkdir "%OUT%"
if not exist "%GAMEBIN%" mkdir "%GAMEBIN%"
if not exist "%FFMPEG%\include\libavcodec\avcodec.h" (
	echo ERROR: FFmpeg headers missing under %FFMPEG%\include
	exit /b 1
)

pushd "%OUT%"
cl /nologo /LD /O2 /MT /EHsc /W3 /wd4819 ^
   /I"%FFMPEG%\include" ^
   "%SRCDIR%\vaudio_ffmpeg.cpp" ^
   /Fe:vaudio_miles.dll /Fo:vaudio_miles.obj ^
   /link /NOLOGO ^
   /LIBPATH:"%FFMPEG%\lib" avcodec.lib avutil.lib swresample.lib ^
   /OUT:vaudio_miles.dll
if errorlevel 1 ( popd & exit /b 1 )
popd

copy /Y "%OUT%\vaudio_miles.dll" "%GAMEBIN%\vaudio_miles.dll" >nul

echo OK: vaudio_miles.dll (FFmpeg MP3) staged to game\bin\x64
endlocal
exit /b 0
