# Instalar y compartir Arena Coliseum con amigos

Esta guía explica cómo generar una versión de Windows que puedas enviar a tus
amigos y cómo deben instalarla. El método recomendado es el instalador creado
con **Visual Studio/MSVC Release + Inno Setup**, porque contiene el ejecutable,
los sonidos, los accesos directos y el desinstalador.

Tus amigos **no necesitan** CMake, Visual Studio, MSYS2 ni el código fuente.
Solamente necesitan Windows de 64 bits y el archivo
`ArenaColiseum_Setup.exe` que tú vas a generar.

## 1. Requisitos únicamente en la computadora del desarrollador

Antes de crear el instalador, comprueba que tienes:

- Windows 10 u 11 de 64 bits.
- Visual Studio 2022 con la carga de trabajo **Desarrollo para el escritorio
  con C++**.
- CMake disponible desde una terminal.
- Inno Setup 6. El script lo busca en las ubicaciones de instalación normales.

Inno Setup puede obtenerse desde su sitio oficial:
`https://jrsoftware.org/isinfo.php`.

## 2. Generar una compilación Release actualizada

`Crear_Instalador.bat` recompila siempre la versión Release antes de empaquetar.
Así evita compartir por accidente un ejecutable anterior a los cambios de red.

Abre PowerShell o una terminal en la carpeta raíz del proyecto y ejecuta:

```powershell
cmake -S . -B build
cmake --build build --config Release --target ArenaColiseum
```

El resultado debe quedar en:

```text
build\Release\ArenaColiseum.exe
```

Ábrelo una vez y verifica que llegue al menú principal, que tenga sonido y que
puedas iniciar una partida individual. Después ciérralo antes de crear el
instalador.

## 3. Crear el instalador

Desde el Explorador de archivos, ejecuta:

```text
Crear_Instalador.bat
```

El proceso hace lo siguiente:

1. Configura CMake y recompila la versión Release actual.
2. Localiza Inno Setup 6.
3. Copia el juego, `Configurar_Red.bat`, los sonidos y las guías necesarias.
4. Genera un único instalador comprimido que configura el firewall al instalar.

Cuando termine correctamente encontrarás:

```text
installer_output\ArenaColiseum_Setup.exe
```

Ese es el archivo recomendado para compartir. No envíes toda la carpeta del
proyecto ni las carpetas `build` o `build-mingw`.

## 4. Verificar el archivo antes de enviarlo

Comprueba que el instalador exista y, opcionalmente, genera su huella SHA-256:

```powershell
Get-FileHash .\installer_output\ArenaColiseum_Setup.exe -Algorithm SHA256
```

Guarda o envía el valor mostrado junto con el instalador. Tu amigo puede
ejecutar el mismo comando sobre el archivo recibido y confirmar que ambos
valores sean idénticos. Esto permite detectar una descarga incompleta o un
archivo modificado.

Puedes compartir el instalador mediante una memoria USB, almacenamiento en la
nube o cualquier servicio que no modifique el archivo ejecutable. Para la
prueba todos deben recibir **exactamente el mismo instalador**.

## 5. Instalación en la computadora de un amigo

Tu amigo debe seguir estos pasos:

1. Descargar completamente `ArenaColiseum_Setup.exe`.
2. Si recibió una huella SHA-256, compararla antes de ejecutar el archivo.
3. Abrir el instalador.
4. Elegir la carpeta de destino o aceptar la sugerida.
5. Marcar **Crear acceso directo en el escritorio** si lo desea.
6. Terminar la instalación y abrir **Arena Coliseum**.

Windows solicita permiso de administrador durante la instalación para crear la
regla multijugador. La regla permite entrada únicamente a
`ArenaColiseum.exe`, por **UDP 7777**, desde la **subred local**. No publica el
juego en Internet y también funciona si Windows clasificó la Wi-Fi doméstica
como red pública.

Windows SmartScreen puede mostrar una advertencia porque es un programa nuevo
sin firma digital comercial. El amigo debe continuar solamente si recibió el
archivo directamente de ti y su huella coincide. Normalmente se hace desde
**Más información** y después **Ejecutar de todas formas**.

## 6. Comprobar la instalación

Antes de intentar el multijugador, verifica en cada computadora:

- El juego abre y muestra el menú principal.
- Los botones responden y se escucha el audio.
- En `Multijugador` se puede escribir un nombre y seleccionar un color.
- Todos tienen la misma versión del instalador.
- No se movió el ejecutable fuera de su carpeta de instalación.

Después continúa con
[02_JUGAR_PARTIDA_DE_PRUEBA_LAN.md](02_JUGAR_PARTIDA_DE_PRUEBA_LAN.md).

## 7. Alternativa portable sin instalador

Si necesitas una prueba rápida, puedes crear una carpeta portable que contenga
como mínimo:

```text
ArenaColiseum_Portable\
|-- ArenaColiseum.exe
|-- media\
|   `-- sfx\
|       `-- todos los archivos de audio del proyecto
|-- Configurar_Red.bat
|-- Probar_LAN_Local.bat
`-- 02_JUGAR_PARTIDA_DE_PRUEBA_LAN.md
```

Usa como ejecutable `build\Release\ArenaColiseum.exe`. Copia la carpeta
`media` completa y comprime `ArenaColiseum_Portable` en un ZIP. El amigo debe
extraer el ZIP antes de jugar; no debe ejecutar el juego desde dentro del ZIP.
En una versión portable, ejecuta `Configurar_Red.bat` una vez en cada PC que
pueda actuar como host y acepta el aviso de administrador.

No se recomienda compartir solamente
`build-mingw\ArenaColiseum.exe`: esa variante puede necesitar las DLL de
MSYS2. La compilación MSVC Release y el instalador evitan ese problema.

## 8. Publicar una versión nueva

Cuando cambies el código:

1. Recompila `ArenaColiseum` en Release.
2. Prueba el ejecutable nuevo.
3. Ejecuta nuevamente `Crear_Instalador.bat`.
4. Comparte el instalador nuevo con todos los participantes.
5. Pide que desinstalen o actualicen la versión anterior antes de la prueba.

No mezcles ejecutables de fechas distintas. El protocolo actual está diseñado
para que host y clientes usen la misma compilación.

## 9. Desinstalación

La versión instalada puede eliminarse desde:

```text
Configuración de Windows -> Aplicaciones -> Aplicaciones instaladas
```

Busca **Arena Coliseum** y elige **Desinstalar**. Si se creó un permiso manual
de firewall, también puede eliminarse después de terminar las pruebas.
