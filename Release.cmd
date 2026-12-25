@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Release.ps1" %*
set "result=%errorlevel%"
if not defined OFB_BATCH pause
exit /b %result%
