# Coliseo: diseño del modo principal

Pedido de YookO (30 dic 2026): battle royale 2D de sinergias, multijugador desde cualquier red, ~50 armas,
arenas grandes con altura y anchura, cofres, personajes pixel art animados y menús renovados.

## Reglas
- Chaos: 75 luchadores de base (hasta 100), hasta 8 personas y el resto bots. Una sola vida extra y gana el último en pie. Los otros modos llegan a 30.
- Todos empiezan con una pistola común y un salto. Dos ranuras de arma.
- Un cofre suelta un arma y ofrece 3 mejoras; una kill ofrece 3 mejoras de mejor rareza. Se elige con 1/2/3 sin pausar.
- Las mejoras se acumulan. Una pareja concreta activa un combo con un efecto nuevo, no solo más números.
- La zona se cierra por fases y daña a quien queda fuera. En cada cierre puede caer el Coloso Ancestral, un jefe gigante que rompe el mapa.

## Decisiones técnicas
- C++/raylib/ENet se conservan; un cambio de motor no resuelve la conexión entre redes.
- `src/royale` es una simulación sin ventana ni red: se prueba jugando partidas completas de bots.
- El host decide daño, cofres, mejoras y muertes. Cada cliente predice solo su movimiento.
- Las balas viajan como evento de creación y de fin; el cliente las dibuja con la misma física.
- Mundo a 480x270 y menús a 640x360, que en 1080p escalan exactamente x4 y x3.
- Alternativas descartadas: ampliar el bucle de `GameApp_Playing` (4 jugadores y 4 armas fijas en red) y migrar a Unity.
- Endless y el editor siguen con su código anterior.

## Dónde está cada cosa
- `src/royale/Match|Bots|Arenas|Content`: reglas, rivales, mapas, armas, mejoras y combos.
- `src/royale/Session`: partida sin conexión, anfitrión o invitado con la misma interfaz. `src/net`: transporte ENet (protocolo 7).
- `src/royale/Art|Sfx|View|Ui`: dibujos, sonidos, cámara, marcadores y controles de menú, todo generado por código.
- `src/app/Coliseum`: menús, sala y pantalla de partida. `src/app/GameApp*`: modos clásicos y editor.

## Pruebas
- `ctest --test-dir <build> -j 6`: reglas, partidas de bots, red mala simulada y partidas completas de cuatro personas.
- `ArenaAppRegression` (requiere escritorio): recorre los menús con clics y deja capturas en `reports/screenshots`.
- Entre dos PCs: `ArenaSessionTest --serve 7777 60` en una y `ArenaSessionTest --play DIRECCION 7777 40` en la otra.
