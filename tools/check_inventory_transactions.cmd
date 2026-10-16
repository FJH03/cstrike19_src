@echo off
setlocal
call "%~dp0build_env.cmd"
if errorlevel 1 exit /b 1
if not exist "%VCVARS_2015_X64%" (
    echo ERROR: VS2015 vcvarsall not found: "%VCVARS_2015_X64%"
    exit /b 1
)
call "%VCVARS_2015_X64%" amd64
if errorlevel 1 exit /b 1
if not defined TEMP (
    echo ERROR: TEMP is not defined.
    exit /b 1
)

set "TEST_SOURCE=%~dp0tests\offline_inventory_transaction_test.cpp"
for %%I in ("%TEMP%\csgo2019_work\inventory_transaction_tests") do set "TEST_ROOT=%%~fI"
if not exist "%TEST_ROOT%" mkdir "%TEST_ROOT%"
if not exist "%TEST_ROOT%" exit /b 1
pushd "%TEST_ROOT%"
if errorlevel 1 exit /b 1
set "TEST_STEM=%TEST_ROOT%\offline_inventory_transaction_test_%RANDOM%_%RANDOM%"
set "TEST_EXE=%TEST_STEM%.exe"
set "TEST_OBJ=%TEST_STEM%.obj"

cl /nologo /EHsc /W4 /WX /Od /MT "%TEST_SOURCE%" /Fo"%TEST_OBJ%" /Fe"%TEST_EXE%" /link /INCREMENTAL:NO
set "TEST_EXIT=%errorlevel%"
if not "%TEST_EXIT%"=="0" goto cleanup
"%TEST_EXE%"
set "TEST_EXIT=%errorlevel%"

:cleanup
rem Only this invocation's explicit artifacts; never recurse or clean the repo.
if exist "%TEST_EXE%" del /q "%TEST_EXE%"
if exist "%TEST_OBJ%" del /q "%TEST_OBJ%"
if exist "%TEST_EXE%" (
    echo ERROR: Could not clean "%TEST_EXE%".
    if "%TEST_EXIT%"=="0" set "TEST_EXIT=1"
)
if exist "%TEST_OBJ%" (
    echo ERROR: Could not clean "%TEST_OBJ%".
    if "%TEST_EXIT%"=="0" set "TEST_EXIT=1"
)
popd
exit /b %TEST_EXIT%
