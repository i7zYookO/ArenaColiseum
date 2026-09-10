@echo off
setlocal
cd /d "%~dp0"
set "ARENA_REPAIR_ROOT=%LOCALAPPDATA%\Programs\ArenaColiseum"
if not "%~1"=="" set "ARENA_REPAIR_ROOT=%~1"
if not exist "%ARENA_REPAIR_ROOT%\ArenaColiseum.exe" (
  echo No se encontro la instalacion. Arrastra la carpeta instalada sobre este BAT.
  pause
  exit /b 1
)
echo Cierra Arena Coliseum antes de continuar. Se actualizara la instalacion existente.
pause
powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0Actualizar.ps1" -Root "%ARENA_REPAIR_ROOT%" -Launch
set "ARENA_RESULT=%ERRORLEVEL%"
if not "%ARENA_RESULT%"=="0" echo Revisa %%LOCALAPPDATA%%\ArenaColiseum\updater.log
pause
exit /b %ARENA_RESULT%
