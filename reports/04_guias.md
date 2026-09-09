# Guías: jugar, GitHub, actualizaciones y Admin

## 1. Probar esta versión

Versión: **1.2.0**, protocolo online **2**. Anfitrión y clientes deben usar la nueva versión. Para esta primera migración desde 1.1 sí hace falta entregar el nuevo instalador o ZIP una vez: el ejecutable anterior no tiene actualizador.

- En esta carpeta de desarrollo: `Jugar.bat` abre `build/Release/ArenaColiseum.exe` si ya está compilado.
- Para compilar la edición pública: `cmake -S . -B build -DARENA_ADMIN=OFF`, después `cmake --build build --config Release`.
- En una instalación o ZIP extraído: abre siempre `Jugar.bat` o el acceso directo del nuevo instalador. Así se comprueba GitHub **antes de abrir** el juego.
- `Play` lleva a `Map` o `Modo Endless`; después se elige dificultad.
- `Opciones`, desde el menú principal o con ESC en partida, permite ajustar UI/botones/HUD entre 75% y 115%, música y SFX en pasos de 5%.
- En local, opciones pausa la partida. En online continúa el mundo, con controles de combate bloqueados mientras tienes opciones abiertas. “Menú principal” abandona la sesión.
- Las preferencias se guardan en `%LOCALAPPDATA%/ArenaColiseum/settings.txt`.

### Comprobar el combate online

Usa la guía LAN existente para conectar dos equipos. El host conserva las reglas cooperativas con **fuego entre jugadores activado**. Rifle, francotirador, escopeta y lanzagranadas pueden dañar a los otros jugadores. Los disparos no dañan a su propietario; las explosiones propias mantienen la excepción de daño para rocket jump.

Prueba host → cliente, cliente → host y, con tres participantes, cliente → cliente. Con escudo levantado y apuntando al atacante, el impacto consume escudo; por detrás llega al cuerpo. La energía máxima es 100; al romperse, el escudo tarda 30 segundos en volver. Sin romperse, regenera 2 puntos/segundo después de 15 segundos sin recibir daño. Observa la energía en el HUD del afectado. Las granadas detonan en terreno, rivales, escudos o al terminar su temporizador.

## 2. Crear el repositorio público

Repositorio público configurado: `i7zYookO/ArenaColiseum`. La copia local usa `origin` y la rama `main`; GitHub CLI quedó autenticado mediante el almacén seguro de Windows. Las credenciales no se guardan en el juego ni en el repositorio.

Edita `update-config.json` en la raíz. Sustituye el ejemplo por el propietario y nombre reales:

```json
{
  "repository": "TU_USUARIO/ArenaColiseum",
  "asset": "ArenaColiseum-win-x64.zip"
}
```

Instala Git y GitHub CLI si no los tienes. La autenticación debe hacerse en tu propia ventana del navegador/terminal:

```powershell
gh auth login
gh auth setup-git
```

`gh auth login` autentica tu equipo para operaciones de autor. No copies el token al juego ni al repositorio. Los jugadores consultan y descargan releases públicas sin ese token. [Manual oficial de autenticación](https://cli.github.com/manual/gh_auth_login).

En una terminal situada en esta carpeta:

```powershell
git init -b main
git add .
git status
git commit -m "Arena Coliseum 1.2.0"
git remote add origin https://github.com/TU_USUARIO/ArenaColiseum.git
git push -u origin main
```

Revisa `git status` antes del commit. `.gitignore` excluye compilaciones, instaladores, cachés y archivos de entorno. Se suben fuentes, recursos, pruebas y scripts; el ejecutable compilado se distribuye como archivo adjunto de una release. [Guía oficial para subir código local](https://docs.github.com/en/migrations/importing-source-code/using-the-command-line-to-import-source-code/adding-locally-hosted-code-to-github).

## 3. Publicar una versión

### Opción recomendada: GitHub Actions

Está preparado `.github/workflows/release.yml`. Cada etiqueta `v*` construye en Windows, ejecuta las pruebas automáticas y publica un ZIP de la edición pública. El workflow usa el token temporal de GitHub, sin incluir credenciales en el juego.

Para la primera versión:

```powershell
git tag v1.2.0
git push origin v1.2.0
```

Abre la pestaña **Actions** para ver la compilación. Al terminar, **Releases** debe mostrar el ZIP público y `SHA256SUMS.txt`. La release `v1.2.0` también contiene `ArenaColiseum_Setup.exe` como instalador inicial para jugadores nuevos; ese instalador consulta la release más reciente al arrancar. Si Actions está deshabilitado en tu cuenta/repositorio, actívalo allí. El tag debe coincidir con `version.txt`.

Para la siguiente versión: modifica `version.txt` a `1.2.1`, confirma los cambios y envía `main`; después crea y envía `v1.2.1`. El instalador toma su versión del mismo archivo. No reutilices un tag existente para otro binario.

### Alternativa: publicación local / Admin

“Admin → Release → Compilar ZIP público” ejecuta `tools/Publicar.ps1`. Siempre configura `ARENA_ADMIN=OFF` en `build-public`, compila, prueba y genera `release_output/ArenaColiseum-win-x64.zip`. Los logs quedan en `%LOCALAPPDATA%/ArenaColiseum/publish.log`.

Desde terminal, preparar sin subir:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/Publicar.ps1
```

“Subir release a GitHub” añade `-Publish`. Requiere que `update-config.json` esté configurado, `gh auth login` esté completado y el tag de la versión ya exista en GitHub. El comando utiliza `--verify-tag` y falla si no existe. [Manual oficial de creación de releases](https://cli.github.com/manual/gh_release_create).

**Elige una sola vía para cada tag.** Si Actions ya crea las releases al enviar etiquetas, no pulses también “Subir”: esa release ya existirá. Para usar publicación local, deshabilita el workflow automático primero. También puedes subir el ZIP manualmente desde la página de creación de releases.

## 4. Cómo funciona la actualización

El launcher consulta la última release estable mediante la API de GitHub, compara `MAJOR.MINOR.PATCH` y descarga únicamente el ZIP configurado si su versión es superior. GitHub proporciona los metadatos de release y el digest SHA-256 del archivo adjunto. El actualizador exige ese digest y comprueba la descarga contra él. [API de releases](https://docs.github.com/en/rest/releases/releases), [API de archivos adjuntos](https://docs.github.com/en/rest/releases/assets).

La descarga se extrae en staging, se validan rutas, archivos obligatorios, versión y marcador de edición pública. Antes de reemplazar archivos se guarda un respaldo. Un error capturado durante la copia restaura lo anterior. No modifica mapas personales, preferencias ni la configuración del repositorio instalado. Los nuevos archivos oficiales van en `assets` y `media`; tus cosméticos locales viven fuera de la instalación.

| Nube | Significado y acción |
|---|---|
| Nube azul con arco giratorio | Está consultando GitHub. |
| Palomita verde | La versión local coincide con la release estable. Clic para volver a comprobar. |
| X roja | Hay una versión estable más reciente. Clic cierra el juego, abre el actualizador y vuelve a iniciar el juego al terminar. |
| ! naranja | No pudo comprobar: repositorio vacío, sin releases, sin Internet, límite de API, certificado o respuesta inválida. Clic vuelve a intentar. |
| ! con aviso de versión local posterior | El ejecutable es más nuevo que la release estable. No se hace downgrade automático. |

La nube aparece en el menú principal. En la edición Admin, la publicación se gestiona desde “Release”; no se reemplaza el árbol de desarrollo descargando el juego público.

Sin Internet o ante error, el launcher permite abrir la copia instalada. El log está en `%LOCALAPPDATA%/ArenaColiseum/updater.log`. Una consulta sin repositorio configurado produce `!`, lo esperado hasta completar esta guía.

Si hay otra ventana de la misma instalación abierta, ciérrala antes de actualizar. Las carpetas `.update-...` conservan staging y respaldo para diagnóstico; se pueden limpiar manualmente una vez comprobado el funcionamiento. Un apagado forzado durante el reemplazo no tiene todavía recuperación transaccional automática: conserva el respaldo y reinstala si fuera necesario.

Instala en una carpeta local escribible por tu usuario; el instalador usa `%LOCALAPPDATA%/Programs/ArenaColiseum`. La release real `v1.2.0` y una actualización aislada simulada desde `1.1.9` quedaron validadas. Cuando se publique `1.2.1`, conviene repetir la prueba desde una instalación real de `1.2.0` para cubrir también el cierre y relanzamiento del ejecutable.

## 5. Editor de cosméticos y compilación Admin

Ejecuta `Crear_Admin.bat`. Genera `build-admin/Release/ArenaColiseumAdmin.exe` y lo abre con la carpeta del proyecto como directorio de trabajo. En el menú principal aparece **Admin**. La edición pública no contiene ese editor ni el código de publicación de Admin.

El editor tiene cinco espacios:

| Archivo | Dimensiones | Uso |
|---|---|---|
| `player.png` | 16×16 | Avatar del jugador |
| `rifle.png` | 32×16 | Rifle |
| `sniper.png` | 32×16 | Francotirador |
| `shotgun.png` | 32×16 | Escopeta |
| `launcher.png` | 32×16 | Lanzagranadas |

- `<` / `>` cambia el recurso. Guarda antes de cambiar de recurso o salir: no hay confirmación de cambios sin guardar.
- Botón izquierdo pinta; derecho borra con transparencia. La paleta incluye borrador.
- “Deshacer” o Ctrl+Z recupera hasta 32 operaciones.
- Arrastra un PNG del tamaño exacto, con un máximo de 1 MB, para importarlo.
- “Guardar” exporta a `%LOCALAPPDATA%/ArenaColiseum/cosmetics`. Al volver se recargan los cosméticos locales.
- Las armas miran hacia la derecha y tienen pivote `(8,8)`. El marcador naranja señala el pivote; alcance, punto físico de disparo e hitbox permanecen definidos por código.
- “Release → Incluir mis PNG en el juego” copia los PNG válidos guardados a `assets/cosmetics`, para incorporarlos a la próxima edición pública. Confirma esos archivos en Git antes de usar Actions.

Por ahora, los cosméticos personales solo se muestran en partidas locales. Online utiliza los recursos oficiales de la release, iguales para todos. El intercambio de cosméticos comunitarios durante una sesión aún no está implementado.

Admin no requiere contraseñas dentro del juego: es una compilación para ti. El permiso para publicar sigue siendo tu autenticación de GitHub. Nunca incluyas credenciales ni el ejecutable `ArenaColiseumAdmin.exe` dentro del ZIP público.

## 6. Verificación técnica

```powershell
ctest --test-dir build -C Release --output-on-failure
.\build\Release\ArenaAppRegression.exe
.\build-admin\Release\ArenaCosmeticRegression.exe
```

CTest cubre red, combate/generación/IA y paquetes del actualizador. `ArenaAppRegression` necesita OpenGL: comprueba navegación y renderizado, y ejecuta un host con dos clientes ENet para verificar daño y escudos. `ArenaCosmeticRegression` comprueba los cinco recursos, deshacer y guardado PNG. Las capturas quedan en `reports/screenshots`.

No publiques los ejecutables de pruebas ni sus carpetas temporales. El empaquetador copia una lista concreta de archivos de distribución.
