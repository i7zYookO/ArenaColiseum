# Guía para partidas por Internet con servidor gratuito

Fecha de revisión: 10 de septiembre de 2026.

## Estado actual del juego

Arena Coliseum usa ENet sobre UDP y escucha en el puerto `7777`. El jugador que pulsa **Host** ejecuta simultáneamente la partida, la IA y el transporte de red. Los demás jugadores se conectan directamente a ese equipo.

La pantalla actual acepta solamente una IPv4 numérica y siempre usa el puerto `7777`. Esto funciona en LAN, Hamachi o Tailscale, pero todavía no permite escribir direcciones como `servidor.example.com:42001`. Tampoco existe aún un ejecutable `ArenaColiseumServer` que pueda correr sin ventana en Linux.

## Recomendación

Conviene avanzar en dos etapas:

1. **Partidas públicas de prueba:** usar un túnel UDP de Playit. El anfitrión mantiene el juego abierto en su PC, pero los invitados se conectan mediante una dirección pública y no necesitan instalar Playit ni abrir puertos en su router.
2. **Servidor permanente:** separar la simulación en un servidor dedicado y desplegarlo en una VM Always Free de Oracle Cloud. Así las partidas no dependen de que el anfitrión abra el juego.

Playit declara un nivel gratuito, permite publicar servidores desde el propio equipo sin redirección de puertos y admite túneles UDP personalizados. Oracle ofrece recursos Compute Always Free en la región principal de la cuenta, aunque puede no haber capacidad disponible y las instancias inactivas pueden ser recuperadas.

## Etapa 1: Playit, la opción inmediata

### Cambio pequeño que necesita el juego

Antes de usar el túnel hay que ampliar el campo de conexión para aceptar:

```text
IPv4
IPv4:puerto
nombre-dns:puerto
```

Ejemplos:

```text
192.168.1.25
147.185.221.20:42001
arena-coliseum.gl.at.ply.gg:42001
```

Los cambios se concentran en:

- `src/app/GameApp.cpp`: separar dirección y puerto al pulsar **Unirse**.
- `src/net/NetClient.cpp`: recibir el puerto elegido y resolver DNS cuando no sea una IPv4.
- `src/app/GameApp_Render.cpp`: cambiar la etiqueta de `IPv4 del Host` a `Servidor` y mostrar el formato `dirección:puerto`.
- Pruebas: conservar el caso IPv4 existente y añadir dirección con puerto, puerto inválido y nombre DNS.

Para la primera prueba basta admitir `IPv4:puerto`, porque Playit muestra también una dirección numérica compartida. Resolver DNS debe hacerse sin bloquear la ventana del juego.

### Configuración de Playit

1. Crea una cuenta gratuita en [playit.gg](https://playit.gg/) y descarga el agente para Windows desde su sitio oficial.
2. Ejecuta el agente en el mismo equipo que alojará Arena Coliseum y vincúlalo a la cuenta.
3. En el panel de Playit crea un túnel **Custom UDP**.
4. Configura el destino local como `127.0.0.1:7777`.
5. Deja **Proxy Protocol desactivado**. ENet espera sus propios paquetes y no entiende una cabecera Proxy Protocol añadida al datagrama.
6. Guarda la dirección pública asignada. Normalmente tendrá una IP o dominio y un puerto diferente de `7777`.
7. Mantén el agente de Playit ejecutándose.
8. Abre Arena Coliseum y crea la partida con **Online → Host**.
9. Los invitados abren **Online → Unirse** y escriben la dirección pública completa de Playit.

Solo el anfitrión instala el agente. Su PC y su partida deben permanecer encendidos. El túnel evita CGNAT y no revela directamente la IP doméstica, pero añade un salto de red; conviene elegir la región de Playit con menor latencia.

### Prueba mínima

1. Conecta un jugador desde otra red, por ejemplo mediante datos móviles o desde otra vivienda. Probar desde la misma red no demuestra que el túnel público funciona.
2. Comprueba entrada al lobby, inicio de partida, chat, movimiento y desconexión.
3. Verifica disparos y escudos en ambos sentidos durante varios minutos.
4. Cierra el agente de Playit y confirma que una conexión nueva falla de forma clara.
5. Vuelve a abrirlo y confirma que recupera el túnel asignado.

## Alternativa sin cambiar código: Tailscale

Tailscale sirve para pruebas privadas de hasta seis usuarios en su plan Personal gratuito. No crea un servidor público anónimo: cada participante instala Tailscale e inicia sesión o acepta una invitación para la máquina compartida.

1. Instala Tailscale en el equipo anfitrión y en los equipos invitados.
2. Añade los equipos a la misma red de Tailscale o comparte la máquina anfitriona.
3. Copia la IPv4 `100.x.y.z` del anfitrión.
4. Permite UDP 7777 desde el rango de Tailscale en el Firewall de Windows. En PowerShell como administrador, ajustando la ruta del ejecutable:

```powershell
New-NetFirewallRule `
  -DisplayName "ArenaColiseum-Tailscale-UDP-7777" `
  -Direction Inbound -Action Allow -Protocol UDP -LocalPort 7777 `
  -RemoteAddress 100.64.0.0/10 `
  -Program "$env:LOCALAPPDATA\Programs\ArenaColiseum\ArenaColiseum.exe"
```

5. El anfitrión crea la partida y los invitados escriben la IPv4 `100.x.y.z`.

Esta ruta funciona con la interfaz actual porque conserva UDP 7777 y entrega una IPv4 numérica. Es apropiada para el equipo de pruebas, no para una comunidad abierta.

## Etapa 2: servidor dedicado permanente

Abrir una VM no basta con copiar el ejecutable actual: el host, la simulación y el renderizado todavía viven juntos. Primero hay que crear un servidor sin raylib ni ventana.

### Trabajo necesario en el código

1. Extraer de `GameApp` una clase de simulación compartida, por ejemplo `GameSession`, que contenga mapa, jugadores, bots, proyectiles, daño, escudos y reglas de victoria.
2. Hacer que el servidor sea la autoridad de posiciones, munición, recargas, impactos, recogidas y explosiones. Los clientes deben enviar intención de movimiento/disparo, no resultados aceptados directamente.
3. Adaptar los slots: el servidor dedicado no ocupa el slot del jugador anfitrión.
4. Sustituir el botón **Iniciar partida** del host por una regla configurable: inicio automático al alcanzar un mínimo, jugadores listos o comando administrativo.
5. Crear el objetivo CMake `ArenaColiseumServer`, dependiente de ENet y la lógica del mundo, sin raylib, audio ni editor Admin.
6. Añadir argumentos como:

```text
ArenaColiseumServer --port 7777 --map endless --difficulty normal --max-players 4
```

7. Agregar cierre ordenado, registro de eventos, límite de paquetes, timeout, lista de bloqueo y métricas básicas.
8. Probar un servidor y varios clientes reales, pérdida de paquetes, reconexión, versiones incompatibles y reinicio del proceso.

### Despliegue sugerido en Oracle Cloud Always Free

Cuando exista `ArenaColiseumServer` para Linux:

1. Crea una cuenta de Oracle Cloud y elige una región cercana a la mayoría de los jugadores.
2. Crea una instancia marcada **Always Free eligible**. Una VM AMD `VM.Standard.E2.1.Micro` simplifica la compatibilidad x64; Ampere A1 ofrece más recursos gratuitos, pero exige compilar para ARM64.
3. Usa Ubuntu y asigna una IPv4 pública.
4. Crea un **Network Security Group** para la instancia.
5. Añade una regla de entrada stateful:

```text
Origen:      0.0.0.0/0
Protocolo:   UDP
Puerto:      7777
```

6. Limita SSH TCP 22 a tu propia IP, no a todo Internet.
7. En Ubuntu permite el puerto local:

```bash
sudo ufw allow 7777/udp
sudo ufw enable
```

8. Clona el repositorio, compila el objetivo de servidor e instala el binario en `/opt/arena-coliseum`.
9. Ejecuta el servidor mediante `systemd` para que arranque tras reinicios:

```ini
[Unit]
Description=Arena Coliseum Server
After=network-online.target

[Service]
WorkingDirectory=/opt/arena-coliseum
ExecStart=/opt/arena-coliseum/ArenaColiseumServer --port 7777 --map endless --difficulty normal --max-players 4
Restart=on-failure
RestartSec=3
User=arena

[Install]
WantedBy=multi-user.target
```

10. Los jugadores se conectan a `IP_PUBLICA:7777` desde **Online → Unirse**.

Oracle recomienda Network Security Groups para controlar tráfico a nivel de paquete. Hay que abrir UDP 7777 tanto en Oracle como en el firewall del sistema operativo. Las instancias Always Free pueden sufrir falta de capacidad al crearlas y Oracle documenta recuperación de instancias consideradas inactivas; conviene conservar scripts de despliegue y copias de configuración.

## Actualización del servidor

El servidor dedicado debe usar la misma versión de protocolo que los clientes. Una publicación futura debería producir dos archivos:

```text
ArenaColiseum-win-x64.zip
ArenaColiseum-server-linux-x64.tar.gz
```

Un despliegue seguro debe:

1. Descargar una release marcada y verificar SHA-256.
2. Detener nuevas conexiones.
3. Avisar y cerrar la partida activa.
4. Sustituir el binario.
5. Reiniciar mediante `systemd`.
6. Ejecutar una comprobación de salud UDP y revertir si el proceso no inicia.

No conviene actualizar el servidor automáticamente en mitad de una partida.

## Decisión práctica

Para las siguientes pruebas por Internet, la mejor relación entre esfuerzo y resultado es **Playit + soporte `dirección:puerto`**. Permite validar latencia, estabilidad y comportamiento con CGNAT antes de invertir trabajo en el servidor dedicado.

Cuando haya una comunidad o se necesiten salas disponibles todo el día, el siguiente proyecto debe ser `ArenaColiseumServer` en Oracle Cloud. Ese cambio también debe completar la autoridad del servidor para reducir trampas y desincronizaciones.

## Fuentes oficiales

- [Playit: funcionamiento, nivel gratuito y túneles personalizados](https://playit.gg/)
- [Playit: documentación de Proxy Protocol](https://playit.gg/support/what-is-proxy-protocol/)
- [Tailscale: plan Personal gratuito](https://tailscale.com/docs/account/manage-plans/free-plans-discounts)
- [Tailscale: compartir una máquina con otros usuarios](https://tailscale.com/kb/1084/sharing)
- [Oracle Cloud: recursos Always Free](https://docs.oracle.com/en-us/iaas/Content/FreeTier/freetier_topic-Always_Free_Resources.htm)
- [Oracle Cloud: Security Lists y recomendación de Network Security Groups](https://docs.oracle.com/en-us/iaas/Content/Network/Concepts/securitylists.htm)
