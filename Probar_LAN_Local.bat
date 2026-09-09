@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "MSYS2_BIN=C:\msys64\ucrt64\bin"
if exist "%MSYS2_BIN%\libstdc++-6.dll" set "PATH=%MSYS2_BIN%;%PATH%"

set "ARENA_EXE=%CD%\ArenaColiseum.exe"
if not exist "%ARENA_EXE%" set "ARENA_EXE=%CD%\build-mingw\ArenaColiseum.exe"
if not exist "%ARENA_EXE%" set "ARENA_EXE=%CD%\build\Release\ArenaColiseum.exe"

if not exist "%ARENA_EXE%" (
    echo No se encontro ArenaColiseum.exe.
    echo Compila primero con run_mingw.bat o run_release.bat.
    pause
    exit /b 1
)

echo Abriendo dos instancias para la prueba local...
start "" /D "%CD%" "%ARENA_EXE%"
timeout /t 1 /nobreak >nul
start "" /D "%CD%" "%ARENA_EXE%"

echo.
echo Ventana 1: Multijugador ^> Hostear Partida
echo Ventana 2: Multijugador ^> IP 127.0.0.1 ^> Unirse a Partida
echo La guia completa esta en PRUEBA_LAN.md
echo.
pause
