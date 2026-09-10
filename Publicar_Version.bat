@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\SubirVersion.ps1" %*
set "ARENA_RESULT=%ERRORLEVEL%"
pause
exit /b %ARENA_RESULT%
