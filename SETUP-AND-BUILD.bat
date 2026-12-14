@echo off
setlocal
cd /d "%~dp0"

rem VINCO setup and build. Checks the PC and the build tools (offers to install missing ones, asks first),
rem builds the mod, runs the tests and copies the result into the "mods" folder of this repository.
rem   SETUP-AND-BUILD.bat /check       only check, install and build nothing
rem   SETUP-AND-BUILD.bat /noinstall   never offer installs
rem The execution policy bypass applies to this one PowerShell process only; no system setting is changed.

powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\setup-and-build.ps1" %*
set "RESULT=%ERRORLEVEL%"

echo.
if "%RESULT%"=="0" (echo RESULT: SUCCESS) else (echo RESULT: FAILED ^(exit code %RESULT%^) - see the newest file in "%~dp0logs")
echo Press any key to close this window . . .
pause >nul
endlocal & exit /b %RESULT%
