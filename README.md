# Arena Coliseum

Juego de plataformas y combate en C++17, raylib y ENet. Versión 1.2.0.

- [Estado inicial](reports/01_estado_inicial.md)
- [Cambios y pruebas de 1.2.0](reports/02_estado_nueva_version.md)
- [Posibles mejoras y estrategia de sprites](reports/03_posibles_mejoras.md)
- [Guías de juego, GitHub, actualizaciones y Admin](reports/04_guias.md)
- [Guía para partidas por Internet y servidor gratuito](reports/05_servidor_publico_gratuito.md)

Compila con `cmake -S . -B build -DARENA_ADMIN=OFF` y `cmake --build build --config Release`. Ejecuta pruebas con `ctest --test-dir build -C Release --output-on-failure`.

Abre `Jugar.bat`. Para editar cosméticos, usa `Crear_Admin.bat`. Configura `update-config.json` con tu repositorio público antes de publicar el juego. `tools/Publicar.ps1` siempre genera paquetes sin herramientas Admin.
