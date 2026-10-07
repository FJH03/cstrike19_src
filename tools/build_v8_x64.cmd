@echo off
rem ===========================================================================
rem  [CSGO2019] Build V8 5.8.283 for x64 (embedded startup data, v140)
rem
rem  CSGO never calls V8::InitializeExternalStartupData, so V8 must be built
rem  with -Dv8_use_external_startup_data=0 (natives/snapshot compiled in).
rem
rem  Prereqs (see X64_PORT.md) - all under %ROOT% by default:
rem    v8\           V8 5.8.283 source + tools\gyp checkout (chromium/gyp)
rem    py27\         Python 2.7.18
rem    shim\         "which.cmd" shim for gyp on Windows
rem
rem  Usage: tools\build_v8_x64.cmd [ROOT]
rem
rem  Tool/SDK paths come from tools\build_env.cmd (override via environment
rem  variables or tools\build_env.local.cmd to fit your machine).
rem ===========================================================================
setlocal
if "%~1"=="" ( set "ROOT=%TEMP%\csgo2019_work\v8_build" ) else ( set "ROOT=%~1" )
call "%~dp0build_env.cmd"

if not exist "%ROOT%\v8\gypfiles\gyp_v8" (
	echo Missing V8 source tree under "%ROOT%\v8"
	exit /b 1
)

rem ---- gyp: regenerate the VS2015 solution with embedded startup data ------
pushd "%ROOT%\v8"
set "PATH=%ROOT%\shim;%ROOT%\py27;%PATH%"
set DEPOT_TOOLS_WIN_TOOLCHAIN=0
set GYP_MSVS_VERSION=2015
set "GYP_MSVS_OVERRIDE_PATH=%VS2015_DIR%"
python gypfiles\gyp_v8 -f msvs -G msvs_version=2015 -Dtarget_arch=x64 -Dv8_target_arch=x64 ^
	-Dcomponent=shared_library -Dv8_enable_i18n_support=0 -Dclang=0 -Dhost_clang=0 ^
	-Dv8_use_external_startup_data=0
if errorlevel 1 ( popd & echo gyp failed & exit /b 1 )
popd

rem ---- MSBuild Release|x64 (v140) -------------------------------------------
call "%VCVARS_2015_X64%" amd64
if errorlevel 1 exit /b 1
set "PATH=%WINDOWSSDK_BIN%;%PATH%"
set VALVE_NO_AUTO_P4=1
rem component(DLL) builds trip C4251/C4275 which V8's /WX turns into errors
rem (plus C4267 from the VS2015 STL headers when regenerated with newer gyp)
set "CL=/wd4251 /wd4275 /wd4267 /wd4819"

set "MSBUILD=%MSBUILD_EXE%"
"%MSBUILD%" "%ROOT%\v8\src\v8.sln" /nologo /v:m /m:4 /nodeReuse:false ^
	/p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v140 /p:UseEnv=true ^
	"/p:VCTargetsPath=%VCTARGETS_DIR%/" ^
	"/p:VCInstallDir=%VS2015_DIR%\VC\\" ^
	"/p:WindowsSdkDir=%WINDOWSSDK_DIR%/" ^
	"/p:WindowsSDKVersion=%WINDOWSSDK_VERSION%/" ^
	/p:WindowsTargetPlatformVersion=%WINDOWSSDK_VERSION%
if errorlevel 1 ( echo MSBuild failed & exit /b 1 )

rem ---- stage DLLs + regenerate import libs --------------------------------
set "OUT=%ROOT%\v8\build\Release"
set "REPO=%~dp0.."
if exist "%OUT%\v8.dll" copy /Y "%OUT%\v8.dll" "%REPO%\game\bin\x64\v8.dll" >nul
if exist "%OUT%\v8_libbase.dll" copy /Y "%OUT%\v8_libbase.dll" "%REPO%\game\bin\x64\v8_libbase.dll" >nul
if exist "%OUT%\v8_libplatform.dll" copy /Y "%OUT%\v8_libplatform.dll" "%REPO%\game\bin\x64\v8_libplatform.dll" >nul

echo OK: V8 x64 (embedded startup data) staged to game\bin\x64
echo NOTE: run tools\gen_implib_from_dll.ps1 if the export set changed.
endlocal
exit /b 0
