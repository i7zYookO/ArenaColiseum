@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0tools\CrearInstalador.ps1" %*
set "ARENA_RESULT=%ERRORLEVEL%"
if not "%ARENA_RESULT%"=="0" echo ERROR. Genera primero el paquete con tools\Publicar.ps1 o usa Crear_Instalador.bat -DownloadLatest
pause
exit /b %ARENA_RESULT%