@echo off
rem ===========================================================================
rem  [CSGO2019] VPhysics-Jolt (x64 vphysics replacement) build helper
rem
rem  Usage:
rem    tools\build_vjolt_x64.cmd <project.vcxproj | all> [Release|Debug] [logfile]
rem
rem  Generate the projects with VPC first:
rem    cd src
rem    devtools\bin\vpc.exe /csgo +csgo_jolt /win64 /nop4add /mksln csgo_jolt_win64.sln
rem
rem  VPhysics-Jolt/Jolt need C++17/20, so they are built with VS2022 (v143);
rem  tier1/tier2/mathlib (v140) are link-compatible (MSVC v140..v143).
rem ===========================================================================
setlocal

set "REPO=%~dp0.."
set "PROJ=%~1"
set "CONFIG=%~2"
set "LOG=%~3"
if "%CONFIG%"=="" set "CONFIG=Release"
if "%PROJ%"=="" goto usage

call "E:\vs\VC\Auxiliary\Build\vcvars64.bat"
set VALVE_NO_AUTO_P4=1

set "MSBUILD=E:\vs\MSBuild\Current\Bin\MSBuild.exe"

rem Solution platform is win64 (projects map to x64); .vcxproj is x64 directly.
set "PLATFORM=x64"
if /i "%PROJ%"=="all" ( set "PROJ=%REPO%\src\csgo_jolt_win64.sln" & set "PLATFORM=win64" )
if /i "%~x1"==".sln" set "PLATFORM=win64"

set "PARAMS=/nologo /v:m /nodeReuse:false /p:Configuration=%CONFIG% /p:Platform=%PLATFORM% /p:PlatformToolset=v143 /p:UseEnv=true /p:CheckMSVCComponents=false /p:VCTargetsPath=E:/cstrike19_src/_vctargets/v170/ "/p:WindowsSdkDir=E:/Windows Kits/10/" "/p:WindowsSDKVersion=10.0.19041.0/" /p:WindowsTargetPlatformVersion=10.0.19041.0"

if "%LOG%"=="" (
	"%MSBUILD%" "%PROJ%" %PARAMS%
) else (
	"%MSBUILD%" "%PROJ%" %PARAMS% > "%LOG%" 2>&1
)
echo BUILD_EXIT=%ERRORLEVEL%
goto :eof

:usage
echo usage: build_vjolt_x64.cmd ^<project.vcxproj^|all^> [Release^|Debug] [logfile]
echo   e.g. tools\build_vjolt_x64.cmd src\vphysics_jolt\joltphysics\joltphysics_sse2_win64.vcxproj
exit /b 1
