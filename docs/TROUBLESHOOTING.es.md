# Solución de problemas y preguntas frecuentes

[← VINCØ](README.es.md) · [English](TROUBLESHOOTING.md) · [Deutsch](TROUBLESHOOTING.de.md) · **Español**

Dónde están los registros, qué probar primero y respuestas cortas a preguntas frecuentes.

## Registros y solución de problemas

Cada inicio del juego escribe registros nuevos en `mods\VINCO\logs`, con la hora de inicio en el nombre: `VINCOHook_<fecha>_<hora>.log`, `VINCO_Discovery_…` y otros. Si algo no funciona, mira primero en el `VINCOHook_…` más reciente y adjúntalo a una **[incidencia](https://github.com/BattleOnTheRock/VINCO/issues)**. *AJUSTES › Acerca de › Copiar para informe de error* pone las versiones, la versión del juego y la capa en el portapapeles.

**Repasa un registro antes de adjuntarlo: las incidencias son públicas.** En las rutas pone `<user>` en lugar de tu nombre de Windows. Los nombres de las demás carpetas se quedan, y los mods de Lua ajenos escriben lo que quieren. Los archivos de tu propia capa, como `crashes.log` de VODKA, no son nuestros; allí sí puede estar tu nombre en una ruta.

- **El menú no se abre:** `VINCOHook.dll` tiene que estar en la carpeta de mods de tu capa, con la carpeta `VINCO` al lado, y la capa tiene que tener los mods encendidos. El registro dice qué versión del juego se encontró; tiene que ser 1794606036. Si no hay ningún registro nuevo, la capa no cargó `VINCOHook.dll`.
- **No aceptaste la licencia:** entonces el menú y los mods se quedan apagados. La tecla del menú (F4, o **B** en teclados sin teclas F) vuelve a mostrar la ventana.
- **Un mensaje al iniciar:**

  | Dice | Qué hacer |
  |---|---|
  | se cargó antes la versión antigua | inicia el juego una vez más. Ese inicio solo desactivó la versión antigua |
  | ya hay otro hook en este juego (`ViceHook.dll`) | solo puede haber uno: saca uno de los dos de la carpeta de mods <!-- old names on purpose --> |
  | falta la carpeta `VINCO` junto a `VINCOHook.dll` | copia otra vez la carpeta `mods` entera de la descarga |
  | `VINCOHook.dll` y `VINCO.asi` son de versiones distintas | lo mismo: copia la carpeta entera, no archivos sueltos |
  | un plugin se hizo para ese hook y no puede funcionar sin él | mira en *MODS › Biblioteca › Hechos para otros cargadores* si puede funcionar con VINCØ, consulta [INSTALL.es.md](INSTALL.es.md#otros-hooks-y-plugins) |

- **Una fila no hace nada:** muchas filas [Lab] no están probadas; el registro dice qué contestó el juego.
- **Una función del juego falló:** VINCOHook atrapa el fallo y deja de llamar a esa función tras tres fallos seguidos, hasta el final de la sesión. El registro nombra la función y el lugar.
- **El menú desaparece en mitad del juego:** un mensaje nombra la tecla que lo vuelve a cargar (Insert). Envía el registro, por favor.
- **El juego se cerró solo:** si hay un archivo `VINCO_crash_…` en `mods\VINCO\logs`, adjúntalo junto con el registro, por favor; *AJUSTES › Acerca de › Diagnóstico y restauración* lo muestra. Las versiones antiguas nunca llegaron a escribir uno con VODKA. La 1.0.0 lo hace de otra forma, y solo un cierre real puede demostrar que funciona. Tu capa puede tener un archivo propio; en VODKA se llama `crashes.log`.
- **El juego se cierra una y otra vez y no sabes qué mod es:** *AJUSTES › Acerca de › ¿Qué mod hace que el juego se cierre?* lo busca contigo. Apaga la mitad de nuestros mods, tú juegas y dices cómo fue, luego la mitad del resto, hasta que queda uno, o dos que solo fallan juntos. Tu propia selección vuelve tal como estaba, también si un cierre corta la búsqueda. Los mods ajenos solo se nombran. Para empezar tienes que entrar una vez en el juego; si siempre se cierra antes de que se abra el menú, mantén Retroceso mientras carga: entonces los mods ajenos se quedan apagados. En pruebas.
- **El último inicio no acabó bien:** si el juego se cerró a los pocos minutos o nunca llegó a la ciudad, la pantalla de inicio lo dice en el siguiente inicio y pregunta: *Como siempre* o *Esta vez sin mods*. Sin mods, los nuestros y los de otros se quedan apagados solo en ese inicio; tus interruptores, ajustes y progreso siguen como están, y *MODS › Biblioteca* los inicia antes si quieres. En pruebas.
- **Un mod de Lua no hace nada o muestra un error:** *MODS › Biblioteca › Problemas* lo nombra. Mientras Labs esté bloqueado o haya encendido un mod suelto antiguo del mismo tipo, una parte de *Better Life* se queda apagada.
- **Una fila está gris:** su descripción dice por qué, por ejemplo otra versión del juego, Labs bloqueado o nada sobre lo que actuar.
- **Tus ajustes no están tras actualizar desde la 0.10.0 o anterior:** se copian en el primer inicio de la 1.0.0. El registro dice qué se tomó; los archivos antiguos siguen en `mods`.
- **«VINCØ no puede escribir en su carpeta»:** entonces no se guarda ningún ajuste. La carpeta `mods` está protegida contra escritura, o el juego está en una carpeta que Windows vigila, como `C:\Program Files`. Quita la protección en las propiedades de la carpeta, o mueve el juego a otra. También puede deberse a un antivirus que vigila carpetas.
- **Algo salió mal tras una actualización:** vuelve atrás con `install-vinco.ps1 -Rollback` ([INSTALL.es.md](INSTALL.es.md#volver-atrás)).

Lo que se sabe que no funciona está en [KNOWN-ISSUES.es.md](KNOWN-ISSUES.es.md).

## Preguntas frecuentes

**¿Qué versión del juego?** La 1.0.2.1 de GTA VI en PC, modo historia. En otras versiones el menú lo dice y apaga lo que no puede comprobar.

**¿Necesito una capa?** Sí. VINCØ funciona dentro de una capa que inicia el juego en PC y carga mods de una carpeta, mira [INSTALL.es.md](INSTALL.es.md#requisitos).

**¿Funciona en línea?** No. VINCØ es solo para un jugador.

**¿Qué versión debo usar?** La más nueva, la [1.1](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.1.0). No está terminada, así que cuenta con errores. Todas las anteriores están anticuadas y reemplazadas: ya no reciben correcciones, y aconsejamos claramente no seguir usándolas. [INSTALL.es.md](INSTALL.es.md#actualizar) dice cómo cambiar una.

**¿Es seguro para mi partida?** Las filas que pueden cambiar el resto de la partida están marcadas como *arriesgadas* y preguntan antes; el menú avisa cuando el juego guarda con mods de Lua encendidos. Guarda una copia de tu partida antes de probar filas Lab o mods nuevos.

**¿Envía algo por internet?** Solo si tú quieres. Son dos cosas: una búsqueda de actualizaciones, apagada al principio, e informes cortos sobre fallos, solo después de tu sí. Mira [Privacidad y seguridad](README.es.md#privacidad-y-seguridad).

**¿Por qué casi todos los mods están marcados como sin probar?** Superan las pruebas automáticas, pero nadie los ha observado mucho tiempo en el juego. Eso dice la marca; desaparece cuando alguien ha visto que funciona.

**¿Puedo usar mis propios mods de Lua, o los de otros?** Sí: una carpeta en `mods\scripts` con `main.lua` y `manifest.ini`. Cómo se escribe uno (en inglés): [lua-api.md](lua-api.md).

**¿Puedo usar otros plugins `.asi`?** Los hechos para VINCØ, en `mods\VINCO\plugins`. Los hechos para ViceHook, VISE o ScriptHook VI pueden funcionar con la 1.1 si VINCØ tiene las funciones que piden; necesitan un archivo más, que aún no está disponible: [COMPATIBILITY.es.md](COMPATIBILITY.es.md#plugins).

**¿Cuesta algo?** No. Si pagaste por él, te engañaron.

**¿Puedo usarlo en mi servidor, venderlo o ponerlo tras un muro de pago?** No sin permiso: la [licencia](../LICENSE.md) excluye todo uso comercial. [En palabras sencillas](../LICENSE-EXPLAINED.md), con ejemplos y cómo preguntar.

**¿Puedo enseñarlo en vídeos y directos?** Sí, también si ganas dinero con la publicidad de la plataforma.
