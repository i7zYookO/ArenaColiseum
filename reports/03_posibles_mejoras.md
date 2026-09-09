# Posibles mejoras y decisión sobre los sprites

## Recomendación

Usar PNG externos como formato principal y mantener el editor interno como herramienta de edición y previsualización. Ya quedó implementada esa base: el juego puede cargar los PNG y la versión Admin puede editarlos, exportarlos e incluirlos en una compilación pública.

Crear ahora un motor completo dentro del juego tendría un costo alto: animación por fotogramas, capas, historial, selección, transformaciones, atlas, pivotes, importación y compatibilidad de formatos. Para cosméticos de jugador, un editor pequeño con una previsualización fiel resuelve antes la necesidad. Los dibujos externos y los creados dentro del juego terminan en el mismo formato.

## Prioridades propuestas

| Prioridad | Mejora | Motivo |
|---|---|---|
| Alta | Movimiento, munición y recargas completamente validados por el servidor | El prototipo todavía acepta posiciones predichas del cliente con límites de corrección; la cadencia y el daño se calculan en el host, pero no basta para un juego competitivo público. |
| Alta | Modos cooperativo / todos contra todos / equipos explícitos | Ahora hay daño entre jugadores dentro de las reglas cooperativas existentes; eliminar todos los bots todavía termina la partida. |
| Alta | Sincronización completa de impulsos de explosiones y recogidas para clientes | El empuje de rocket jump y la recogida de botiquines conservan limitaciones del prototipo online. El daño de granadas a los otros jugadores sí está incorporado. |
| Alta | Pruebas en dos o más equipos con latencia y pérdida de paquetes | Las pruebas locales no reproducen Wi-Fi, VPN, firewall, NAT o Internet real. |
| Alta | Historial Git, publicación inicial y primera actualización de extremo a extremo | El actualizador necesita el repositorio público y una release con el ZIP antes de poder validar el flujo remoto real. |
| Media | Identificadores persistentes de entidades y snapshots por relevancia | El paquete actual transmite una cantidad limitada de proyectiles y actores. En combates cargados, el host registra daño aunque algunos efectos puedan no aparecer en clientes. |
| Media | Registro de bajas, asistencias, daño y reconexión | Facilita depurar discrepancias y añade objetivos de partida. |
| Media | Navegación de bots mediante un grafo de plataformas | La búsqueda local añadida mejora saltos y altura, pero no garantiza rutas en todos los mapas personalizados. |
| Media | Retirar chunks antiguos y añadir biomas a Endless | La generación ya tiene tres alturas y escalones; el ancho del mapa sigue creciendo con la partida. |
| Media | Animaciones de caminar, disparar y recibir daño | Siguiente paso natural para el sistema PNG: atlas y metadatos, sin cambiar hitboxes. |
| Media | Recuperación automática después de cierre forzado durante una actualización | La implementación restaura archivos ante errores capturados y conserva respaldo; un corte eléctrico exige un mecanismo transaccional adicional. |
| Posterior | Catálogo de cosméticos y editor comunitario separado | La comunidad necesita crear contenidos sin recibir herramientas de publicación. Un catálogo aprobado permite identificar y sincronizar cosméticos por ID. |
| Posterior | Firma de ejecutables y manifiestos de publicación | SHA-256 comprueba integridad contra el dato de GitHub; no reemplaza una firma de autor independiente. |

## Límites de contenido recomendados

Mantener dimensiones y pivotes fijos. Las imágenes pueden cambiar el aspecto, pero no alcance, velocidad, hitbox ni daño. Antes de habilitar cosméticos comunitarios online, definir un identificador, versión y hash del recurso, límites de tamaño y una política de aprobación. Por ahora los PNG personales se aplican en partidas locales; los PNG incluidos oficialmente en la release se usan también online.

Una compilación pública sin herramientas Admin evita activarlas mediante una opción escondida. Como el código será público, cualquier persona podrá compilar su propia variante: la autoridad real de una partida y los permisos para publicar deben permanecer en el servidor y en GitHub, respectivamente.
