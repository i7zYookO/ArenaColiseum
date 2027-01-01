# Arena Coliseum 6.0: versión final para itch.io

## Gráficos
- Todo el pixel art tiene el doble de píxeles: personajes, armas, poderes, jefes, cofres, mapas, fondos, escudos y letras. Las medidas del juego no cambian (una unidad = 2 píxeles; `src/royale/Layer.h`).
- En el teléfono la partida se pintaba a 480x270 y se estiraba a toda la pantalla; ahora se pinta al doble. La pantalla del teléfono trabaja a 1080 líneas con gráficos medios o automáticos, 720 con bajos y la de fábrica con altos. Solo quien elige "Bajos" a mano vuelve a la mitad de píxeles.

## Partida
- Primero se elige el modo en recuadros grandes. Chaos y Ranked Chaos siempre usan un mapa al azar.
- Los cofres ya no se rellenan cuando se cierra la zona; solo cae un cofre dorado dentro del círculo.
- Salen menos armas épicas y legendarias.
- Marcadores de kills: contador arriba, marca en la mira y una calavera donde cae tu rival.

## Rangos
- Ocho escudos nuevos sin picos. Hell es un escudo volcánico con fuego y lava; Heaven está entre nubes, con halo.
- Al subir, el escudo viejo se carga de luz, se rompe y cae el nuevo. Hell y Heaven tienen su propia escena.

## Música
- `media/musica/canciones.txt` dice qué canción suena, su autor y dónde: `archivo|titulo|autor|inicio, pelea o jefe|volumen`. Sin archivos suena la música sintetizada de siempre.
- Abajo sale un aviso chiquito con el título y el autor.

## Novedades sin reinstalar
- El juego lee al abrir la rama `novedades` del repositorio: `novedades.txt`, imágenes PNG y canciones OGG. Lo guarda para verlo también sin internet.
- La edición de administrador la escribe desde Inicio > Publicar: avisos (con imagen, fecha y otros idiomas), canciones y eventos de monedas x2 o x3. Usa git con la sesión de GitHub de esa computadora y nunca fuerza nada.
- Solo se aceptan PNG de hasta 3 MB y 2048 píxeles, y OGG de hasta 12 MB. Nunca programas.
- Pruebas: `ARENA_NOVEDADES` (otra dirección o una carpeta) y `ARENA_NOVEDADES_GIT` (otro repositorio).
