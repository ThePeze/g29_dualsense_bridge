@echo off
setlocal
cd /d "%~dp0"
echo ============================================================
echo   Logitech G29 - Virtual DualSense Setup
echo ============================================================
echo.
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Setup.ps1"
set "RC=%ERRORLEVEL%"
echo.
if not "%RC%"=="0" (
  echo Setup did not complete. Check the log shown above.
) else (
  echo Setup completed.
)
echo.
pause
exit /b %RC%
