@echo off
rem ===========================================================================
rem  窗口化启动自编译 CS:GO 2019（build 730）
rem  参考 E:\csgo_2019\run csgo.bat：
rem      start csgo.exe -console -insecure -worldwide
rem  本脚本用于自动化测试：窗口化 + 无边框，便于截图与 computer-use 操作。
rem ===========================================================================
setlocal
set GAMEDIR=E:\csgo_2019
cd /d "%GAMEDIR%"
start "" csgo.exe -console -insecure -worldwide -windowed -noborder -w 1600 -h 900
endlocal
