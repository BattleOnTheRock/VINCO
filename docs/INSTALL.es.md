# Instalar, actualizar y volver atrás

[← VINCØ](README.es.md) · [English](INSTALL.md) · [Deutsch](INSTALL.de.md) · **Español**

Qué necesitas, cómo se instala VINCØ, cómo actualizar sin perder tus ajustes y cómo volver una versión atrás.

> [!IMPORTANT]
> **Uso gratuito, no para vender.** Al descargar o usar VINCØ aceptas la [licencia](../LICENSE.md): ningún uso comercial, ni completo ni en parte. Esto
> incluye los servidores que venden algo. Si no estás de acuerdo, no lo descargues ni lo uses. [En palabras sencillas](../LICENSE-EXPLAINED.md)

## Requisitos

| | |
|---|---|
| Juego | GTA VI, versión de Xbox Series («Scarlett») **1.0.2.1** (`game_scarlett_master.exe`, marca de tiempo PE **1794606036**) |
| Otras versiones del juego | no son compatibles: las funciones del juego se buscan por su número, y las filas que usan direcciones del juego comprueban antes el código y se niegan en cualquier otra versión |
| Modo | solo el modo historia, sin conexión; nada de esto toca el juego en línea |
| Entrada | ratón y teclado; un mando también puede manejar el menú (opcional: *AJUSTES › Menú › El mando controla el menú*, RB + cruceta izquierda lo abre). Está apagado al principio y **sin probar**. En capas con SDL 3 (VODKA, Larp), VINCOHook pasa a los plugins y mods de Lua los mandos que lee la capa |
| Linux | confirmado con Wine / Proton con VODKA y versiones anteriores a la 1.0.0. En la 1.0.0 el menú no se ve allí; la 1.1 lo dibuja de otra forma que nadie ha probado aún en Linux. VINCØ no necesita nada más. Las capas sin Wine no pueden cargarlo: mira [Linux y Mac](#linux-y-mac) |
| Mac | sin probar. Solo puede funcionar con capas que usan Wine o CrossOver: mira [Linux y Mac](#linux-y-mac) |

### Las capas

VINCØ funciona dentro de una capa de compatibilidad que inicia el juego en PC. De la capa solo necesita una cosa: que cargue `VINCOHook.dll` desde su carpeta de mods. VINCOHook encuentra el juego por su registro de depuración (`game_scarlett_master.pdb`), llame como llame la capa al módulo, y arranca él mismo todo lo demás nuestro.

| Capa | Carpeta de mods | Estado |
|---|---|---|
| **[VODKA](https://github.com/skuza-oss/vodka)** (basada en Larp; Windows, y Linux con Proton) | `mods` junto a `vodka.exe` (lanzador: *Mods › Folders › Open folder*) | **usada para pruebas y desarrollo desde el 2026-12-19**, con las versiones hasta las de prueba de la 1.0.0. El hook que trae la 1.0.0 es nuevo; cómo va su prueba en el juego está en los [problemas conocidos](KNOWN-ISSUES.es.md) |
| CNF-Larp | `mods` junto a `larp.exe` | probada hasta la 0.5.0 (2026-12-19); ya no se prueba primero |
| Tequila (basada en VODKA) | `mods` junto a `tequila.exe` | reconocida, sin probar |
| LarpCity y otras variantes de Larp | `mods` junto a `larp.exe`, o `%LOCALAPPDATA%\larp\mods` | reconocidas, sin probar |
| clancy-larp | `mods` junto a `clancy.exe`, o `%LOCALAPPDATA%\clancy\mods` | reconocida, sin probar |
| Yotikz | `mods` junto a `Yotikz.exe`, el lanzador | reconocida, sin probar. Puede tomar la pantalla de inicio de VINCØ por la ventana del juego, como victory-bogdy (abajo) |
| Jaxe | `mods` junto al programa; enciende *Mods (mods folder)* | reconocida, sin probar |
| VIctory y sus variantes | `%LOCALAPPDATA%\victory\mods` | reconocidas, sin probar |
| victory-bogdy, AMD | `mods` junto a `victory-amd.exe` | reconocida, sin probar. Con la 1.0.0 el inicio puede acabar en una pantalla blanca ([incidencia 16](https://github.com/BattleOnTheRock/VINCO/issues/16)): toma la pantalla de inicio de VINCØ por la ventana del juego. La 1.1 espera a que el juego esté en marcha, aún sin probar en el juego. Su propio menú está hecho para ViceHook y trae ese hook: mientras esté en `mods`, VINCØ se queda apagado |
| victory-bogdy, NVIDIA | `%LOCALAPPDATA%\Bogdy\mods`, y luego enciende el archivo en la página *Mods* del lanzador | reconocida, sin probar. Su propio menú está hecho para ViceHook y trae ese hook: mientras esté cargado, VINCØ se queda apagado |
| ReVive | `%LOCALAPPDATA%\VictoryX\mods`, o `mods` junto a `revive-runtime.exe` | reconocida, sin probar |
| JustCity | `%LOCALAPPDATA%\JustCity\mods` | reconocida, sin probar |
| kestrel-next | `mods` junto a `kestrel-next.exe`, o `%LOCALAPPDATA%\kestrel-next\mods` | reconocida, sin probar |
| Leila | `mods` junto a `leila.exe`, o `%LOCALAPPDATA%\leila\mods` | reconocida, sin probar. F4 abre también su propio menú de mods: apágalo en su lanzador |
| DarlingLucia | `%LOCALAPPDATA%\DarlingLucia\Mods`, con los mods nativos permitidos en su lanzador | reconocida, sin probar. F4 abre también su propio menú de mods: ponle otra tecla |
| vcrr, SixSeven | `mods` junto al programa | reconocidas, sin probar |
| larp-more-better, Suspect | `mods` junto al programa; Suspect también `%LOCALAPPDATA%\VIctorySuspect\mods` | **VINCØ probablemente se queda apagado**: usan una función del juego que necesita. Inícialas con la variable de entorno `LARP_NO_SPAWN_SPOT_HOOK=1` o `SUSPECT_NO_SPAWN_SPOT_HOOK=1`, sin probar. En JustCity puede hacer lo mismo la página de trucos (`DARNER_CHEATS=0`) y en Palmline el menú Raxu (`PALMLINE_RAXU_MENU=0`) |
| Palmline | `mods` junto a `palmline.exe`, o `%LOCALAPPDATA%\palmline\mods` | reconocida, sin probar. Su lanzador pregunta una vez si se puede cargar `VINCOHook.dll`, y otra vez tras cada actualización de VINCØ |
| Darner, ReVIctory, Kelvaroq, Mandy | la carpeta de mods de la propia capa, si la tiene | se encuentran sus partidas; no se sabe si cargan mods |

VODKA 0.9.0 y las posteriores tienen la carpeta en `%LOCALAPPDATA%\vodka\mods`; las anteriores, junto a `vodka.exe` o en `%LOCALAPPDATA%\larp\mods`. Esta orden muestra las carpetas que encuentra en tu PC y no cambia nada:

```powershell
powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Find
```

**La pantalla de inicio** solo sale antes del juego donde sabemos que es seguro (VODKA, Tequila y algunas más). Algunas capas toman la primera ventana que ven por la del juego, y entonces el juego se queda en blanco. En esas, y en toda capa que no conocemos lo bastante (también todas las que funcionan como `larp.exe`), VINCØ espera a que el juego esté en marcha y pregunta allí por la licencia. *AJUSTES › Menú › Pantalla de inicio al arrancar* la recupera si tú lo quieres. El registro dice en sus primeras líneas qué capa se reconoció y qué se eligió.

**Reconocida** significa: VINCØ conoce la capa por su programa, encuentra sus partidas para la copia que hace antes de cambiar dinero o garajes, y lee su archivo de teclas. *AJUSTES › Acerca de* y el registro nombran la capa. Una capa que no conoce también funciona, siempre que cargue `VINCOHook.dll`.

### Linux y Mac

VINCØ es un programa de Windows. Funciona donde la capa funcione con **Wine, Proton o CrossOver**, y en ningún otro sitio.

| | ¿Puede funcionar? | Estado |
|---|---|---|
| Linux, una capa de Windows con Wine o Proton (VODKA, LarpCity) | sí | confirmado con versiones anteriores a la 1.0.0. En la 1.0.0 el menú no se ve con Proton ([incidencia 18](https://github.com/BattleOnTheRock/VINCO/issues/18)); lo que hace la 1.1 para evitarlo aún no está probado en Linux |
| Linux, PengVIn | **no**: funciona sin Wine y solo carga mods de Linux (`.so`) | no compatible |
| Mac, una capa con CrossOver o Wine (MacBox GDK y variantes, WinMac, vodka-macos) | quizá; WinMac solo los carga con `WINMAC_MODS=1`, de las demás no se sabe | sin probar |
| Mac, una capa sin Wine (BareMetalVI, VIvid) | **no** | no compatible |

- Copia a mano todo lo que hay en la carpeta `mods` de la descarga a la carpeta de mods de la capa. El script de instalación es para Windows.
- Algunas instalaciones de Wine no pueden con Direct2D, que dibuja el menú. Entonces VINCØ usa un **pintor propio**. Es más lento y no necesita ninguna biblioteca gráfica.
- Las letras se ven mejor con *Segoe UI*. Si no está, VINCØ usa *Noto Sans*, *Helvetica Neue*, *DejaVu Sans* o *Liberation Sans*.
- Las primeras líneas del registro y *AJUSTES › Acerca de* nombran el sistema, por ejemplo *Wine 9.0 on Linux*. Ponlo en tu informe, por favor.

**Donde VODKA y VINCØ hacen lo mismo.** VODKA tiene su propio arreglo del clima (*Dynamic weather fix*) y de la lluvia (*Rain Fix*); VINCØ conserva su fila *Arreglar el clima del juego* para las otras capas. Pueden estar los dos encendidos: el arreglo del clima acepta el de VODKA como está, y su línea de estado dice si la capa también actúa sobre el clima. Si el clima da saltos, apaga uno de los dos. Las teclas de VODKA (F5 a F10, Alt+Intro, `[` `]`, U/O con 7 a 0) no chocan con las de VINCØ (F4, el teclado numérico, Re Pág/Av Pág); la protección del teléfono lee el archivo de teclas de VODKA (`bindings.ini`).

Si usas VINCØ en otra capa, [abre una incidencia](https://github.com/BattleOnTheRock/VINCO/issues), por favor, con el resultado y las primeras líneas de `mods\VINCO\logs\VINCOHook_<fecha>_<hora>.log`.

### Otros hooks y plugins

- **En el juego solo puede haber un hook.** <!-- old names on purpose --> Un mod que trae su propia `ViceHook.dll` no puede funcionar junto a VINCØ. Si hay una, VINCØ se queda apagado en ese inicio, y una ventana lo dice. Saca uno de los dos de la carpeta de mods.
- **Los plugins (`.asi`) hechos para ViceHook, VISE o ScriptHook VI** pueden funcionar si VINCØ tiene las funciones que piden (en pruebas: probado fuera del juego, todavía ninguno real en él). Cada uno está apagado hasta que lo enciendas en *MODS › Biblioteca › Hechos para otros cargadores*. Con la 1.0.0 no funcionan. Mira [COMPATIBILITY.es.md](COMPATIBILITY.es.md).
- **Los plugins hechos para VINCØ** van en `mods\VINCO\plugins`.
- **Los mods de Lua** hechos para las funciones `vh` siguen funcionando. Se quedan donde están, en `mods\scripts`.

## Inicio rápido

**¿Qué versión?** La [1.1](DOWNLOAD.es.md) (número de versión 1.1.0) es la más nueva y la que debes usar. No está terminada: muchas partes son una primera fase y se han jugado poco, y mucho de ello solo ha pasado en el juego una prueba automática. Cuenta con errores y haz una copia de tus partidas.

**Las versiones anteriores están anticuadas y reemplazadas**, todas desde la 0.3.4 hasta la 1.0.0. Ya no reciben correcciones: los cierres y errores encontrados desde la 0.9.0 solo están arreglados a partir de la 1.0, porque el programa se escribió de nuevo. Aconsejamos claramente no seguir usándolas. Si tienes una, cámbiala por la 1.1: [Actualizar](#actualizar). Todas las versiones: [releases](https://github.com/BattleOnTheRock/VINCO/releases).

### Opción A: la descarga lista para usar

1. Haz una copia de tus partidas.
2. Lee [Antes de descargar](DOWNLOAD.es.md) y toma de ahí `VINCO-<versión>-win64.zip`. Solo si usas plugins (`.asi`, `.dll`) hechos para otros cargadores, toma también `VINCO-<versión>-other-loaders.zip`. **Aún no está disponible**: [mods hechos para otros cargadores](COMPATIBILITY.es.md#plugins).
   `VINCO-<versión>-mods-only.zip` contiene solo los mods incluidos, para un VINCØ que ya está instalado; `READ-ME-MODS-ONLY.txt` explica cómo. Con el primer zip no la necesitas.
3. Si quieres, compárala con `SHA256SUMS.txt` de la misma versión (PowerShell: `Get-FileHash .\VINCO-<versión>-win64.zip`). Más sobre esto: [Comprobar la descarga](#comprobar-la-descarga).
4. Descomprímela. Cierra el juego y luego
   - copia todo lo que hay en su carpeta `mods` a la carpeta de mods de tu capa (mira la tabla de arriba), o
   - deja que lo haga el script, que antes guarda la versión que tienes:

     ```powershell
     powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
     ```
5. Inicia el juego. La primera vez VINCØ muestra su licencia. Acéptala y pulsa **F4** (o **B**). Si no la aceptas, el menú y los mods se quedan apagados y el juego sigue como siempre; las mismas teclas vuelven a mostrar la licencia. Tu respuesta se guarda en tu PC y no se envía a ningún sitio.

Antes de que cargue el juego, la pantalla de inicio ofrece una configuración breve. Tres de sus pasos tratan de lo que ves mientras juegas:

- **¿Qué quieres ver?** Elige un conjunto y luego enciende o apaga cada indicador con un clic. *Estándar* es tranquilo y no tiene minimapa; *Estándar con ayuda* tiene uno, y además flechas en la carretera.
- **¿Qué aspecto debe tener?** Todos los diseños a la vista. Una pulsación da a todos los indicadores el mismo; sin elegir no cambia nada.
- **¿Dónde debe estar?** Todo está ya colocado. Arrastra un indicador si lo quieres en otro sitio; *Ordenar* vuelve a colocarlos todos.

Si ya has usado VINCØ, los pasos empiezan con los indicadores que tienes ahora, y nada cambia si no lo cambias tú allí. Más sobre ellos (en inglés): [widgets, teléfono y mapa](WIDGETS.md#in-the-setup).

Obtén VINCØ solo de la página de versiones de este repositorio.

### Comprobar la descarga

**La suma de comprobación** dice que tu archivo está completo y es el de la página de la versión. En la carpeta del archivo zip:

```powershell
(Get-FileHash .\VINCO-<version>-win64.zip -Algorithm SHA256).Hash
Select-String -Path .\SHA256SUMS.txt -Pattern 'win64.zip'
```

Los dos tienen que mostrar los mismos 64 caracteres; da igual mayúsculas o minúsculas. `SHA256SUMS.txt` lista también cada archivo que hay dentro del zip.

**La prueba de origen** está prevista para una versión posterior; la 1.0.0 y la 1.1.0 no la tienen. GitHub certifica entonces que el zip lo creó el flujo de trabajo `release-package.yml` de este repositorio, y a partir de qué commit. Cuando la página de la versión diga que la tiene, puedes preguntar con la [CLI de GitHub](https://cli.github.com):

```powershell
gh attestation verify .\VINCO-<version>-win64.zip --repo BattleOnTheRock/VINCO --signer-workflow BattleOnTheRock/VINCO/.github/workflows/release-package.yml --source-ref refs/tags/v<version>
```

También sirve para un solo archivo, por ejemplo `VINCOHook.dll` o `VINCO.asi` en tu carpeta de mods. Si el programa te pide iniciar sesión, lo hace `gh auth login`; vale cualquier cuenta de GitHub. Un error significa que ese archivo exacto no se creó allí: no lo uses y vuelve a descargarlo de la página de versiones.

Lo que no hace:

- **No es una firma de Windows**. Windows no muestra ningún editor, SmartScreen puede seguir avisando y un antivirus puede seguir dando una falsa alarma.
- Dice de dónde viene un archivo, no que no tenga errores.

**La comprobación del menú.** En el primer inicio de una versión, VINCØ pregunta una vez si debe comparar sus archivos con la lista firmada que vino con ella (`mods\VINCO\VINCO-CHECK.txt`). Encuentra archivos dañados, que faltan, cambiados o añadidos, y mods que alguien modificó. No envía ni cambia nada, y *Saltar (Esc)* la termina en cualquier momento. Más tarde: *AJUSTES › Sistema › Comprobar los archivos otra vez*. No encuentra un menú falsificado por completo: ese podría decir sin más que todo está bien. Eso solo lo muestra la suma de arriba, tomada de nuestra página de versiones. La página da también el SHA-256 de `VINCOHook.dll` y `VINCO.asi`; los dos están en `SHA256SUMS.txt`.

### Qué hay después en la carpeta de mods

```text
mods\
  VINCOHook.dll      el hook, el único archivo nuestro que carga la capa
  scripts\           mods de Lua: los nuestros y los que tú añadas
  VINCO\             todo lo demás nuestro
    VINCO.asi        el menú, lo arranca el hook
    logs\            los registros
    plugins\         sitio para plugins hechos para VINCØ
    VINCO_*.ini      tus ajustes
    ...              imágenes, listas, idiomas, nombres del mapa, licencias
```

En el lanzador de la capa, VINCØ es una entrada con un interruptor. El hook y el menú van juntos: copia siempre la carpeta `mods` entera de una descarga, nunca archivos sueltos. Si falta una parte o es de otra versión, un mensaje lo dice.

### Opción B: compilarlo tú

Un script lo hace todo.

1. Descarga o clona este repositorio, por ejemplo en `C:\Mods\VINCO`.
2. Haz doble clic en **`SETUP-AND-BUILD.bat`**. El script
   - comprueba Windows, el espacio libre y las carpetas del repositorio;
   - busca Git, CMake y Visual Studio 2022 o posterior (o las Build Tools) con C++, y Python 3 (opcional, solo para las pruebas de Python);
   - ofrece instalar lo que falte con `winget` (antes pregunta; sin tu *Y* no se instala nada);
   - compila el mod y pasa las pruebas;
   - copia los archivos terminados, con la biblioteca de imágenes, a **`mods\`** dentro de la carpeta del repositorio.
3. Copia todo lo que hay en la carpeta `mods\` del repositorio a la carpeta de mods de tu capa (mira la tabla de arriba).
4. Inicia el juego y pulsa **F4** (o **B**).

`SETUP-AND-BUILD.bat /check` solo comprueba el PC y dice qué falta, sin instalar ni compilar.

## Actualizar

1. Cierra el juego y haz una copia de tus partidas.
2. Ejecuta `install-vinco.ps1` del nuevo zip (opción A), o actualiza el repositorio, ejecuta otra vez `SETUP-AND-BUILD.bat` y copia los archivos (opción B).

El script guarda primero la versión que tienes en `VINCO-backups`, en tu carpeta de mods. Se conservan las tres copias más nuevas, y las que puedan tener algo más que archivos de VINCØ (de versiones hasta la 0.10.0, o con el hook de otro mod), hasta que las borres. No descarga nada y nunca toca tus ajustes, tus registros ni los mods de Lua que no son de VINCØ. Antes comprueba los archivos de la descarga. Si un paso falla, todo vuelve a quedar como estaba, y dice por qué.

**Un mod ajeno en una carpeta que se llama como uno de los nuestros** (`scripts\taxi`, `scripts\pet` ...) se queda como está en cada actualización. El script deja fuera nuestro mod con ese nombre y lo dice. Si quieres el nuestro, saca la otra carpeta de `scripts` y ejecuta el script otra vez. Si copias a mano, deja tú fuera nuestra carpeta con ese nombre, o los dos se mezclan. Si cambiaste archivos de uno de nuestros mods, tus archivos van a `VINCO-backups\changed-files-<hora>` cuando una actualización los reemplaza; esa carpeta se queda hasta que la borres.

### De la 0.10.0 o anterior a la 1.0.0

VINCØ se mudó a una carpeta propia, `mods\VINCO`. Con el script no hay que hacer nada más. **A mano** copias lo mismo que en una instalación nueva, y el primer inicio de la 1.0.0 hace el resto:

- **Los archivos de programa antiguos se desactivan** <!-- old names on purpose -->, para que nunca haya dos menús en marcha: `ViceHook.dll`, `ViceMenu.asi` y `VincoStudio.dll` en `mods` reciben la terminación `.disabled`. No se borra nada.
- **Tus ajustes se copian** a `mods\VINCO`, junto con tus listas, aspectos guardados, estadísticas, nombres del mapa y copias. Los archivos antiguos se quedan como están, y un archivo que ya está en `mods\VINCO` nunca se reemplaza. Las filas que en la 1.0.0 tienen un nombre nuevo toman lo que estaba ajustado, fijado o puesto en una tecla con el antiguo.
- **Puede hacer falta un inicio más.** Si la capa cargó antes la versión antigua, una ventana dice: *«VINCØ 1.0 está instalado, pero esta vez se cargó antes la versión antigua. Ya está desactivada. Reinicia el juego una vez.»* Ese inicio solo ha ordenado; el menú llega con el siguiente.

Lo que puedes hacer después:

- Borrar los archivos antiguos de `mods`; ya no se usan. Solo la antigua carpeta de imágenes `thumbs` ocupa unos 300 MB. *AJUSTES › Acerca de › Diagnóstico y restauración* dice cuánto queda. El script los mueve a su copia por ti.
- Borrar los antiguos mods sueltos de `mods\scripts` que ahora son partes de *Better Life*: `cruise-control`, `economy`, `flash-to-pass`, `hardcore`, `houses`, `injuries`, `map-markers`, `needs`, `police-supremacy`, `route-arrows`, `sleep`, `threat-arrows`, `world-events`. El script los mueve a su copia; lo que han guardado (`store.json`) se queda. Un mod ajeno con uno de estos nombres no cuenta: el script lo deja donde está y lo dice. Mientras un mod con uno de estos nombres esté encendido, la misma parte de *Better Life* se queda apagada.

### Dónde están tus cosas

**Todo lo tuyo está en `mods\VINCO`**; lo que guarda un mod de Lua está en su carpeta de `mods\scripts` (`store.json`). Para una copia propia, toma estas dos carpetas.

| Archivo en `mods\VINCO` | Contiene |
|---|---|
| `VINCO_*.ini` | todos los ajustes |
| `VINCO_Stats.ini` | las estadísticas de todas las sesiones |
| `VINCO_Widgets.ini` | sitio, tamaño y aspecto de los widgets |
| `VINCO_GameMap.ini` | solo mientras el mapa pequeño del juego está oculto: cómo estaba ajustado antes |
| `VINCO_Looks.ini`, `VINCO_Body.ini`, `VINCO_WeaponBuilds.ini` | tus aspectos guardados, valores sueltos del cuerpo y armas montadas |
| `VINCO_Catalog.tsv`, `VINCO_Candidates.tsv`, `VINCO_UserNames.tsv` | lo que el Discovery Logger encontró mientras jugabas |
| `VINCO_Backups` | copias de tus ajustes que hizo el menú |

## Volver atrás

Esto es una red de seguridad para una actualización que salió mal, no una recomendación: toda versión anterior a la 1.1 está anticuada y ya no recibe correcciones. Si algo no funciona en la 1.1, [cuéntanoslo](https://github.com/BattleOnTheRock/VINCO/issues), por favor.

Con el juego cerrado:

```powershell
powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods" -Rollback
```

Aparta los archivos de la versión actual y pone la copia en su lugar. Lo que han guardado tus mods de Lua se queda como está ahora. También funciona si actualizaste a mano desde la 0.10.0 o anterior: entonces quita la 1.0.0 y vuelve a activar los archivos antiguos. `-List` muestra las copias en vez de eso. *AJUSTES › Acerca de › Diagnóstico y restauración*, en el menú, muestra el estado de tu instalación y deshace un cambio de los ajustes.

**A mano, de la 1.0.0 a una versión anterior:** <!-- old names on purpose --> añade `.disabled` a `VINCOHook.dll` y luego quita `.disabled` de `ViceHook.dll` y `ViceMenu.asi`. Haz las dos cosas: mientras `VINCOHook.dll` esté activa, vuelve a desactivar los archivos antiguos.

Tras una actualización a mano, los mods de `mods\scripts` siguen siendo los nuevos, vuelvas como vuelvas: copia encima la carpeta `scripts` de la descarga antigua.

La versión antigua encuentra sus ajustes como estaban el día de la actualización. **Lo que cambiaste en la 1.0.0 no se lleva de vuelta**; se queda en `mods\VINCO` para la próxima vez. Al revés pasa lo mismo: los ajustes antiguos se toman una sola vez, así que lo que cambies después en la versión antigua no pasa a la nueva.

## Desinstalar

Con el juego cerrado, borra de la carpeta de mods:

- `VINCOHook.dll`
- la carpeta `VINCO`. Dentro están tus ajustes y registros; guarda una copia si quizá vuelvas
- nuestros mods de Lua en `scripts` ([la lista](MOD-GUIDE.es.md))
- `VINCO-backups`, si ya no quieres volver atrás
