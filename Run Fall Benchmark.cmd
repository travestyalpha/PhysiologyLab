@echo off
setlocal
powershell.exe -NoProfile -File "%~dp0Setup\FallBenchmark.ps1"
if errorlevel 1 (
  echo Benchmark incomplete. Review the messages above.
  pause
  exit /b 1
)
pause
