# Instalar y compartir Arena Coliseum

Para jugar con amigos: [JUGAR_CON_AMIGOS.md](JUGAR_CON_AMIGOS.md). La guia tecnica vigente esta en [Distribucion y diagnostico](reports/06_distribucion_y_diagnostico.md).

## Jugadores

Descarga el instalador desde [la ultima release](https://github.com/i7zYookO/ArenaColiseum/releases/latest). Instala una vez y abre el acceso directo del juego. En los siguientes inicios se consulta GitHub y, si hay una version nueva, se descarga el ejecutable ya compilado y se reemplaza la instalacion. No necesitas GitHub CLI, Visual Studio ni CMake.

Si el actualizador falla, abre `Jugar.bat --diagnostico` desde la carpeta instalada y consulta `%LOCALAPPDATA%\ArenaColiseum\diagnostico.txt`. En instalaciones antiguas usa el ZIP de reparacion de la release. Comparte el reporte de la PC que falla; una prueba en otra PC no sustituye ese diagnostico.

## Desarrollo y publicacion

1. Guarda en un commit los cambios que quieras distribuir, incluyendo archivos nuevos revisados.
2. Ejecuta `Publicar_Version.bat` e indica una version nueva, por ejemplo `1.2.3`.
3. GitHub Actions compila y ejecuta las pruebas, crea el ZIP y genera el instalador usando ese mismo ZIP.
4. Cuando Actions termina correctamente se publica la release completa. Los jugadores instalados la reciben al abrir el juego.

No es necesario compilar ni generar instaladores en tu PC para ese flujo. La compilacion sigue siendo necesaria para convertir cambios de C++ en un ejecutable: ahora la hace GitHub una vez por version.

## Instalador local sin recompilar

`Crear_Instalador.bat` verifica el SHA256 de `release_output/ArenaColiseum-win-x64.zip`, lee la version del paquete y genera `installer_output/ArenaColiseum_Setup.exe` con Inno Setup. La version del instalador corresponde al ZIP, aunque el codigo de la carpeta sea mas nuevo.

`Crear_Instalador.bat -DownloadLatest` descarga el ultimo ZIP publico y genera el instalador. Para un paquete nuevo desde el codigo local, ejecuta una vez `powershell -NoProfile -ExecutionPolicy Bypass -File tools/Publicar.ps1`.

## Compatibilidad y partidas

Objetivo: Windows 10/11 de 64 bits, PowerShell 5.1, GPU/controlador con OpenGL 3.3. Usa el mismo numero de version en host y clientes. El runtime de MSVC se enlaza de forma estatica. Linux, macOS, Android, iOS y ARM nativo no tienen paquete probado en este flujo.

Para LAN consulta [PRUEBA_LAN.md](PRUEBA_LAN.md). Para Playit configura Custom UDP, un puerto, con destino `127.0.0.1:7777` si el agente corre en el mismo equipo que el Host. El jugador remoto introduce la IPv4 publica y el puerto externo asignado por Playit.