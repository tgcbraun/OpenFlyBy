@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
if errorlevel 1 (
  echo Build failed. See the error above.
  if not defined OFB_BATCH pause
  exit /b 1
)
if not defined OFB_BATCH pause
