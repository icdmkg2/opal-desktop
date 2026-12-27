@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
if /i not "%Platform%"=="x64" (
    call "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44
    if errorlevel 1 exit /b 1
)
if not defined TDESKTOP_API_ID set /p "TDESKTOP_API_ID=Telegram API ID: "
if not defined TDESKTOP_API_HASH for /f "delims=" %%H in ('powershell -NoProfile -Command "(New-Object System.Net.NetworkCredential('', (Read-Host 'Telegram API hash' -AsSecureString))).Password"') do set "TDESKTOP_API_HASH=%%H"
python -c "import os,re,sys; sys.exit(0 if re.fullmatch('[0-9]+',os.getenv('TDESKTOP_API_ID','')) and re.fullmatch('[a-fA-F0-9]{32}',os.getenv('TDESKTOP_API_HASH','')) else 'Invalid API credentials format.')" || exit /b 1
set "config=Debug"
if /i "%~1"=="installer" set "config=Release"
set "iscc=%LocalAppData%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%iscc%" set "iscc=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if "%config%"=="Release" if not exist "%iscc%" (
    echo Install Inno Setup 6 first.
    exit /b 1
)
set "CMAKE_BUILD_PARALLEL_LEVEL=1"
set "CARGO_BUILD_JOBS=1"
set "NUMBER_OF_PROCESSORS=1"
python .agents\skills\process-inbox\scripts\workspace.py build-wait || exit /b 1
call Telegram\build\prepare\win.bat silent || exit /b 1
python .agents\skills\process-inbox\scripts\workspace.py build-wait || exit /b 1
call Telegram\configure.bat x64 -DTDESKTOP_API_ID=%TDESKTOP_API_ID% -DTDESKTOP_API_HASH=%TDESKTOP_API_HASH% -DDESKTOP_APP_DISABLE_AUTOUPDATE=ON -DDESKTOP_APP_DISABLE_CRASH_REPORTS=ON -DDESKTOP_APP_ENABLE_LTO=OFF || exit /b 1
set "_CL_=%_CL_% /MP1"
python .agents\skills\process-inbox\scripts\workspace.py build-wait || exit /b 1
cmake --build out --config %config% --target Telegram -- /m:1 /p:CL_MPCount=1 || exit /b 1
if "%config%"=="Release" (
    "%iscc%" Telegram\build\opal_setup.iss || exit /b 1
)
echo Output in %CD%\out\%config%
