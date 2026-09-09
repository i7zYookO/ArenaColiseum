# Prueba multijugador por LAN / WLAN

El modo cooperativo usa **ENet sobre UDP** en el puerto **7777**. Dos equipos
conectados al mismo Wi-Fi ya forman una LAN; no hace falta contratar ni montar
un servidor en Internet.

## Prueba rapida en una sola computadora

1. Compila el juego y ejecuta `Probar_LAN_Local.bat`; abre dos instancias y,
   para MinGW, agrega automaticamente sus DLL al `PATH` de esas ventanas.
2. En la primera ventana: `Multijugador` -> escribe un nombre ->
   `Hostear Partida`.
3. En la segunda: `Multijugador` -> usa la IP `127.0.0.1` ->
   `Unirse a Partida`.
4. Comprueba que aparecen ambos nombres y pulsa `Iniciar Partida` en el host.
5. Alterna el foco entre ventanas. Cada jugador debe poder moverse, apuntar y
   disparar; los jugadores, bots, proyectiles, granadas, explosiones, salud y
   pickups se replican desde el host.

## Prueba entre dos equipos por Wi-Fi o cable

1. Usa exactamente la misma compilacion del juego en ambos equipos.
2. Conecta ambos al mismo router o punto de acceso. Si el router ofrece
   *AP isolation*, *client isolation* o *aislamiento de clientes*, desactivalo.
3. En el primer equipo elige `Multijugador` y `Hostear Partida`.
4. El instalador 1.1 configura el firewall. En una copia portable ejecuta
   `Configurar_Red.bat` una vez; limita UDP 7777 al juego y a la subred local.
5. Comparte la `IP Red local` que muestra el lobby (normalmente `192.168.x.x`,
   `10.x.x.x` o `172.16-31.x.x`).
6. En el segundo equipo escribe esa IP y elige `Unirse a Partida`.
7. Confirma que ambos nombres aparecen. Solo el host inicia la partida.

`Test-NetConnection -Port 7777` comprueba TCP, no UDP, por lo que un resultado
negativo de ese comando no diagnostica este juego.

## Prueba automatizada del transporte

La prueba abre un host y un cliente reales en `127.0.0.1` y verifica conexion,
lobby, inicio, input y un snapshot que contiene jugadores, bots y proyectiles.

Con MinGW/MSYS2:

```powershell
$arenaCompilerBin = 'C:\msys64\ucrt64\bin'
$env:Path = "$arenaCompilerBin;$env:Path"
cmake --preset mingw-release
cmake --build --preset mingw-release --target ArenaNetLoopbackTest
ctest --test-dir build-mingw -R net_loopback --output-on-failure
```

El resultado correcto termina con:

```text
OK: recorrido LAN loopback completo
```

## Alcance de esta primera version

- El host decide bots, danio, proyectiles, pickups y resultado de la partida.
- El cliente predice su propio movimiento para que la respuesta sea inmediata;
  el host limita correcciones anormales. Es apropiado para pruebas con amigos
  de confianza, no es todavia un sistema antitrampas para un servidor publico.
- Los snapshots se envian 20 veces por segundo y se interpolan entre recepciones.
- Para jugar desde redes distintas se recomienda una VPN de malla. Redireccionar
  **UDP 7777** también exige IP pública sin CGNAT y una regla de firewall pública
  adicional; `Configurar_Red.bat` se limita deliberadamente a la subred local.
  Eso queda fuera de la prueba LAN local.

Si no conecta, comprueba en este orden: misma version, misma red, IP correcta,
aislamiento Wi-Fi desactivado y `Configurar_Red.bat` ejecutado en el host.
