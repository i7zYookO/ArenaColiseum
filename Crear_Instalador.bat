@echo off
setlocal
cd /d "%~dp0"

echo ============================================================
echo   Arena Coliseum - Crear Instalador (.exe para compartir)
echo ============================================================
echo.

:: ---------- 1. Compilar siempre la version que se va a compartir ----------
:: No se reutiliza un EXE antiguo: hacerlo dejo fuera del instalador anterior
:: toda la implementacion de red agregada despues de su primera creacion.
echo Compilando la version Release actual...
echo.
cmake -S . -B build -DARENA_ADMIN=OFF --log-level=WARNING
if errorlevel 1 ( echo ERROR en configuracion de CMake. & pause & exit /b 1 )
cmake --build build --config Release --target ArenaColiseum
if errorlevel 1 ( echo ERROR en compilacion. & pause & exit /b 1 )
if not exist "build\Release\ArenaColiseum.exe" (
    echo ERROR: No se genero el ejecutable.
    pause & exit /b 1
)
echo.

:: ---------- 2. Buscar Inno Setup ----------
set "ISCC="
if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if exist "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"

if not defined ISCC (
    echo.
    echo *** Inno Setup 6 NO encontrado ***
    echo.
    echo Descargalo gratis en:  https://jrsoftware.org/isinfo.php
    echo Despues de instalarlo, vuelve a correr este bat.
    echo.
    pause
    exit /b 1
)

echo Inno Setup encontrado en: "%ISCC%"
echo.

:: ---------- 3. Crear carpeta de salida ----------
if not exist "installer_output" mkdir installer_output

:: ---------- 4. Compilar el instalador ----------
echo Generando instalador...
echo.
"%ISCC%" "ArenaColiseum_Installer.iss"

if errorlevel 1 (
    echo.
    echo ERROR al generar el instalador. Revisa los mensajes de arriba.
    pause
    exit /b 1
)

echo.
echo ============================================================
echo   LISTO!
echo   Instalador creado en:
echo   %~dp0installer_output\ArenaColiseum_Setup.exe
echo.
echo   Comparte ese unico archivo .exe con tus amigos.
echo ============================================================
echo.
pause
