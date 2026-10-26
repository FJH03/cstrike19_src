@echo off
rem ===========================================================================
rem  窗口化启动自编译 CS:GO 2019（build 730, x64）
rem  参考 <安装目录>\run csgo.bat：
rem      start csgo_win64.exe -console -insecure -worldwide -d3d9ex
rem  本脚本用于自动化测试：窗口化 + 无边框，便于截图与 computer-use 操作。
rem
rem  用法：
rem      tools\run_csgo_windowed.cmd [安装目录]     （默认 E:\csgo_2019）
rem  也可以先 set GAMEDIR=<安装目录>（或 GAME_DST）再运行。
rem ===========================================================================
setlocal
if not "%~1"=="" set "GAMEDIR=%~1"
if not defined GAMEDIR if defined GAME_DST set "GAMEDIR=%GAME_DST%"
if not defined GAMEDIR set "GAMEDIR=E:\csgo_2019"
if not exist "%GAMEDIR%\csgo_win64.exe" (
	echo ERROR: csgo_win64.exe not found under "%GAMEDIR%"
	echo        Pass the install directory as the first argument or set GAMEDIR.
	exit /b 1
)
cd /d "%GAMEDIR%"
start "" csgo_win64.exe -console -insecure -worldwide -d3d9ex -windowed -noborder -w 1280 -h 720
endlocal
exit /b 0
