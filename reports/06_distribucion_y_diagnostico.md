# Distribucion, compatibilidad y Playit — 1.2.2

## Estado antes de los cambios

La release anterior es 1.2.1. El actualizador consultaba exclusivamente `api.github.com`, con un intento de 12 segundos. El registro local contenia errores de DNS, conexiones fallidas y timeout. No se dispone todavia del registro de la segunda PC; su causa especifica sigue pendiente.

El instalador compilaba el juego por separado y enumeraba archivos manualmente. Actions generaba solamente el ZIP y SHA256; el instalador se subia manualmente. Habia tres scripts `run_*`, configuracion MinGW, cabeceras puente redundantes y `GameApp2.h` sin uso.

El cliente aceptaba IPv4:puerto y esperaba 5 segundos para conectar y 3 para el lobby. La LAN funcionaba segun la prueba del usuario. Los errores compartidos de Playit indicaban fallos de su API de control, pero no incluian la direccion publica y configuracion del tunel.

## Cambios

- Consulta API, alternativa `github.com/.../releases/latest/download/arena-update.json` y ultimo reintento API. Cada solicitud tiene timeout de 8 segundos; la UI limita el proceso de comprobacion a 50 segundos, incluyendo arranque y demoras del sistema.
- El manifiesto especifica version, ZIP, SHA256 y tamano. Se valida el repositorio fijado, ruta exacta, HTTPS, version y limites. La API sigue funcionando con releases anteriores sin manifiesto. No se usan tokens de jugadores ni se desactiva TLS.
- Tres intentos de descarga. Se conservan la validacion del ZIP, respaldo y rollback, y el numero de version se escribe al final. Se conservan configuracion del repositorio y mapas del usuario.
- Diagnostico mediante `Jugar.bat --diagnostico` en la instalacion, o `Diagnosticar.bat` en desarrollo. Reporte en `%LOCALAPPDATA%\ArenaColiseum\diagnostico.txt`, con archivos, Windows, PowerShell, DNS, GitHub, respuesta HTTPS de Playit y socket UDP local. No lee claves de Playit ni tokens de GitHub.
- Espera de conexion aumentada a 15 segundos y de lobby a 10, manteniendo la UI sin bloqueo. Esto permite mas retransmisiones; no arregla un agente offline o tunel mal configurado.
- Una compilacion en Actions produce ZIP, manifiesto, kit de reparacion e instalador. La release se mantiene como borrador hasta que todos los archivos se suben. Las ejecuciones de un mismo tag se serializan y una release publica no se sobrescribe.
- `Crear_Instalador.bat` verifica SHA256 y crea el instalador desde el ZIP. Lee su version del ZIP, independientemente de `version.txt` de la carpeta de desarrollo. `-DownloadLatest` permite usar el paquete publicado sin tener compilador instalado.
- Se mantienen los nombres y estructura admitidos por el actualizador 1.2.1. El manifiesto y kit de reparacion son assets separados de la release, no archivos nuevos dentro del ZIP del juego.
- El boton de publicacion del Admin solicita el mismo workflow de GitHub para el tag existente; muestra que la solicitud fue enviada, sin afirmar que ya se publico.

## Limpieza realizada

Eliminados `run_mingw.bat`, `run_release.bat`, `run_release_clean.bat`, `src/app/GameApp2.h`, `raylib.h` y `raymath.h` de la raiz, `compile_commands.json` generado y la carpeta generada `build-mingw`. Los scripts antiguos podian matar procesos o borrar builds enteros durante una compilacion normal. `Compilar.bat` ofrece un unico punto de entrada de desarrollo.

El preset publico usa MSVC. Se mantienen `src/raylib.h` y `src/raymath.h`, que incluyen las cabeceras generadas por CMake; son necesarias para el codigo. Se conservan fuentes, pruebas, recursos, mapa personalizado, reportes, datos de usuario y builds public/admin que se usan para verificar. No se elimina MSYS2 u otro software instalado fuera del proyecto. Los respaldos `.update-*` se conservan para recuperacion.

## Publicar cambios sin generar instaladores a mano

1. Editar y probar el juego.
2. Revisar `git status` y guardar en un commit los archivos que se desean publicar. Los archivos nuevos deben agregarse explicitamente. El publicador no agrega archivos privados o sin seguimiento automaticamente.
3. Ejecutar `Publicar_Version.bat` e indicar, por ejemplo, `1.2.3`. Tambien acepta `Publicar_Version.bat -Version 1.2.3`.
4. El script valida `main`, cambios pendientes en archivos seguidos, repositorio, version y tags; actualiza `version.txt`, crea commit/tag y envia rama y tag juntos a GitHub. Si la version ya esta guardada en un commit pero aun no tiene tag, tambien permite publicarla.
5. Ver [GitHub Actions](https://github.com/i7zYookO/ArenaColiseum/actions). Solo cuando el workflow termine correctamente aparecera la release publica con todos sus assets.
6. Los jugadores abren su acceso directo y reciben el ejecutable nuevo. No deben compilar, iniciar sesion en GitHub ni reinstalar cada version.

Si un push falla despues de crear el tag local, conservarlo y revisar `git status` y `git show vVERSION`. Una vez corregida la conexion, se puede repetir solo `git push --atomic origin main refs/tags/vVERSION`. No borrar ni mover tags que ya esten publicados. Si Actions falla, revisar su log y reejecutar el trabajo fallido; si se necesita corregir codigo, crear otra version.

Para generar localmente: `powershell -NoProfile -ExecutionPolicy Bypass -File tools/Publicar.ps1` compila, prueba y crea los paquetes. Luego `Crear_Instalador.bat` tarda unos segundos sin recompilar. Reutilizar un ZIP anterior crea un instalador de esa version anterior; nunca convierte cambios C++ nuevos en ejecutable por si solo.

## Recuperar la PC cuyo actualizador falla

Descargar `ArenaColiseum-reparar-updater.zip` de la release nueva, extraerlo y ejecutar `Reparar_Actualizacion.bat` con el juego cerrado. Usa la instalacion por defecto `%LOCALAPPDATA%\Programs\ArenaColiseum`. Si se instalo en otra ruta, arrastrar esa carpeta sobre el BAT. Usa el actualizador nuevo del kit para consultar GitHub y actualizar la instalacion existente, sin pasar por el instalador.

La reparacion necesita que la release nueva ya este publicada y que al menos una via HTTPS a GitHub funcione. Si la PC no puede resolver o alcanzar ningun endpoint, un script no puede garantizar la descarga: revisar el diagnostico de esa PC. Una version anterior cuyo actualizador no conecta tampoco puede descargar por si sola la correccion de ese mismo fallo.

Para obtener el diagnostico con el kit extraido:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Actualizar.ps1 -Diagnostico -Root "$env:LOCALAPPDATA\Programs\ArenaColiseum"
```

## Playit: configuracion y validacion pendientes

Configuracion esperada: **Custom UDP**, un puerto, sin Proxy Protocol, destino **127.0.0.1:7777** si Playit y el Host estan en la misma PC. Si el agente esta en otra PC, usar la IPv4 LAN del Host como destino. Crear la partida antes de intentar conectar.

La otra PC debe introducir **IPv4 publica:puerto externo asignado por Playit**. El puerto externo puede ser distinto de 7777. El campo del juego aun no resuelve dominios. Para obtener su IPv4:

```powershell
.\Diagnosticar.bat -PlayitEndpoint nombre-del-tunel:PUERTO
```

El diagnostico muestra las IPv4 resueltas. Un ping o `Test-NetConnection -Port` no comprueba el protocolo UDP del juego. Existe una sonda que entra a un lobby real usando el mismo cliente ENet:

```powershell
.\build-public\Release\ArenaNetTunnelTest.exe --probe IPv4_PUBLICA PUERTO_EXTERNO
```

Ejecutarla desde la red remota mientras el Host y el agente estan activos. Ocupa brevemente un lugar del lobby y se desconecta al terminar. No se distribuye en el paquete del jugador.

En esta sesion se verifico: el servicio Playit esta running, version 1.0.10, y su API respondio HTTP 404 en la raiz (demuestra respuesta HTTPS, no autenticacion ni estado del tunel). GitHub respondio correctamente. En ese momento no se confirmo un socket UDP 7777. La conexion por el tunel publico sigue pendiente de la direccion y configuracion reales; no se afirma que Playit haya quedado reparado.

## Compatibilidad

Objetivo: Windows 10/11 de 64 bits, Windows PowerShell 5.1 y OpenGL 3.3 con controlador de video del fabricante. Instalacion por usuario sin exigir el runtime de Visual C++ por separado (enlace estatico). CMake rechaza builds Windows de 32 bits. Inno Setup limita la instalacion a Windows 10+ compatible con x64.

No hay validacion real en ARM, Linux, macOS, Android o iOS. No se garantiza toda GPU antigua. La version del icono compara versiones publicadas, no examina la integridad completa del ejecutable en cada inicio. Las configuraciones de proxy, DNS, reloj/certificados y permisos de la PC se diagnostican por separado.

## Verificacion local

- Release 1.2.2 compilada con MSVC; CTest: 4/4 (loopback, tunel UDP simulado, actualizador y gameplay).
- Prueba de tunel: lobby, identidad y snapshot mediante reenvio UDP con puerto frontal distinto del puerto del Host.
- Actualizador: validacion, rechazo de rutas/paquetes inseguros, preservacion, rollback, fallback cuando la API devuelve 403, rechazo de manifiesto de otro repositorio y reintento de descarga.
- Codigo original del actualizador 1.2.1 acepto el ZIP 1.2.2 y reemplazo realmente el ejecutable en una instalacion de prueba; hash igual al binario nuevo y mapa conservado.
- Instalador 1.2.2 generado desde el ZIP en aproximadamente 3 segundos, sin ejecutar CMake.
- Regresion del Admin: compilacion y prueba de cinco slots, deshacer, guardar/recargar PNG y render de publicacion correctos.

La validacion local no sustituye una prueba entre dos PCs usando el tunel publico ni el diagnostico de la PC afectada. El resultado del workflow real se consulta en Actions.

## Resultado de publicacion verificado

La [ejecucion 34527382145](https://github.com/i7zYookO/ArenaColiseum/actions/runs/34527382145) termino correctamente en 3 minutos y 4 segundos. La [release v1.2.2](https://github.com/i7zYookO/ArenaColiseum/releases/tag/v1.2.2) es publica e incluye ZIP, instalador, manifiesto, SHA256 y kit de reparacion de 6 KB.

Se ejecuto el script original de una instalacion 1.2.1 aislada contra la release real. Descargo y aplico 1.2.2: el ejecutable cambio y su SHA256 coincide con el archivo extraido del ZIP descargado (`99C0EDA95E72113A69451EA366996BDCE4A3D0BCFCCDFDBC802BCE7C7BC2BFD3`). Tambien se forzo un fallo simulado de API y la via alternativa obtuvo el manifiesto real publicado y el hash correcto del ZIP. No se inicio el juego de esa copia ni se modifico la instalacion del usuario.

## Fuentes

- [Playit: comprobar bloqueo y DNS](https://playit.gg/support/is-playit-blocked/).
- [Playit: ejemplo oficial de tunel UDP](https://playit.gg/support/garrysmod-dedicated-server-windows/).
- [GitHub: limites REST por IP sin autenticacion](https://docs.github.com/en/rest/using-the-rest-api/rate-limits-for-the-rest-api).
- [Herramientas de windows-2022 en Actions, incluido Inno Setup](https://github.com/actions/runner-images/blob/main/images/windows/Windows2022-Readme.md).
