# Estado posterior — Arena Coliseum 1.2.0

Fecha: 9 de septiembre de 2026. Protocolo online: **2**.

## Cambios implementados

### Online y combate

- Proyectiles y granadas conservan el slot del propietario. Rifle, francotirador, escopeta y lanzagranadas dañan a otros jugadores; el tirador queda excluido de su propio daño.
- El host calcula impactos, vida, muerte y escudos. Los snapshots ahora transmiten energía y recuperación del escudo.
- Escudos direccionales iguales para host y clientes: 100 puntos, 30 segundos tras ruptura, regeneración de 2 puntos/segundo después de 15 segundos sin daño.
- Colisiones en pasos espaciales pequeños para evitar atravesar cuerpos y escudos. Las granadas detonan en terreno, rivales, escudos o al vencer su temporizador. Explosiones con daño aplicado una sola vez.
- Rechazo de protocolo incompatible e inputs antiguos. Inputs sin refrescar durante 300 ms dejan de disparar/proteger.
- Chat y opciones ya no detienen el mundo online. ESC abre opciones sin desconectar.
- Corregida la orientación de arma y escudo con el cursor muy cerca del personaje.

### Actualización y distribución

- `version.txt` es la fuente de versión para CMake, paquete e instalador.
- `Jugar.bat` comprueba GitHub antes de abrir una instalación; en la carpeta de desarrollo abre el ejecutable compilado.
- Consulta de release estable, comparación de versión, SHA-256 de GitHub, ZIP validado, respaldo y restauración ante errores capturados.
- Nube en el menú: animación de consulta, palomita, X de actualización y ! de error/versión local posterior. La X cierra el juego y lanza actualización y reinicio.
- Empaquetador público y publicación opcional con GitHub CLI; workflow de GitHub Actions para etiquetas de versión.
- Instalador actualizado con acceso directo al launcher y carpeta escribible por el usuario.

**Pendiente externo:** el usuario confirmó que aún no existe el repositorio. `update-config.json` queda vacío. No se creó ni publicó nada en GitHub ni se guardaron credenciales. La nube mostrará ! hasta configurar el repositorio. Configúralo y regenera los paquetes antes de distribuirlos con actualización habilitada.

### Interfaz, juego y Admin

- `Play → Map / Modo Endless`, seguido de dificultad; Endless deja el menú principal.
- Opciones persistentes: UI/botones/HUD entre 75% y 115%, música y SFX. Ajustes de geometría en menús y diálogos; texto legible en botones compactos.
- Textos informativos corregidos: tamaño mínimo nativo de 10 px, sombra con mayor contraste y redistribución del lobby, chat, HUD y pantallas Admin. El modo compacto ya no reduce las letras del HUD por debajo del mínimo legible.
- Endless genera chunks completos con suelo más suave, huecos cortos y cinco plataformas anchas en tres alturas. Corregido el error de plataformas de un bloque.
- Bots buscan superficies superiores alcanzables, reconocen plataformas ante precipicios, pueden bajar por ellas y anticipan movimiento al disparar.
- Compilación Admin separada: avatar y cuatro armas, paleta, transparencia, importación PNG, deshacer, guardar y aplicar localmente.
- Pantalla Admin Release: incluir PNG oficiales, compilar ZIP público y subirlo con GitHub CLI cuando esté configurado. Siempre recompila con `ARENA_ADMIN=OFF`.
- Cosméticos con dimensiones y pivote fijos, sin alterar estadísticas ni hitboxes.

## Verificación

| Comprobación | Resultado |
|---|---|
| Compilaciones públicas y Admin con MSVC Release | Correctas |
| CTest: red, actualizador, combate/generación/IA | 3/3 aprobadas |
| Aplicación con ventana oculta y OpenGL | Navegación y capturas correctas |
| Host y dos clientes ENet en el bucle real del juego | Daño host→cliente, cliente→host, cliente→cliente y escudo recibido en snapshots: aprobado |
| Combate | Propiedad de cuatro slots, escudo frontal/trasero, ruptura/recuperación, granadas y daño de explosión una sola vez: aprobado |
| Endless | 40 semillas, consistencia incremental, filas alineadas y plataformas en tres alturas: aprobado |
| IA | Selección y salto hacia plataforma superior alcanzable: aprobado |
| Actualizador | Metadatos, URL, paquetes inválidos, rutas, marcador Admin, versión, preservación y rollback: aprobado |
| Release pública y consulta real | `v1.2.0` publicada con ZIP, SHA-256 e instalador inicial; la API devuelve el digest; estado local `current` |
| Actualización de extremo a extremo | Instalación aislada `1.1.9` actualizada a `1.2.0`, edición pública y configuración local preservada |
| Cosméticos | Cinco recursos, deshacer, guardar PNG y comprobar dimensiones/píxeles: aprobado |
| Revisión visual | Menús/opciones/HUD a 75/100/115%, diálogos, Endless, editor y Release |
| ZIP público final | Validado con el extractor del actualizador: 21 archivos permitidos |
| Inno Setup | Instalador generado correctamente |

Evidencia: `reports/verification/` y `reports/screenshots/`.

## Archivos listos

- Juego: `build/Release/ArenaColiseum.exe`.
- Admin: `build-admin/Release/ArenaColiseumAdmin.exe`; abrir mediante `Crear_Admin.bat`.
- ZIP: `release_output/ArenaColiseum-win-x64.zip`.
- SHA-256: `release_output/SHA256SUMS.txt`.
- Instalador: `installer_output/ArenaColiseum_Setup.exe`.
- Guías: `reports/04_guias.md`.

## Límites pendientes

No se ha probado entre equipos físicos distintos. GitHub Actions y la descarga de una release propia ya se validaron; la actualización aislada cubrió descarga, hash, extracción e instalación, aunque todavía falta observar el cierre y relanzamiento sobre una instalación real al publicar `1.2.1`. No se publicó desde la pantalla Admin porque Actions es la vía activa para evitar crear dos releases para el mismo tag.

Online conserva objetivos cooperativos con daño entre jugadores: eliminar todos los bots termina la partida. El movimiento sigue siendo predicho/reportado por clientes; faltan validación completa de munición/recargas, sincronización de impulsos de explosiones y recogidas remotas. No es todavía un servidor competitivo resistente a modificaciones del cliente.

Los cosméticos personales son locales; online usa los recursos oficiales. No hay catálogo ni intercambio de cosméticos. El editor es de píxeles estáticos, sin capas o animación; cambiar de recurso descarta lo no guardado. La IA usa búsqueda local y Endless conserva el mapa generado en memoria. El actualizador restaura ante errores capturados, pero todavía no tiene recuperación transaccional ante corte eléctrico.
