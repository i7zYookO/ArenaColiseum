# Jugar con amigos, cada quien desde su casa

Hasta 16 personas por sala. En Chaos los demás luchadores son bots hasta juntar 75, y en 1 contra 1 y 2 contra 2 juegan los que caben y los demás ven y se turnan. Se juega en Windows 10 u 11 y en celulares Android, todos en la misma sala.

## 1. Instalar (una vez cada quien)

**En PC:**

1. Descarga **[ArenaColiseum_Setup.exe](https://github.com/i7zYookO/ArenaColiseum/releases/latest/download/ArenaColiseum_Setup.exe)** y ábrelo.
2. Si Windows dice "Windows protegió su PC", es porque el instalador no está firmado. Revisa que lo bajaste de ese enlace y toca **Más información** y **Ejecutar de todas formas**.
3. Toca **Siguiente** hasta terminar. No pide administrador.

**En celular Android (7 o más nuevo):**

1. Desde el celular, descarga **[ArenaColiseum-Android.apk](https://github.com/i7zYookO/ArenaColiseum/releases/latest/download/ArenaColiseum-Android.apk)** y ábrelo.
2. Android pide permiso para instalar apps de tu navegador, porque no viene de Google Play. Revisa que lo bajaste de ese enlace, dale permiso y toca **Instalar**.

Después el juego se actualiza solo: si hay versión nueva, avisa al abrirlo, la instala y se vuelve a abrir. En el celular, Android puede pedirte confirmar la instalación.

## 2. Jugar

**Quien hace la sala (su equipo es el host; mejor si es una PC con buen internet):** **Jugar**, **Custom**, **Crear sala**, **Copiar** el código (por ejemplo `K7QM-3XTA`) y mándalo por WhatsApp o Discord. Cuando estén todos, **Empezar**.

**Los demás:** **Jugar**, **Custom**, pegar el código con Ctrl+V (o escribirlo; el guion se pone solo) y **Unirme**.

Debajo del mapa se ve la conexión: verde es buena, amarillo regular y rojo mala. Juega más fluido quien está por cable o cerca del módem.

La sala vive en la PC del host: si cierra el juego, se acaba la partida. Si Windows pregunta por el firewall al crear la sala, puedes darle Permitir.

## 3. ¿No conecta?

- Todos deben tener la **misma versión** (se ve abajo en el inicio).
- Prueben que **otra persona** haga la sala. Muchas veces basta con eso.
- Algunas redes (datos del celular, escuelas, algunos módems) no dejan entrar directo. Entonces usen el plan B.

### Plan B: Tailscale (gratis)

1. Todos instalan [Tailscale](https://tailscale.com/download) e inician sesión, cada quien con su cuenta.
2. El host comparte su PC desde la [consola de Tailscale](https://login.tailscale.com/admin/machines): los tres puntos de su PC, **Share**, y manda ese enlace a sus amigos, que lo aceptan.
3. El host crea la sala y manda la dirección que aparece junto al código, por ejemplo `100.101.102.103:7777`.
4. Los demás la escriben completa donde va el código.
5. Si aun así no entra, el host abre **Permitir red de casa** en el menú Inicio y acepta el aviso de Windows.
