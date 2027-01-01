# Arena Coliseum 5.0

- **Chaos** es de 50 luchadores. Solo la edición de administrador cambia el número.
- **Ranked Chaos:** 100 luchadores en la versión gigante de cada mapa (de dos a tres veces más grande). Rangos Iron, Copper, Silver, Gold, Platinum y Diamond (1, 2 y 3), de 100 puntos cada uno. Desde 1800 puntos: Hell, y los 10 primeros de la tabla, Heaven. Los bots mejoran con los puntos. La tabla de ahora es de práctica, con rivales simulados; la de verdad necesita el servidor público. Salirse cuenta como perder.
- **Entrada:** los luchadores caen a su lugar y luego 3, 2, 1. En salas y servidor pasa al mismo tiempo para todos (protocolo 12: todos necesitan la 5.0).
- **Evento único de cada mapa** (`MapEvents.cpp`): 21. Es el segundo evento de la partida y después uno de cada cuatro.
- **Jefes de evento:** La Parca, Hidra Venenosa, Meca Emperador y Ballena Estelar. Son 15.
- **Proyectiles que persiguen:** solo las armas legendarias. Los poderes que lo daban hacen otra cosa.
- **Escudo:** 250 de vida a la vista, un cuarto más ancho y 20 % más lejos.
- Un arma sin balas se puede elegir y cambiar. El gancho se agarra de las plataformas que se atraviesan. Hay más vendas.
- **Bots:** no repiten el mismo salto entre dos plataformas.
- **Estelas:** 10 nuevas. El dibujo propio pide el taller, 5000 monedas; los dibujos ya guardados se conservan. La edición de administrador lo tiene gratis.
- **Voces:** `tools/voces_ia.py` solo hace las líneas que no tienen sonido. Para repetir una, borra su `.ogg`.
- Pruebas: `ArenaRoyaleTest nuevo`, `ranked`, `vaiven`, `enlaces`; `ArenaAppRegression nuevo`.
