@echo off
setlocal

cd /d "%~dp0"

echo === Arena Coliseum (limpiar + MSVC + CMake) ===
echo.

if exist build (
  echo Borrando carpeta build...
  rmdir /s /q build
)

cmake -S . -B build
if errorlevel 1 (
  echo.
  echo ERROR: Fallo al configurar CMake.
  pause
  exit /b 1
)

cmake --build build --config Release
if errorlevel 1 (
  echo.
  echo ERROR: Fallo al compilar.
  pause
  exit /b 1
)

start "" "%CD%\build\Release\ArenaColiseum.exe"
echo.
echo Listo.
pause

