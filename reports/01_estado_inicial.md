# Estado inicial — 9 de septiembre de 2026

Proyecto: Arena Coliseum, C++17, raylib 5.5, ENet, CMake e instalador Inno Setup 1.1. Esta carpeta no tiene .git ni remoto configurado.

## Online
- Lobby LAN de hasta 4 jugadores, nombres, colores, chat y snapshots a 20 Hz; prueba ENet local existente.
- Movimiento predicho/reportado por cada cliente; combate y bots simulados por el host. No es todavía un servidor competitivo resistente a trampas.
- Proyectiles identifican jugador/bot pero no propietario: los de jugadores solamente golpean bots. Falta PvP.
- Escudo local direccional, remoto omnidireccional; regeneraciones diferentes y sin energía/cooldown en snapshots.
- Granadas no conservan propietario; explosiones dañan bots y solo empujan al jugador local.
- ESC abandona directamente la sesión. Abrir chat detiene la simulación en el host.
- La partida online conserva reglas cooperativas: termina al eliminar bots o morir todos los jugadores.

## Interfaz y contenido
- Lienzo fijo de 320x180 con botones y textos en coordenadas fijas, algunas superposiciones en dificultad, importación y editor.
- Endless como botón principal; sin opciones persistentes de UI/audio.
- Sprites de personajes y armas generados mediante código; editor de mapas existente, sin editor cosmético.
- Endless extiende columnas; el bucle de plataformas limita su anchura y puede saltar columnas de suelo al extender filas por adelantado.
- Bots persiguen horizontalmente, saltan obstáculos y comprueban algunos precipicios, sin selección de escalones hacia plataformas superiores.

## Distribución y verificación inicial
- Distribución manual por instalador; Jugar.bat abre directamente el ejecutable. Sin versión compartida ni actualizador.
- No se modifica ni publica nada en GitHub en esta revisión inicial.
- Se inspeccionó el código; todavía no se ha compilado ni ejecutado la nueva revisión. Resultados de pruebas irán en el reporte posterior.
