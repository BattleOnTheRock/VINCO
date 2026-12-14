@echo off
setlocal
cd /d "%~dp0"
if not exist "logs" (
  echo No logs directory exists yet. Run build-windows.bat first.
  echo.
  pause
  exit /b 1
)
for /f "delims=" %%F in ('dir /b /a-d /o-d "logs\build-*.log" 2^>nul') do (
  start "ViceHook build log" notepad.exe "%~dp0logs\%%F"
  exit /b 0
)
echo No build log found in "%~dp0logs".
echo.
pause
endlocal
