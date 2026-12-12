@echo off
setlocal
cd /d "%~dp0"
if not exist ".tmp\build-temp" mkdir ".tmp\build-temp"
if not exist ".tmp\build-temp" goto failed
set "TEMP=%CD%\.tmp\build-temp"
set "TMP=%TEMP%"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto missing
pushd "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
for /f "tokens=* usebackq" %%v in (`vswhere.exe -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%v"
popd
if not defined VS goto missing
set "PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
where cmake >nul 2>&1 || goto missing
if not exist .tmp\build\CMakeCache.txt cmake --preset native
if errorlevel 1 goto failed
cmake --build .tmp\build --config Release --target DeskIsland --parallel || goto failed
if /i "%~1"=="--build-only" exit /b 0
endlocal
start "" "%~dp0.tmp\build\Release\DeskIsland.exe"
exit /b 0
:missing
echo Install Visual Studio 2022 C++ x64 Build Tools and CMake.
:failed
if /i "%~1"=="--build-only" exit /b 1
pause
exit /b 1
