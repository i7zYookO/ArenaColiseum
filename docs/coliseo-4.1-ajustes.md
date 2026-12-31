# Arena Coliseum 4.1: ajustes

- Velocidad 1.35. Más bloques sólidos en todos los mapas (`ArenaRests.inc`). Las explosiones
  abren huecos más chicos, los bloques sólidos no se rompen y lo roto vuelve a los 9 s.
- La zona espera 60 s antes del primer círculo y 60 s después de cada uno.
- Chaos entra con 75 luchadores; se puede cambiar de 10 a 100.
- Equipos: rojos contra azules. Gana quien llega a la meta de kills o va arriba a los 7 minutos.
  En una sala, los amigos van todos juntos o repartidos.
- Al ganar: cámara lenta, logo, transición y tabla.
- Monedas: jugar 40, kill 15, jefe 60, ganar 200, top 3 100, top 10 50. Se pagan una vez,
  también al salir después de quedar eliminado. Sirven solo para atuendos.
- Protocolo 9: las versiones anteriores no entran a salas de la 4.1.

## Actualizaciones
- PC (jugador): mira la última versión pública de GitHub al abrir y se instala sola.
- Android: igual, con `Actualizador.java`. Android pide permiso la primera vez y solo acepta
  la misma firma. `TIENDA=1 armar.sh` hace una app sin actualizador, para Google Play.
- Administrador: no se publica; se reemplaza en su carpeta.

## Sonidos hechos con IA
Se hacen en GitHub Actions con `tools/voces_ia.py`; el juego solo lleva los archivos de sonido.
- Kokoro-82M, licencia Apache 2.0: voces base y público del estadio.
- Chatterbox Multilingual, licencia MIT: locutores.
Las voces de Windows de la 4.0 ya no se usan.
