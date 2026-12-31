# Arena Coliseum 4.0: diseño

Pedido de YookO (31 de diciembre de 2026). Objetivo: que la partida se entienda y
se disfrute (durar más, poder lootear, 2 o 3 luchadores por pantalla) y que haya
muchísimo más contenido. Lo que ya gustaba (eventos de la 3.3, pixel art) no se toca.

## Reglas
- Base: 200 de vida, 90 de escudo, escudo 20 % más grande, un dash que tarda 6 s.
  Los poderes acortan la espera o dan más cargas. Cámara 10 % más cerca; hay poderes que la alejan.
- Bots: "Reñida" es la misma de la 3.3 y ahora es la más difícil. "Media" falla más. "Fácil" es torpe a propósito.
- Todos, bots incluidos, empiezan solo con la pistola y los bots tardan en abrir su primer cofre.
- Cofre: trae UN poder ya decidido, que se ve al acercarse, y se queda quien lo abre. Al empezar
  cada cierre del círculo todos los cofres se vuelven a cerrar con algo nuevo.
- Elegir entre tres poderes: solo al matar jefes. Los de evento dan épicos y legendarios.
  Matar a un rival te da al azar uno de los poderes que llevaba.
- 2 armas y 3 espacios de extras (curas, granadas, movilidad) que se acumulan hasta 3.
- Deathmatch y Gun Game: 2 dashes rápidos, un salto más, 20 % más de velocidad, gancho sin límite y trampolines extra.

## Contenido
- 150 armas en 12 tipos, con cadencia, velocidad, alcance, daño y tamaño a la vista.
- 150 poderes en 6 tipos. Los nuevos son datos: cambios de estadística o reacciones
  (cuando disparas, pegas, matas, te pegan, saltas, recargas...) que hacen algo.
- 20 jefes nuevos y 10 de evento, cada uno con sus propios ataques.
- Eventos de clima, buenos y malos.
- 21 mapas; los anteriores crecen y los 10 nuevos son más grandes.
- 50 cabezas, 50 pechos y 50 piernas nuevas; espalda y estela. El color solo pinta el nombre.
- Locutores con voz (la de Windows, procesada) y música con más energía.

## Decisiones técnicas
- `Weapons.cpp`, `Perks.cpp`, `Creatures.cpp`: datos separados de las reglas.
- Armas, poderes y criaturas viajan con identificadores de un byte y se validan al leer.
- Posiciones de red en 16 bits con 1/8 de píxel: mapas de hasta 8000 px.
- El mapa se pinta por trozos de 512 px a medida que se ven, para que quepa en un teléfono.
- Protocolo 8: las versiones anteriores no entran a salas de la 4.0 y se les dice por qué.
