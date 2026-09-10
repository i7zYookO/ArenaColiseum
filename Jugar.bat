@echo off
cd /d "%~dp0"
if /i "%~1"=="--diagnostico" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Actualizar.ps1" -Diagnostico
  pause
  exit /b
)
if exist "%~dp0ArenaColiseum.exe" (
  powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0Actualizar.ps1" -Launch
) else if exist "%~dp0build\Release\ArenaColiseum.exe" (
  start "" /D "%~dp0" "%~dp0build\Release\ArenaColiseum.exe"
) else (
  echo Primero compila el juego con Compilar.bat o instala el paquete publicado.
  pause
)
