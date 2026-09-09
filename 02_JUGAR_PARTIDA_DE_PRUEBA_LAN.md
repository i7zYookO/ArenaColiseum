# Jugar una partida de prueba por LAN o Wi-Fi

Arena Coliseum utiliza **ENet sobre UDP** y escucha en el puerto **7777**. Una
red Wi-Fi doméstica también es una LAN, por lo que no necesitas contratar un
servidor: una computadora ejecuta el juego como host y las demás se conectan a
su dirección IPv4 local.

La prueba admite hasta cuatro jugadores: un host y hasta tres clientes.

## 1. Preparación de la red

Antes de abrir el juego, verifica lo siguiente:

- Todos instalaron exactamente la misma compilación de Arena Coliseum.
- Todas las computadoras están conectadas al mismo router por Wi-Fi o cable.
- No están usando una red Wi-Fi de invitados.
- El router no tiene activado **AP isolation**, **client isolation** o
  **aislamiento de clientes**.
- Si hay una VPN activa y no se utilizará para la prueba, conviene cerrarla
  para evitar que el juego muestre la dirección de un adaptador equivocado.
- Si Windows permite elegir, conviene marcar la red doméstica como **Privada**.
  No es obligatorio para la regla incluida con el juego.

Conviene usar como host la computadora conectada por cable o con la señal
Wi-Fi más estable. Si el host cierra el juego, la partida termina para todos.

## 2. Prueba preliminar en una sola computadora

Esta prueba confirma que el juego puede crear un host y un cliente antes de
involucrar el router o el firewall.

En la carpeta del proyecto o de la instalación ejecuta:

```text
Probar_LAN_Local.bat
```

Se abrirán dos ventanas. Después:

1. En la primera, selecciona `Multijugador`.
2. Escribe un nombre, selecciona un color y continúa.
3. Pulsa `Hostear Partida`.
4. En la segunda ventana entra también a `Multijugador`.
5. Usa `127.0.0.1` como IP y pulsa `Unirse a Partida`.
6. Comprueba que ambos nombres aparecen en el lobby.
7. Inicia la partida desde la ventana del host.

Para controlar ambos jugadores tendrás que alternar la ventana activa. Si esta
prueba funciona pero dos computadoras no se conectan, el problema está en la
red, la IP elegida o el firewall, no en el transporte interno del juego.

## 3. Crear la partida en la computadora host

En la computadora que alojará la partida:

1. Abre Arena Coliseum.
2. Selecciona `Multijugador`.
3. Escribe el nombre del jugador y elige un color.
4. Pulsa `Continuar`.
5. Pulsa `Hostear Partida`.
6. Mantén abierta la pantalla del lobby.
7. Anota la dirección mostrada como `IP Red local`.

Una dirección doméstica normalmente comienza con uno de estos rangos:

```text
192.168.x.x
10.x.x.x
172.16.x.x a 172.31.x.x
```

No compartas `127.0.0.1`: esa dirección solo funciona dentro de la misma
computadora.

Si el juego muestra una dirección dudosa, abre PowerShell en el host y usa:

```powershell
ipconfig
```

Busca el adaptador que realmente estés usando, por ejemplo **Adaptador de LAN
inalámbrica Wi-Fi**, y comparte su campo **Dirección IPv4**. Ignora adaptadores
desconectados y direcciones de VPN si la partida no usará esa VPN.

## 4. Conectar las computadoras cliente

En cada computadora invitada:

1. Abre Arena Coliseum.
2. Selecciona `Multijugador`.
3. Escribe un nombre diferente y selecciona un color.
4. Pulsa `Continuar`.
5. En `IPv4 del Host`, escribe la dirección local que compartió el host, por
   ejemplo `192.168.1.25`. El campo inicia vacío para evitar usar por accidente
   `127.0.0.1`, que siempre apunta al propio cliente.
6. Pulsa `Unirse a Partida`.
7. Espera hasta que el nombre del jugador aparezca en el lobby del host.

Repite el proceso para un máximo de tres clientes. Solamente el host puede
pulsar `Iniciar Partida`.

## 5. Permiso de Firewall de Windows

El instalador 1.1 o posterior crea automáticamente la regla necesaria. Si usas
la versión portable, si instalaste una versión anterior o si moviste el `.exe`,
ejecuta una vez:

```text
Configurar_Red.bat
```

Acepta la confirmación de administrador. El script crea una regla de entrada
para el programa exacto, protocolo **UDP**, puerto local **7777** y origen
**LocalSubnet**. Esto permite jugar aunque Windows haya clasificado la red como
Pública, sin aceptar conexiones que vengan de fuera de la subred local.

La regla solo es imprescindible en la computadora host. Conviene configurarla
en todas si cualquiera puede crear partidas. Para eliminarla manualmente abre
PowerShell como administrador y ejecuta:

```powershell
Remove-NetFirewallRule -DisplayName "ArenaColiseum-LAN-UDP-7777"
```

No configures redirección de puertos en el router para una prueba dentro de la
misma casa.

## 6. Guion recomendado para la partida de prueba

Una vez conectados todos los jugadores, el host pulsa `Iniciar Partida`. El
modo LAN de esta versión utiliza el mapa incorporado inicial y dificultad
media para asegurar que todos tengan exactamente los mismos datos.

Comprueben estas funciones en orden:

| Prueba | Acción | Resultado esperado |
|---|---|---|
| Lobby | Entrar con dos nombres y colores distintos | Ambos aparecen en todas las pantallas de lobby |
| Movimiento | Caminar y saltar con cada jugador | Los demás ven su posición y animación sin saltos grandes |
| Identidad | Acercar los personajes | Cada jugador remoto muestra su color, nombre y barra de vida |
| Rifle | Seleccionar `1` y disparar | Los proyectiles dañan bots para todos |
| Sniper | Seleccionar `2` y disparar | El arma y su proyectil se replican |
| Shotgun | Seleccionar `3` y disparar | Se ven los múltiples perdigones y el daño |
| Launcher | Seleccionar `4` y disparar | La granada y explosión aparecen para todos |
| Escudo | Mantener clic derecho | Los demás ven el escudo y este bloquea disparos enemigos |
| Pickups | Recoger una curación después de recibir daño | El pickup desaparece y la salud actualizada se replica |
| Chat | Pulsar `T`, escribir y enviar con Enter | El mensaje aparece en las demás computadoras |
| Fin | Eliminar todos los bots | Todos reciben el mismo resultado de victoria |
| Salida | Pulsar `Esc` | El jugador sale sin dejar una ranura fantasma |

Los controles principales son:

```text
A / D       Moverse
W / Espacio Saltar
Shift       Dash
Ratón       Apuntar
Clic izq.   Disparar
Clic der.   Escudo
1, 2, 3, 4 Cambiar arma
R           Recargar
T           Chat
Esc         Salir o cancelar el chat
```

## 7. Cómo diagnosticar una conexión fallida

Revisa estos puntos en el orden indicado:

1. **Misma versión:** vuelve a instalar el mismo archivo
   `ArenaColiseum_Setup.exe` en todos los equipos.
2. **IP correcta:** confirma con `ipconfig` la IPv4 del adaptador Wi-Fi o
   Ethernet del host.
3. **Misma red:** evita Wi-Fi de invitados y conexiones móviles separadas.
4. **Aislamiento del router:** desactiva AP/client isolation.
5. **Firewall:** ejecuta `Configurar_Red.bat` en el host o reinstala la versión
   1.1 o posterior para regenerar la regla UDP.
6. **Puerto ocupado:** cierra otras instancias que estén actuando como host.
7. **VPN o adaptadores virtuales:** ciérralos temporalmente o usa de forma
   consciente la IPv4 virtual que compartan todos los jugadores.

Para saber si otro proceso está usando el puerto del host puedes ejecutar:

```powershell
Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue
```

`Test-NetConnection -Port 7777` prueba TCP, pero Arena Coliseum utiliza UDP;
por eso un resultado negativo de ese comando no demuestra que el juego esté
bloqueado.

Un `ping` a la IP del host puede ayudar a confirmar que ambos equipos se ven,
pero algunos firewalls bloquean ICMP. Un ping fallido tampoco es una prueba
definitiva.

## 8. Jugar desde casas o redes diferentes

La conexión directa implementada está pensada para LAN/WLAN. Si los jugadores
están en redes diferentes, necesitan una de estas soluciones:

- Una VPN de malla que coloque a todos en la misma red virtual. El cliente debe
  escribir la IPv4 virtual del host. Es la opción recomendada.
- Una configuración avanzada con IP pública, redirección manual de **UDP 7777**
  y una regla de firewall adicional limitada a las IP remotas de confianza.
  `Configurar_Red.bat` no abre tráfico público: deliberadamente solo acepta la
  subred local. La redirección tampoco funcionará si el proveedor usa CGNAT.

Para una primera prueba usa una VPN de malla, porque evita exponer el juego y
modificar el router. Esto sigue siendo una sesión entre amigos de confianza;
todavía no hay servidor público, autenticación ni sistema antitrampas completo.

## 9. Datos que conviene registrar durante la prueba

Si encuentran un problema, anoten:

- Cuántos jugadores estaban conectados.
- Quién era el host.
- Si usaban Wi-Fi, cable o una red virtual.
- En qué acción apareció el fallo.
- Si afectó a todos o solamente a un cliente.
- Si el lobby seguía conectado.
- Una captura de pantalla y la hora aproximada.

Con esa información será más fácil reproducir y corregir cualquier error de
sincronización.
