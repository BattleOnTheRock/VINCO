# Mods hechos para otros cargadores
<!-- old names on purpose, whole file: it names the loaders those mods were made for -->

[← VINCØ](README.es.md) · [English](COMPATIBILITY.md) · [Deutsch](COMPATIBILITY.de.md) · **Español**

VINCØ revisa tu carpeta de mods y dice de cada archivo qué es. Algunos mods que no se hicieron para VINCØ pueden funcionar. Esta página dice cuáles, y qué hacer con los demás.

> [!IMPORTANT]
> **Nada de esto se ha visto aún en el juego con un mod real de otra persona.** Todo se probó fuera del juego, con plugins y scripts pequeños nuestros que piden las mismas funciones. Haz una copia de tu partida antes de probar uno, y cuéntanos qué pasó.

## En resumen

| Lo que tienes | ¿Funciona? |
|---|---|
| Mod de Lua para VINCØ, en su propia carpeta con `main.lua` | sí, es el tipo normal |
| Mod de Lua para ViceHook, en una carpeta con `main.lua` | sí, si VINCØ tiene las funciones que usa |
| Script suelto para VISE (`.luau` o `.lua`) | sí, si VINCØ tiene las funciones que usa |
| Plugin (`.asi`, `.dll`) para ViceHook, VISE o ScriptHook VI | sí, si VINCØ tiene las funciones que pide, y **solo después de que enciendas ese archivo** |
| Complemento para Kerosene o Riptide | no: necesita ese menú |
| Archivos sueltos del juego (`.rpf`, `.ytd`, `.yft` y demás) | no: VINCØ no cambia archivos del juego |
| Cualquier cosa para GTA V | no: GTA VI es por dentro otro juego |
| Plugin de 32 bits, plugin de .NET, plugin para otro procesador | no: el juego no puede cargarlo |
| Otro cargador, hook o menú | no: en el juego solo puede haber un hook |

*MODS › Biblioteca › Hechos para otros cargadores* muestra los archivos, con el motivo por el que uno no funciona y lo que puedes hacer. Los scripts de Lua que funcionan son mods normales y están en la biblioteca, en *Todos los mods*.

## Dónde ponerlos

- Mods de Lua con carpeta: `mods\scripts\<nombre>\`
- Scripts de Lua sueltos: `mods\scripts\`
- Plugins: `mods\plugins\` o directamente en `mods\`
- No en `mods\VINCO\plugins`: esa carpeta es para plugins hechos para VINCØ, que arrancan sin preguntar.

VINCØ mira cuando arrancan los mods, cuando eliges *Recargar todos los mods* y cuando eliges *Mirar de nuevo*. No mira mientras juegas. Lee los archivos y no arranca nada para saber qué son.

## Scripts de Lua

Funcionan en el mismo espacio cerrado que cualquier mod de Lua: ningún archivo de tu PC, ningún otro programa, nada de internet. Antes viene la misma pregunta: qué puede hacer el mod. Un script que falla termina solo.

- Los scripts para VISE pueden estar escritos en Luau. VINCØ traduce sus partes habituales. Si hay algo que VINCØ no sabe leer, nombra la línea.
- Para VISE hay: ciclos y esperas, registro, hora, funciones del juego, teclas y ratón, eventos, temporizadores, almacenamiento y dibujo en pantalla. El mando no se lee: un script sigue con sus teclas.
- Para ViceHook hay: lo que enumera la página [lua-api.md](lua-api.md), y una capa para funciones que ViceHook tiene y que en VINCØ se llaman de otra forma, como el dibujo en `vh.draw` y `vh.key_pressed`.
- Un script que necesita más no se arranca. La página del mod y el registro dicen qué falta.
- Lo que guarda un script suelto está en `mods\scripts\.foreign\<nombre del archivo>\`.

## Plugins

**Los plugins necesitan un archivo más.** No está en la descarga principal, porque pocos jugadores lo necesitan. El 31 de diciembre de 2026 aún no está en la página de la versión: Windows Defender lo borra, lo que creo que es una falsa alarma, y llegará cuando Microsoft lo haya aprobado. Entonces:

1. Descarga `VINCO-<versión>-other-loaders.zip` de la [página de versiones](https://github.com/BattleOnTheRock/VINCO/releases), junto al zip principal.
2. Copia su carpeta `mods` sobre tu carpeta de mods. El archivo queda en `mods\VINCO\foreign\ViceHook.dll`. No lo pongas directamente en `mods`: allí sería otro hook, y VINCØ se queda apagado.
3. El juego puede estar en marcha mientras tanto. Luego enciende el plugin en la lista.

El archivo es código nuestro. Se llama así porque esos plugins le piden a Windows ese nombre. Los scripts de Lua, todos los mods de VINCØ y los plugins hechos para VINCØ funcionan sin él. La configuración y la lista lo dicen cuando falta.

**Un plugin es un programa.** Puede hacer en tu PC todo lo que puedes hacer tú: leer, cambiar y enviar tus archivos. VINCØ no puede encerrarlo ni revisarlo. Por eso:

- Cada plugin para otro cargador está **apagado** hasta que enciendas ese archivo. VINCØ te avisa antes.
- Tu sí vale para ese archivo. Si ha cambiado, por ejemplo tras una actualización, VINCØ pregunta otra vez.
- Si un plugin falla al arrancar, se apaga. Si el juego se cierra justo después de arrancar un plugin, la próxima vez está apagado, y la lista dice por qué. Tras tres errores también se apaga.
- Si mantienes Retroceso mientras carga el juego, o tras dos inicios que acabaron en un cierre, no arranca ningún plugin.
- Los plugins arrancan uno tras otro, con un segundo entre ellos, en el orden que hayas puesto. Un orden nuevo cuenta desde el próximo inicio del juego.

Encender funciona mientras juegas. Apagar también, pero no todos los plugins se pueden sacar de la memoria. Entonces la lista dice *Dormido*: ya no se llama a nada de él, pero sigue en la memoria hasta que termina el juego. Lo que un plugin ha cambiado en el juego no vuelve solo a su sitio.

### Lo que VINCØ tiene para ellos

- **ViceHook**: scripts y esperas, funciones del juego, teclas y ratón, dibujo e imágenes, avisos, eventos, filas en el menú, personas, vehículos, armas y piezas de vehículos, lectura de la memoria, el registro. Las filas de un plugin están a su lado en la lista.
- **VISE**: ciclos, scripts, dibujo, teclas, funciones del juego, eventos, imágenes y el registro.
- **ScriptHook VI**: scripts, funciones del juego, teclas, ciclos, avisos, imágenes, personas y el registro.

### Lo que VINCØ deja fuera a propósito

- Hooks en el código del juego, escribir en su memoria y cambios en sus archivos. VINCØ no podría proteger al juego de un error ahí.
- Funciones del mundo en línea que cambian algo. VINCØ es solo para el modo historia.
- Que el propio plugin dibuje en la imagen del juego, y páginas en el menú de pausa del juego.

Un plugin para ViceHook que pide algo así no se carga, y la lista nombra la función. Un plugin para VISE o ScriptHook VI recibe la respuesta «no compatible» cuando pregunta, y tiene que decir él mismo si sigue.

## Si algo sale mal

1. Apaga el plugin en la lista. Si el juego ya no arranca, mantén Retroceso mientras carga.
2. Si eso no ayuda, saca el archivo de la carpeta de mods.
3. Mira en el registro de VINCOHook (`mods\VINCO\logs`). Las líneas sobre plugins empiezan por `foreign plugin`, las de la lista por `VINCO: foreign mods:`.
4. Dinos el nombre y la versión del mod, y qué dice la lista. No envíes el mod.

Lo que has dicho sobre cada plugin se guarda en `mods\VINCO\VINCO_Foreign.txt`. Bórralo y todos los plugins vuelven a estar apagados.

## Para autores

Lo mejor es una versión para VINCØ: `sdk/vinco` para plugins, [lua-api.md](lua-api.md) para mods de Lua. En las otras interfaces VINCØ sigue los archivos de cabecera y documentos públicos de ViceHook 0.9 a 0.18 (Ethan Aldrich), VISE 0.8 y 0.9 (letilav0) y la tabla de ScriptHook VI que describen los dos. `getHookVersion` responde 0.12.0. Todo el código detrás de estos nombres es de VINCØ.
