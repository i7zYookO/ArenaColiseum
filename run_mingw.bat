@echo off
setlocal EnableExtensions

cd /d "%~dp0"

echo === Arena Coliseum (MinGW g++ + CMake) ===
echo.

set MSYS2_BIN=C:\msys64\ucrt64\bin
if not exist "%MSYS2_BIN%\g++.exe" (
  echo ERROR: No se encontro g++.exe en %MSYS2_BIN%
  echo Instala MSYS2 UCRT64 o cambia MSYS2_BIN en este .bat
  pause
  exit /b 1
)

set "PATH=%MSYS2_BIN%;%PATH%"

cmake -S . -B build-mingw -G "MinGW Makefiles" -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ || goto :fail_config
cmake --build build-mingw || goto :fail_build

start "" "%CD%\build-mingw\ArenaColiseum.exe"
echo.
echo Listo.
pause
exit /b 0

:fail_config
echo.
echo ERROR: Fallo al configurar CMake (MinGW).
pause
exit /b 1

:fail_build
echo.
echo ERROR: Fallo al compilar (MinGW).
pause
exit /b 1
