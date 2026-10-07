@echo off
rem ===========================================================================
rem  [CSGO2019] Shared path config for every tools\build_*.cmd script.
rem
rem  Everything below is a DEFAULT.  To point the toolchain at your own
rem  machine, either set the environment variable before calling a build
rem  script:
rem
rem      set VS2015_DIR=D:\Programs\Microsoft Visual Studio 14.0
rem      set VS2022_DIR=D:\Programs\Microsoft Visual Studio\2022\Community
rem      set WINDOWSSDK_DIR=D:\Windows Kits\10
rem      tools\build_x64.cmd all
rem
rem  or put the same "set ..." lines into tools\build_env.local.cmd
rem  (gitignored, loaded last, so it wins).
rem
rem  Variables (default):
rem    VS2015_DIR         VS2015 root      E:\Program Files (x86)\Microsoft Visual Studio 14.0
rem    VS2022_DIR         VS2022 root      E:\vs
rem    MSBUILD_EXE        MSBuild.exe      %VS2022_DIR%\MSBuild\Current\Bin\MSBuild.exe
rem    VCVARS_2015_X64    VS2015 x64 env   %VS2015_DIR%\VC\vcvarsall.bat
rem    VCVARS_2022_X64    VS2022 x64 env   %VS2022_DIR%\VC\Auxiliary\Build\vcvars64.bat
rem    VCTARGETS_DIR      in-repo targets  %REPO_ROOT%\_vctargets\v170
rem    WINDOWSSDK_DIR     Win10 SDK root   E:\Windows Kits\10
rem    WINDOWSSDK_VERSION SDK version      10.0.19041.0
rem    WINDOWSSDK_BIN     x64 SDK tools    %WINDOWSSDK_DIR%\bin\%WINDOWSSDK_VERSION%\x64
rem
rem  Runtime / data paths (documented in tools\PATHS.md):
rem    GAME_DST           game install dir  E:\csgo_2019
rem    OFFICIAL_DUMP_DIR  official build    O:\csgo_2019_exe
rem    PYTHON3_EXE        Python 3          E:\py 3.12\python.exe
rem    IDA_PYTHONPATH     idalib PYTHONPATH E:\ida\idalib\python
rem    BASE_LIBS_ZIP      base libs zip     (no default - set to your CSGO-2019-Libs.zip)
rem ===========================================================================

rem repo root = parent of this script's folder (no trailing backslash)
for %%I in ("%~dp0..") do set "REPO_ROOT=%%~fI"

if not defined VS2015_DIR          set "VS2015_DIR=E:\Program Files (x86)\Microsoft Visual Studio 14.0"
if not defined VS2022_DIR          set "VS2022_DIR=E:\vs"
if not defined MSBUILD_EXE         set "MSBUILD_EXE=%VS2022_DIR%\MSBuild\Current\Bin\MSBuild.exe"
if not defined VCVARS_2015_X64     set "VCVARS_2015_X64=%VS2015_DIR%\VC\vcvarsall.bat"
if not defined VCVARS_2022_X64     set "VCVARS_2022_X64=%VS2022_DIR%\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCTARGETS_DIR       set "VCTARGETS_DIR=%REPO_ROOT%\_vctargets\v170"
if not defined WINDOWSSDK_DIR      set "WINDOWSSDK_DIR=E:\Windows Kits\10"
if not defined WINDOWSSDK_VERSION  set "WINDOWSSDK_VERSION=10.0.19041.0"
if not defined WINDOWSSDK_BIN      set "WINDOWSSDK_BIN=%WINDOWSSDK_DIR%\bin\%WINDOWSSDK_VERSION%\x64"

if not defined GAME_DST            set "GAME_DST=E:\csgo_2019"
if not defined OFFICIAL_DUMP_DIR   set "OFFICIAL_DUMP_DIR=O:\csgo_2019_exe"
if not defined PYTHON3_EXE         set "PYTHON3_EXE=E:\py 3.12\python.exe"
if not defined IDA_PYTHONPATH      set "IDA_PYTHONPATH=E:\ida\idalib\python"

rem --- per-machine overrides (not tracked) ----------------------------------
if exist "%~dp0build_env.local.cmd" call "%~dp0build_env.local.cmd"
exit /b 0
