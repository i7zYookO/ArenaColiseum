@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"

set "ARENA_NATIVE_SYSTEM=%SystemRoot%\System32"
if defined PROCESSOR_ARCHITEW6432 set "ARENA_NATIVE_SYSTEM=%SystemRoot%\Sysnative"
set "ARENA_FLTMC=%ARENA_NATIVE_SYSTEM%\fltmc.exe"
set "ARENA_NETSH=%ARENA_NATIVE_SYSTEM%\netsh.exe"
set "ARENA_POWERSHELL=%ARENA_NATIVE_SYSTEM%\WindowsPowerShell\v1.0\powershell.exe"

set "ARENA_ELEVATED="
set "ARENA_REMOVE="
set "ARENA_NO_PAUSE="
:parse_args
if "%~1"=="" goto :args_ready
if /i "%~1"=="--elevated" set "ARENA_ELEVATED=1"
if /i "%~1"=="--remove" set "ARENA_REMOVE=1"
if /i "%~1"=="--no-pause" set "ARENA_NO_PAUSE=1"
shift
goto :parse_args

:args_ready
set "RULE_NAME=ArenaColiseum-LAN-UDP-7777"
set "ARENA_EXE=%~dp0ArenaColiseum.exe"
if not exist "%ARENA_EXE%" set "ARENA_EXE=%~dp0build\Release\ArenaColiseum.exe"
if not exist "%ARENA_EXE%" set "ARENA_EXE=%~dp0build-mingw\ArenaColiseum.exe"
if exist "%ARENA_EXE%" goto :exe_found
echo ERROR: No se encontro ArenaColiseum.exe junto a este archivo.
echo Reinstala el juego o copia Configurar_Red.bat a la carpeta del juego.
if not defined ARENA_NO_PAUSE pause
exit /b 1

:exe_found
for %%I in ("%ARENA_EXE%") do set "ARENA_EXE=%%~fI"

if defined ARENA_ELEVATED goto :configure

"%ARENA_FLTMC%" >nul 2>&1
if not errorlevel 1 goto :configure

echo Arena Coliseum necesita permiso de administrador una sola vez
echo para aceptar partidas LAN por UDP 7777.
echo Se abrira la confirmacion de Windows ^(UAC^).
echo.
set "ARENA_NETWORK_SCRIPT=%~f0"
set "ARENA_NETWORK_CHILD_ARGS=--elevated"
set "ARENA_NETWORK_WINDOW_STYLE=Normal"
if defined ARENA_REMOVE set "ARENA_NETWORK_CHILD_ARGS=%ARENA_NETWORK_CHILD_ARGS% --remove"
if defined ARENA_NO_PAUSE set "ARENA_NETWORK_CHILD_ARGS=%ARENA_NETWORK_CHILD_ARGS% --no-pause"
if defined ARENA_NO_PAUSE set "ARENA_NETWORK_WINDOW_STYLE=Hidden"
"%ARENA_POWERSHELL%" -NoProfile -ExecutionPolicy Bypass -Command "try { $script=$env:ARENA_NETWORK_SCRIPT; $arg=[char]34+$script+[char]34+' '+$env:ARENA_NETWORK_CHILD_ARGS; $cmd=Join-Path ([Environment]::SystemDirectory) 'cmd.exe'; $process=Start-Process -FilePath $cmd -ArgumentList @('/d','/c',$arg) -WorkingDirectory (Split-Path -LiteralPath $script) -WindowStyle $env:ARENA_NETWORK_WINDOW_STYLE -Verb RunAs -Wait -PassThru; exit $process.ExitCode } catch { exit 1 }"
if errorlevel 1 (
    echo.
    echo No se concedio el permiso. La red no fue configurada.
    if not defined ARENA_NO_PAUSE pause
    exit /b 1
)
exit /b 0

:configure
"%ARENA_FLTMC%" >nul 2>&1
if errorlevel 1 (
    echo ERROR: Se necesitan permisos de administrador.
    if not defined ARENA_NO_PAUSE pause
    exit /b 1
)
if defined ARENA_REMOVE goto :remove_rule

"%ARENA_NETSH%" advfirewall firewall delete rule name="%RULE_NAME%" dir=in program="%ARENA_EXE%" protocol=udp localport=7777 >nul 2>&1
"%ARENA_NETSH%" advfirewall firewall add rule name="%RULE_NAME%" dir=in action=allow enable=yes profile=any program="%ARENA_EXE%" protocol=udp localport=7777 remoteip=localsubnet edge=no >nul
if errorlevel 1 (
    echo.
    echo ERROR: Windows no pudo crear la regla de firewall.
    echo Ejecuta este archivo como administrador e intentalo otra vez.
    if not defined ARENA_NO_PAUSE pause
    exit /b 1
)

echo ============================================================
echo   RED DE ARENA COLISEUM CONFIGURADA
echo ============================================================
echo.
echo Programa: "%ARENA_EXE%"
echo Puerto:   UDP 7777 ^(entrada^)
echo Origen:   solamente equipos de la subred local
echo.
echo IPv4 recomendadas de este equipo:
"%ARENA_POWERSHELL%" -NoProfile -Command "Get-NetIPConfiguration | Where-Object { $_.IPv4Address -and $_.IPv4DefaultGateway } | ForEach-Object { '  '+$_.InterfaceAlias+': '+$_.IPv4Address.IPAddress }"
echo.
echo Ejecuta este archivo en cada PC que vaya a ser Host.
echo Luego abre el juego y comparte la IPv4 del Host.
echo.
if not defined ARENA_NO_PAUSE pause
exit /b 0

:remove_rule
"%ARENA_NETSH%" advfirewall firewall delete rule name="%RULE_NAME%" dir=in program="%ARENA_EXE%" protocol=udp localport=7777 >nul 2>&1
if errorlevel 1 (
    echo ERROR: Windows no pudo eliminar la regla de red de Arena Coliseum.
    if not defined ARENA_NO_PAUSE pause
    exit /b 1
)
echo Regla de red de Arena Coliseum eliminada.
if not defined ARENA_NO_PAUSE pause
exit /b 0
