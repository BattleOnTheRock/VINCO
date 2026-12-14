@echo off
setlocal
cd /d "%~dp0"

echo ============================================================
echo ViceHook build + tests
echo Project: "%~dp0"
echo Log directory: "%~dp0logs"
echo ============================================================
echo.

rem No arguments are passed to PowerShell. The script has no param() block
rem and derives the project/log paths from its own location.
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build-windows.ps1"
set "RESULT=%ERRORLEVEL%"

echo.
echo ============================================================
if "%RESULT%"=="0" (
  echo RESULT: SUCCESS
  echo Package: "%~dp0package"
) else (
  echo RESULT: FAILED ^(exit code %RESULT%^)
  echo Check the newest log in: "%~dp0logs"
  echo You can also run OPEN-LATEST-LOG.bat.
)
echo Log directory: "%~dp0logs"
echo ============================================================
echo.
echo Press any key to close this window . . .
pause >nul
endlocal & exit /b %RESULT%
