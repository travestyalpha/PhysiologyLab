@echo off
setlocal
powershell.exe -NoProfile -File "%~dp0Setup\Prepare.ps1" -Test
if errorlevel 1 (
  echo Setup failed. Review the messages above.
  pause
  exit /b 1
)
pause
