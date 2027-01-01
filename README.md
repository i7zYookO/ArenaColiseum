# Arena Coliseum

Battle royale 2D en C++17, raylib y ENet: 150 armas, 150 poderes, 30 combos, 21 arenas grandes y 5 chicas. Siete modos, contra bots o hasta 16 personas en línea con un código de sala: **Chaos** (battle royale de 50 luchadores con 23 jefes, 15 jefes de evento gigantes, 41 eventos más uno propio de cada mapa, locutores y bloques que se rompen), **Ranked Chaos** (100 luchadores en la versión gigante de cada mapa, con rangos de Iron a Heaven), **Deathmatch** (cualquier arma, balas infinitas), **Equipos** (rojos contra azules) y **Gun Game** (otra arma y otro poder por cada kill), **1 contra 1** y **2 contra 2** (en las arenas chicas). Más de 150 piezas de ropa, cosas para la espalda y estelas que se ganan jugando, creador de sprites y editor de arenas. La edición de administrador (`Crear_Admin.bat`) agrega el Modo de prueba. Para jugar con amigos: [JUGAR_CON_AMIGOS.md](JUGAR_CON_AMIGOS.md). Diseño: [docs/coliseo-diseno.md](docs/coliseo-diseno.md). La versión del código está en `version.txt`; la versión distribuida está en GitHub Releases.

- [Estado inicial](reports/01_estado_inicial.md)
- [Cambios y pruebas de 1.2.0](reports/02_estado_nueva_version.md)
- [Posibles mejoras y estrategia de sprites](reports/03_posibles_mejoras.md)
- [Guías de juego, GitHub, actualizaciones y Admin](reports/04_guias.md)
- [Guía para partidas por Internet y servidor gratuito](reports/05_servidor_publico_gratuito.md)
- [Actualización, instalación y diagnóstico de Playit](reports/06_distribucion_y_diagnostico.md)

Compila con `cmake -S . -B build -DARENA_ADMIN=OFF` y `cmake --build build --config Release`. Ejecuta pruebas con `ctest --test-dir build -C Release --output-on-failure`.

Abre `Jugar.bat`. Para editar cosméticos, usa `Crear_Admin.bat`. Configura `update-config.json` con tu repositorio público antes de publicar el juego. `tools/Publicar.ps1` siempre genera paquetes sin herramientas Admin.

`Compilar.bat` compila para desarrollo. `Publicar_Version.bat` sube una nueva versión desde cambios guardados en Git; GitHub Actions compila, prueba y genera el ZIP y el instalador. `Crear_Instalador.bat` reutiliza el ZIP verificado de `release_output` sin recompilar; con `-DownloadLatest` descarga el último paquete público. `Actualizar.ps1` actualiza jugadores; no publica código.

Compatibilidad objetivo: Windows 10/11 de 64 bits, PowerShell 5.1 y gráficos OpenGL 3.3. No requiere Git, GitHub CLI ni compilador en la PC del jugador. Otras plataformas requieren builds y pruebas específicos.
