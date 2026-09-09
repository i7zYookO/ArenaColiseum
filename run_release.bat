@echo off
setlocal
cd /d "%~dp0"

echo === Arena Coliseum (MSVC + CMake) ===
echo.

:: Kill process anterior para no bloquear archivos
taskkill /F /IM ArenaColiseum.exe >nul 2>&1
taskkill /F /IM git.exe >nul 2>&1

:configure
echo [1/2] Configurando CMake...
cmake -S . -B build --log-level=WARNING 2>&1
if errorlevel 1 (
    echo.
    echo ERROR en configuracion. Limpiando cache...
    if exist "build\CMakeCache.txt" del /q "build\CMakeCache.txt" >nul 2>&1
    if exist "build\CMakeFiles" rd /s /q "build\CMakeFiles" >nul 2>&1
    cmake -S . -B build --log-level=WARNING 2>&1
    if errorlevel 1 (
        echo.
        echo ERROR: Fallo la configuracion de CMake incluso tras limpieza.
        echo Asegurate de tener Visual Studio 2022 con soporte C++ instalado.
        echo Si el problema persiste, borra la carpeta "build" manualmente y vuelve a intentar.
        pause
        exit /b 1
    )
)

echo [2/2] Compilando...
cmake --build build --config Release 2>&1
if errorlevel 1 (
    echo.
    echo ERROR en compilacion. Intentando reconstruccion limpia...
    if exist "build" rd /s /q "build" >nul 2>&1
    cmake -S . -B build --log-level=WARNING 2>&1
    cmake --build build --config Release 2>&1
    if errorlevel 1 (
        echo.
        echo ERROR: Fallo la compilacion incluso con reconstruccion limpia.
        pause
        exit /b 1
    )
)

if not exist "build\Release\ArenaColiseum.exe" (
    echo.
    echo ERROR: El ejecutable no fue generado en build\Release\
    pause
    exit /b 1
)

echo.
echo Compilacion exitosa. Iniciando juego...
echo.

:: /D establece el directorio de trabajo en la raiz del proyecto
:: para que media/ y assets/ sean encontrados correctamente
start "" /D "%~dp0" "%~dp0build\Release\ArenaColiseum.exe"
