# Coliseo: diseño del modo principal

Pedido de YookO (30 dic 2026): battle royale 2D de sinergias, multijugador desde cualquier red, ~50 armas,
arenas grandes con altura y anchura, cofres, personajes pixel art animados y menús renovados.

## Reglas
- Hasta 12 peleadores: hasta 4 personas y el resto bots. Gana el último en pie; no hay reaparición.
- Todos empiezan con una pistola común y un salto. Dos ranuras de arma.
- Un cofre suelta un arma y ofrece 3 mejoras; una kill ofrece 3 mejoras de mejor rareza. Se elige con 1/2/3 sin pausar.
- Las mejoras se acumulan. Una pareja concreta activa un combo con un efecto nuevo, no solo más números.
- La zona se cierra por fases y daña a quien queda fuera.

## Decisiones técnicas
- C++/raylib/ENet se conservan; un cambio de motor no resuelve la conexión entre redes.
- `src/royale` es una simulación sin ventana ni red: se prueba jugando partidas completas de bots.
- El host decide daño, cofres, mejoras y muertes. Cada cliente predice solo su movimiento.
- Las balas viajan como evento de creación y de fin; el cliente las dibuja con la misma física.
- Mundo a 480x270 y menús a 640x360, que en 1080p escalan exactamente x4 y x3.
- Alternativas descartadas: ampliar el bucle de `GameApp_Playing` (4 jugadores y 4 armas fijas en red) y migrar a Unity.
- Endless y el editor siguen con su código anterior.
