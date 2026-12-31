<div align="center">

<a href="../README.md"><img src="images/flag-en.svg" width="30" height="20" alt=""> English</a>
&nbsp;&nbsp;·&nbsp;&nbsp;
<a href="README.de.md"><img src="images/flag-de.svg" width="30" height="20" alt=""> Deutsch</a>
&nbsp;&nbsp;·&nbsp;&nbsp;
<a href="README.es.md"><img src="images/flag-es.svg" width="30" height="20" alt=""> <b>Español</b></a>

![VINCØ – menú y cargador de mods](../assets/brand/vinco_banner.webp)

# VINCØ
### Menú de mods, cargador de mods y plataforma Lua para GTA VI

![Versión del juego](https://img.shields.io/badge/GTA%20VI-1.0.2.1%20(Xbox%20Scarlett)-8a2be2)
![Capa](https://img.shields.io/badge/desarrollado%20en-VODKA-2ea44f)
![Linux](https://img.shields.io/badge/Linux-Wine%20%2F%20Proton-2ea44f)
![Idiomas](https://img.shields.io/badge/idiomas-EN%20%C2%B7%20DE%20%C2%B7%20ES-orange)
![Licencia](https://img.shields.io/badge/licencia-PolyForm%20Noncommercial-blue)
![Precio](https://img.shields.io/badge/precio-gratis%2C%20no%20para%20vender-red)
![Modo](https://img.shields.io/badge/solo-un%20jugador-lightgrey)

<a href="DOWNLOAD.es.md"><img alt="Versión más reciente: 1.1, en parte estable" height="40" src="https://img.shields.io/badge/versi%C3%B3n%20m%C3%A1s%20reciente-1.1-brightgreen?style=for-the-badge"></a>
&nbsp;
<a href="releases/1.1.0.es.md#las-versiones-anteriores-están-anticuadas"><img alt="Versiones anteriores: anticuadas" height="40" src="https://img.shields.io/badge/versiones%20anteriores-anticuadas-red?style=for-the-badge"></a>

**[Instalar](#inicio-rápido) · [Novedades](releases/1.1.0.es.md) · [Galería](#galería) · [Mods](MOD-GUIDE.es.md) · [Hoja de ruta](../ROADMAP.md) · [Wiki](https://github.com/BattleOnTheRock/VINCO/wiki) · [Informar de un error](https://github.com/BattleOnTheRock/VINCO/issues) · [Socios](#socios)**

</div>

> [!IMPORTANT]
> **Uso gratuito, no para vender.** Al descargar o usar VINCØ aceptas la [licencia](../LICENSE.md): ningún uso comercial, ni completo ni en parte. Esto
> incluye los servidores que venden algo. Si no estás de acuerdo, no lo descargues ni lo uses. [En palabras sencillas](../LICENSE-EXPLAINED.md)

**VINCØ** es una modificación gratuita para el modo historia de GTA VI en PC. Es un menú con 641 filas (sin contar los catálogos), un cargador de
mods de Lua y de plugins, y una plataforma sobre la que otras personas pueden crear sus propios mods. Empezó como un menú sobre el proyecto abierto
[ViceHook](https://github.com/0x000NULL/vicehook), de Ethan Aldrich. Desde la 1.0.0, el hook, el cargador y el menú son código propio.

> [!WARNING]
> **Esto es VINCØ 1.1: la versión más reciente y la que debes usar. Es estable en parte.** La base ha pasado por nuestras pruebas en el juego. Parte de lo nuevo está sin probar y algunas pruebas siguen abiertas. Muchas partes son una primera
> fase y se han jugado poco. Gran parte solo se ha ejecutado en una prueba automática dentro del juego.
> Cuenta con errores y **haz una copia de tus partidas**. El menú y la [lista de la versión](releases/1.1.0.es.md) indican lo que no está probado.
>
> | Versión | Estado |
> |---|---|
> | [**1.1**](DOWNLOAD.es.md) (número de versión 1.1.0) | la versión más reciente. **Usa esta, por favor** |
> | todas las anteriores, de la 0.3.4 a la 1.0.0 | **anticuadas y reemplazadas.** Sin más correcciones. Desaconsejamos claramente seguir usándolas |
>
> Los cierres y errores encontrados en versiones anteriores solo están corregidos en la 1.1. Si tienes una
> versión anterior, [sustitúyela](INSTALL.es.md#actualizar), por favor. Tus ajustes se conservan.
>
> **Esta página vale para la 1.1.** Para las versiones anteriores a la 1.0.0 vale la [página principal antigua](https://github.com/BattleOnTheRock/VINCO/blob/v0.10.0/README.md) (en inglés).

<!-- stage:start -->
> [!IMPORTANT]
> **Muchos mods no están terminados: son una primera fase.** El interruptor, los ajustes y los paneles ya existen, pero no todas las
> funciones que hay detrás están conectadas. Considera los mods una base que crece, no funciones acabadas.
>
> **Ejemplo, hablar con la gente:** la gente responde y reacciona a lo que dices. Pero a la larga solo te recuerda quien te dijo su nombre, y las frases nuevas
> son solo texto: la voz tiene para ellas unas pocas frases cortas.
>
> El [catálogo de mods](MODS.md) (en inglés) marca cada mod:
>
> | Marca | Significado |
> |---|---|
> | 🟢 **Connected** (conectado) | Sus funciones están unidas al juego y entre sí. Eso no significa que se haya probado mucho tiempo |
> | 🟡 **Partly connected** (conectado en parte) | Se puede usar, pero las funciones indicadas faltan o aún no hacen nada |
> | 🔴 **Groundwork** (base) | La base está hecha, la lógica del juego que va detrás aún está por construir |
<!-- stage:end -->

> [!IMPORTANT]
> **Solo para un jugador. Úsalo bajo tu propia responsabilidad.** VINCØ es un proyecto de aficionados sin fines comerciales. No está afiliado a
> Rockstar Games ni a Take-Two Interactive, no cuenta con su respaldo y no contiene código ni archivos del juego. Es gratis: **no pagues nunca por él**
> ([la licencia](#licencia-de-uso-libre-pero-no-para-vender), [derechos y garantía](#licencia-y-aspectos-legales)).

Algunas páginas que se enlazan aquí solo existen en inglés, por ejemplo la hoja de ruta, la wiki y las páginas para desarrolladores.

## Contenido

| Empezar | Ver | Saber | Ayuda |
|---|---|---|---|
| [Qué es VINCØ](#qué-es-vincø) | [Novedades de 1.1](#novedades-de-11) | [Labs y filas arriesgadas](#labs-y-filas-arriesgadas) | [Registros y solución de problemas](#registros-y-solución-de-problemas) |
| [Requisitos](#requisitos) | [Galería](#galería) | [Problemas conocidos](#problemas-conocidos-y-trabajo-pendiente) | [Compilar](#compilar-y-probar) |
| [Inicio rápido](#inicio-rápido) | [De un vistazo](#de-un-vistazo) | [Hoja de ruta y wiki](#hoja-de-ruta-y-wiki) | [Fuentes y créditos](#fuentes-licencias-y-sumas-de-comprobación) |
| [Controles](#controles) | [Widgets](#widgets) y [mods](#mods) | [Privacidad y seguridad](#privacidad-y-seguridad) | [Licencia](#licencia-de-uso-libre-pero-no-para-vender) y [aspectos legales](#licencia-y-aspectos-legales) |

## Qué es VINCØ

VINCØ empezó como un menú de mods. Hoy es las tres cosas, y el rumbo está claro: **una plataforma para mods en el modo historia, con un menú
para manejarla.**

| Parte | Qué hace por ti |
|---|---|
| **Menú** | Cambias el juego desde un solo sitio: tu personaje, armas, vehículos, viajes, gente, el mundo. Diez grupos, un buscador, ratón o teclado, español, inglés y alemán |
| **Cargador de mods** | Carga mods de Lua y plugins `.asi` hechos para VINCØ. Reconoce los mods hechos para otros cargadores, y algunos funcionan ([cuáles](COMPATIBILITY.es.md), en pruebas). La *biblioteca de mods* es un gestor de mods: todos los mods como lista o como tarjetas, con su imagen, interruptor, ajustes, teclas, guía y errores, y con lo que un mod necesita y quién lo necesita. Los mods se pueden recargar sin reiniciar el juego |
| **Plataforma** | Una [interfaz de Lua documentada](lua-api.md): páginas en el menú, widgets, marcadores en el mapa, avisos, conversaciones, aplicaciones en el teléfono. Con ejemplos, permisos y pruebas automáticas |

**Lo que buscamos**

1. **Que funcione.** Lo que dice el menú tiene que cumplirse en el juego. Una fila solo cuenta como confirmada cuando alguien ha visto que funciona.
2. **Que probar sea seguro.** Lo nuevo viene apagado, un mod lo devuelve todo cuando se apaga, las filas arriesgadas preguntan antes y puedes volver
   a la versión anterior.
3. **Que esté abierto a los demás.** Quien escribe un mod tiene las mismas herramientas que los mods incluidos.
4. **Que sea honesto.** Lo no probado se llama no probado, y se nombra cada fuente.

**Lo que no será:** un mod para jugar en línea, una ventaja sobre otros jugadores ni algo por lo que haya que pagar.

**Los errores, preguntas y deseos** van en [las incidencias de este repositorio](https://github.com/BattleOnTheRock/VINCO/issues). A las personas cuyos
proyectos inspiraron VINCØ les damos las gracias en [CREDITS.md](../CREDITS.md).

## Novedades de 1.1

La vida diaria y la ley, y una imagen de tu teclado. **La lista completa de todo lo nuevo y corregido desde 1.0.0 está en
[releases/1.1.0.es.md](releases/1.1.0.es.md).** Una parte:

- **Un aspecto nuevo para todo el menú**, el mismo que en el gestor de mods; los antiguos se pueden seguir eligiendo.
- **Un teléfono nuevo**: quince apps con pestañas, de documentos y dinero a coches y trabajo.
- **La ley como un solo proceso**: antecedentes, permisos de armas, tribunal, prisión y el camino de vuelta.
- **Trabajo y dinero**: empleos fijos, cinco oficios, un libro de cuentas para todos los mods.
- **Tus coches, barcos y aviones se quedan** donde los dejas, y tus mods siguen a tus partidas.
- **Tus teclas en una imagen** en el primer inicio, conducción suave con teclado, nieve `[Lab]`, recorridos de cámara para clips.
- **Trabajo policial a ambos lados de la placa**, heridas más finas, primeros auxilios y una ambulancia que te lleva hasta el final.
- **Lugares reales del juego**: mostradores donde te atienden, más de 800 interiores en los que entras, un hospital, una comisaría y un bloque de celdas.
- **Un gestor de mods**, una copia de tus partidas antes de que cambie nada y un inicio desde cero.
- **Un solo aspecto** para ventanas, conversaciones, avisos y el teléfono, y ves el juego a través.

<table>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/mod-manager.webp"><img src="images/1.1/mod-manager.webp" alt="Un gestor de mods"></a><br><sub>Un gestor de mods</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/menu.webp"><img src="images/1.1/menu.webp" alt="El menú con su nuevo aspecto"></a><br><sub>El menú con su nuevo aspecto</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/phone.webp"><img src="images/1.1/phone.webp" alt="Llamada de emergencia en el teléfono"></a><br><sub>Llamada de emergencia en el teléfono</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/inventory.webp"><img src="images/1.1/inventory.webp" alt="El inventario"></a><br><sub>El inventario</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/drive.webp"><img src="images/1.1/drive.webp" alt="Espejo, velocidad y necesidades"></a><br><sub>Espejo, velocidad y necesidades</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/snow.webp"><img src="images/1.1/snow.webp" alt="Nieve en Leonida [Lab]"></a><br><sub>Nieve en Leonida [Lab]</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/arrest.webp"><img src="images/1.1/arrest.webp" alt="Tu propia detención"></a><br><sub>Tu propia detención</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/medics.webp"><img src="images/1.1/medics.webp" alt="Los sanitarios vienen a ti"></a><br><sub>Los sanitarios vienen a ti</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/hospital.webp"><img src="images/1.1/hospital.webp" alt="A St. Vitus por sus propias puertas"></a><br><sub>A St. Vitus por sus propias puertas</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/talk.webp"><img src="images/1.1/talk.webp" alt="La gente te habla"></a><br><sub>La gente te habla</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/court.webp"><img src="images/1.1/court.webp" alt="Una sala de tribunal"></a><br><sub>Una sala de tribunal</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/flat.webp"><img src="images/1.1/flat.webp" alt="Un piso propio"></a><br><sub>Un piso propio</sub></td></tr>
</table>

<sub>Tomadas en el juego el 31 de diciembre de 2026, en un PC. El juego está allí en alemán, por eso los nombres del juego salen en alemán.</sub>

## Novedades de 1.0 Preview Alpha

El paso de un menú a una plataforma. **La lista completa de todo lo nuevo y corregido desde 0.9.0 está en
[releases/1.0.0.es.md](releases/1.0.0.es.md).** Lo más grande:

<!-- topics:start -->
<table>
<tr><td align="center" valign="top" width="50%"><a href="#la-cárcel"><img src="images/1.0/prison-yard.webp" alt="La cárcel"></a><br><b>La cárcel</b><br><sub>Cumple una condena corta tras una detención</sub></td><td align="center" valign="top" width="50%"><a href="#un-mapa-del-mundo-con-nombres"><img src="images/1.0/map-vice-city-wide.webp" alt="Un mapa del mundo con nombres"></a><br><b>Un mapa del mundo con nombres</b><br><sub>726 nombres en el mapa, 2384 lugares reales</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="releases/1.0.0.es.md#better-life"><img src="gallery-1.0/thumb-game-10-talk.webp" alt="Better Life"></a><br><b>Better Life</b><br><sub>49 mods para un juego más real, cada uno con su interruptor</sub></td><td align="center" valign="top" width="50%"><a href="releases/1.0.0.es.md#una-policía-que-mira"><img src="images/1.0/police-uniform.webp" alt="Una policía que mira"></a><br><b>Una policía que mira</b><br><sub>Los agentes se fijan en quién eres y qué haces</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="releases/1.0.0.es.md#diecisiete-aplicaciones-en-el-teléfono"><img src="gallery-1.0/thumb-phone-01-apps.webp" alt="Doce de las aplicaciones en el teléfono"></a><br><b>Diecisiete aplicaciones en el teléfono</b><br><sub>Banco, acciones, correo, taxi, coches y más</sub></td><td align="center" valign="top" width="50%"><a href="releases/1.0.0.es.md#cinco-estudios"><img src="gallery-1.0/thumb-game-01-vehicle-front.webp" alt="Cinco estudios"></a><br><b>Cinco estudios</b><br><sub>Vehículo, arma, personaje, armario, inspector</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="releases/1.0.0.es.md#en-la-carretera"><img src="gallery-1.0/thumb-game-08-widgets-driving.webp" alt="En la carretera"></a><br><b>En la carretera</b><br><sub>Velocímetro, navegación, cámara de marcha atrás</sub></td><td align="center" valign="top" width="50%"><a href="releases/1.0.0.es.md#una-biblioteca-de-mods"><img src="gallery-1.0/thumb-mod-01-library.webp" alt="Una biblioteca de mods"></a><br><b>Una biblioteca de mods</b><br><sub>Todos los mods en una lista, también los de otros</sub></td></tr>
</table>
<!-- topics:end -->

**Están corregidos dos fallos que arruinaron muchas partidas:** el juego podía cerrarse medio minuto después de que fallara una de sus funciones, y
el menú tomaba las direcciones del juego por grados cuando son radianes, de modo que cámaras, flechas y coches creados apuntaban hacia donde no debían.

<!-- own-topics:start -->
### La cárcel

<a href="images/1.0/prison-yard.webp"><img src="images/1.0/prison-yard.webp" alt="La cárcel" width="100%"></a>

<table>
<tr><td align="center" valign="top" width="50%"><a href="images/1.0/prison-station.webp"><img src="images/1.0/prison-station.webp" alt="La comisaría de Hamlet"></a><br><sub>La comisaría de Hamlet</sub></td><td align="center" valign="top" width="50%"><a href="images/1.0/prison-bars.webp"><img src="images/1.0/prison-bars.webp" alt="Entre rejas"></a><br><sub>Entre rejas</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="images/1.0/prison-dog.webp"><img src="images/1.0/prison-dog.webp" alt="Guardia, presos y perro"></a><br><sub>Guardia, presos y perro</sub></td><td align="center" valign="top" width="50%"><a href="images/1.0/prison-night.webp"><img src="images/1.0/prison-night.webp" alt="El patio de noche"></a><br><sub>El patio de noche</sub></td></tr>
</table>

Una detención ya no tiene que acabar con la pantalla en negro. La nueva parte *Prisión* (Prison) de Better Life te pregunta si quieres cumplir una condena corta en Hamlet, en los lugares que ya tiene el juego.

- **Tú decides:** sin un sí no pasa nada
- **El recorrido:** primero la comisaría, luego el patio; de 1 a 10 minutos, 3 por defecto
- **Un día de verdad:** recuento, desayuno, trabajo, patio, cena, cierre; el trabajo y la buena conducta la acortan
- **Fianza** en cualquier momento, pero solo tras preguntarte
- **Si mueres allí,** despiertas en la enfermería y la condena sigue
- ***Probar*** lo enseña todo sin detención y sin fianza

<sub>Imágenes: los lugares reales del juego, tomadas al medirlos. La prueba automática recorrió todo el proceso de una versión anterior en diciembre de 2026; el día con sus horas es más nuevo, y nadie ha jugado todavía una condena a mano.</sub>

### Un mapa del mundo con nombres

<table>
<tr><td align="center" valign="top" width="50%"><a href="images/1.0/map-leonida-es.webp"><img src="images/1.0/map-leonida-es.webp" alt="Todo el estado"></a><br><sub>Todo el estado</sub></td><td align="center" valign="top" width="50%"><a href="images/1.0/map-vice-city.webp"><img src="images/1.0/map-vice-city.webp" alt="Acercado a Vice City"></a><br><sub>Acercado a Vice City</sub></td></tr>
</table>

El mapa del menú de pausa recibe nombres: cuanto más te acercas, más aparecen.

- **726 nombres**: ciudades, barrios, condados, aguas, islas, autopistas y calles
- **Los nombres siguen su calle**, los números van en señales
- **Un simple archivo de texto:** cambia nombres, tradúcelos o añade tu propio paquete con el juego en marcha
- **2423 lugares reales** de 46 tipos con símbolo, nombre y distancia cerca de ti, en la parte *Marcadores del mapa* (Map markers)

<sub>Imágenes: una vista previa sobre un mapa propio, dibujado con datos abiertos (gtadb.org, CC BY 4.0), no el mapa del juego. Activados desde el principio.</sub>
<!-- own-topics:end -->

## Galería

<!-- gallery:start -->
**Imágenes reales del juego**

<table>
<tr><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-01-vehicle-front.webp"><img src="gallery-1.0/thumb-game-01-vehicle-front.webp" alt="En el juego: el estudio de vehículos"></a><br><b>En el juego: el estudio de vehículos</b><br><sub>Tu propio coche en el elevador, filmado por la cámara del juego.</sub></td><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-04-wardrobe.webp"><img src="gallery-1.0/thumb-game-04-wardrobe.webp" alt="En el juego: el vestuario"></a><br><b>En el juego: el vestuario</b><br><sub>A la izquierda lo que llevas, a la derecha el catálogo.</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-06-spawned-vehicle.webp"><img src="gallery-1.0/thumb-game-06-spawned-vehicle.webp" alt="En el juego: un vehículo de servicio"></a><br><b>En el juego: un vehículo de servicio</b><br><sub>El Police Brigade de la página del garaje, con velocímetro y widgets de clima y de estado.</sub></td><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-08-widgets-driving.webp"><img src="gallery-1.0/thumb-game-08-widgets-driving.webp" alt="En el juego: en la carretera"></a><br><b>En el juego: en la carretera</b><br><sub>Arriba, el nombre de la calle. Abajo, el velocímetro con límite de velocidad y control de crucero.</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-10-talk.webp"><img src="gallery-1.0/thumb-game-10-talk.webp" alt="En el juego: una charla en la calle"></a><br><b>En el juego: una charla en la calle</b><br><sub>Alguien te pide comida: invítale, quítale el dinero o di que no.</sub></td><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-11-call.webp"><img src="gallery-1.0/thumb-game-11-call.webp" alt="En el juego: una llamada"></a><br><b>En el juego: una llamada</b><br><sub>Responde con una tecla o déjalo pasar.</sub></td></tr>
</table>

**Generadas con el menú, sin el juego**

<table>
<tr><td align="center" valign="top" width="33%"><a href="gallery-1.0/mod-01-library.webp"><img src="gallery-1.0/thumb-mod-01-library.webp" alt="Biblioteca de mods"></a><br><b>Biblioteca de mods</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/menu-12-vehicle-hangar.webp"><img src="gallery-1.0/thumb-menu-12-vehicle-hangar.webp" alt="Vehículo: hangar"></a><br><b>Vehículo: hangar</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/launch-02-profile.webp"><img src="gallery-1.0/thumb-launch-02-profile.webp" alt="Pantalla de inicio: tu forma de jugar"></a><br><b>Pantalla de inicio: tu forma de jugar</b></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="gallery-1.0/studio-03-weapon-parts.webp"><img src="gallery-1.0/thumb-studio-03-weapon-parts.webp" alt="Estudio de armas: piezas"></a><br><b>Estudio de armas: piezas</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/studio-07-inspector-people.webp"><img src="gallery-1.0/thumb-studio-07-inspector-people.webp" alt="Inspector: personas"></a><br><b>Inspector: personas</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/phone-01-apps.webp"><img src="gallery-1.0/thumb-phone-01-apps.webp" alt="Apps del teléfono: inicio, banco, inversión"></a><br><b>Apps del teléfono: inicio, banco, inversión</b></td></tr>
</table>

**[Las 92 imágenes de esta versión](GALLERY.es.md)**
<!-- gallery:end -->

### Galerías anteriores

<!-- las galerías de las versiones anteriores a 1.0.0 se conservan, cerradas hasta que alguien haga clic -->
<details>
<summary><b>Versiones 0.5 a 0.9: el menú página a página</b> – 37 imágenes, haz clic para abrir</summary>

Generadas con el menú de entonces, sin el juego.

<table>
<tr><td align="center" width="33%"><a href="gallery/01-01-home-now.webp"><img src="gallery/01-01-home-now.webp" alt="HOME › Now"></a><br><sub>HOME › Now</sub></td><td align="center" width="33%"><a href="gallery/02-01-me-vitals.webp"><img src="gallery/02-01-me-vitals.webp" alt="ME › Vitals"></a><br><sub>ME › Vitals</sub></td><td align="center" width="33%"><a href="gallery/02-02-me-moves.webp"><img src="gallery/02-02-me-moves.webp" alt="ME › Moves"></a><br><sub>ME › Moves</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/02-03-me-wanted.webp"><img src="gallery/02-03-me-wanted.webp" alt="ME › Wanted"></a><br><sub>ME › Wanted</sub></td><td align="center" width="33%"><a href="gallery/02-04-me-look.webp"><img src="gallery/02-04-me-look.webp" alt="ME › Look"></a><br><sub>ME › Look</sub></td><td align="center" width="33%"><a href="gallery/02-05-me-view.webp"><img src="gallery/02-05-me-view.webp" alt="ME › View"></a><br><sub>ME › View</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/03-01-inventory-weapons.webp"><img src="gallery/03-01-inventory-weapons.webp" alt="INVENTORY › Weapons"></a><br><sub>INVENTORY › Weapons</sub></td><td align="center" width="33%"><a href="gallery/03-02-inventory-workshop.webp"><img src="gallery/03-02-inventory-workshop.webp" alt="INVENTORY › Workshop"></a><br><sub>INVENTORY › Workshop</sub></td><td align="center" width="33%"><a href="gallery/03-03-inventory-items-money.webp"><img src="gallery/03-03-inventory-items-money.webp" alt="INVENTORY › Items & money"></a><br><sub>INVENTORY › Items & money</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/04-01-vehicle-this-vehicle.webp"><img src="gallery/04-01-vehicle-this-vehicle.webp" alt="VEHICLE › This vehicle"></a><br><sub>VEHICLE › This vehicle</sub></td><td align="center" width="33%"><a href="gallery/04-02-vehicle-handling.webp"><img src="gallery/04-02-vehicle-handling.webp" alt="VEHICLE › Handling"></a><br><sub>VEHICLE › Handling</sub></td><td align="center" width="33%"><a href="gallery/04-03-vehicle-garage.webp"><img src="gallery/04-03-vehicle-garage.webp" alt="VEHICLE › Garage"></a><br><sub>VEHICLE › Garage</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/04-04-vehicle-hangar.webp"><img src="gallery/04-04-vehicle-hangar.webp" alt="VEHICLE › Hangar"></a><br><sub>VEHICLE › Hangar</sub></td><td align="center" width="33%"><a href="gallery/04-04-vehicle-hangar-workspace.webp"><img src="gallery/04-04-vehicle-hangar-workspace.webp" alt="VEHICLE › Hangar – workspace"></a><br><sub>VEHICLE › Hangar – workspace</sub></td><td align="center" width="33%"><a href="gallery/04-05-vehicle-workshop.webp"><img src="gallery/04-05-vehicle-workshop.webp" alt="VEHICLE › Workshop"></a><br><sub>VEHICLE › Workshop</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/05-01-travel-go-to.webp"><img src="gallery/05-01-travel-go-to.webp" alt="TRAVEL › Go to"></a><br><sub>TRAVEL › Go to</sub></td><td align="center" width="33%"><a href="gallery/05-02-travel-places.webp"><img src="gallery/05-02-travel-places.webp" alt="TRAVEL › Places"></a><br><sub>TRAVEL › Places</sub></td><td align="center" width="33%"><a href="gallery/06-01-people-nearby.webp"><img src="gallery/06-01-people-nearby.webp" alt="PEOPLE › Nearby"></a><br><sub>PEOPLE › Nearby</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/06-02-people-crowd.webp"><img src="gallery/06-02-people-crowd.webp" alt="PEOPLE › Crowd"></a><br><sub>PEOPLE › Crowd</sub></td><td align="center" width="33%"><a href="gallery/06-03-people-bodyguards.webp"><img src="gallery/06-03-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td><td align="center" width="33%"><a href="gallery/06-04-people-spawn.webp"><img src="gallery/06-04-people-spawn.webp" alt="PEOPLE › Spawn"></a><br><sub>PEOPLE › Spawn</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/06-04-people-spawn-workspace.webp"><img src="gallery/06-04-people-spawn-workspace.webp" alt="PEOPLE › Spawn – workspace"></a><br><sub>PEOPLE › Spawn – workspace</sub></td><td align="center" width="33%"><a href="gallery/07-01-world-time-weather.webp"><img src="gallery/07-01-world-time-weather.webp" alt="WORLD › Time & weather"></a><br><sub>WORLD › Time & weather</sub></td><td align="center" width="33%"><a href="gallery/07-02-world-city.webp"><img src="gallery/07-02-world-city.webp" alt="WORLD › City"></a><br><sub>WORLD › City</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/07-03-world-build.webp"><img src="gallery/07-03-world-build.webp" alt="WORLD › Build"></a><br><sub>WORLD › Build</sub></td><td align="center" width="33%"><a href="gallery/07-04-world-story.webp"><img src="gallery/07-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td><td align="center" width="33%"><a href="gallery/08-01-mods-built-in.webp"><img src="gallery/08-01-mods-built-in.webp" alt="MODS › Built-in"></a><br><sub>MODS › Built-in</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/08-02-mods-lua-scripts.webp"><img src="gallery/08-02-mods-lua-scripts.webp" alt="MODS › Lua scripts"></a><br><sub>MODS › Lua scripts</sub></td><td align="center" width="33%"><a href="gallery/09-01-research-discovery.webp"><img src="gallery/09-01-research-discovery.webp" alt="RESEARCH › Discovery"></a><br><sub>RESEARCH › Discovery</sub></td><td align="center" width="33%"><a href="gallery/09-02-research-libraries.webp"><img src="gallery/09-02-research-libraries.webp" alt="RESEARCH › Libraries"></a><br><sub>RESEARCH › Libraries</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/09-03-research-explorer.webp"><img src="gallery/09-03-research-explorer.webp" alt="RESEARCH › Explorer"></a><br><sub>RESEARCH › Explorer</sub></td><td align="center" width="33%"><a href="gallery/09-04-research-signals.webp"><img src="gallery/09-04-research-signals.webp" alt="RESEARCH › Signals"></a><br><sub>RESEARCH › Signals</sub></td><td align="center" width="33%"><a href="gallery/09-05-research-known-gaps.webp"><img src="gallery/09-05-research-known-gaps.webp" alt="RESEARCH › Known gaps"></a><br><sub>RESEARCH › Known gaps</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/10-01-settings-menu.webp"><img src="gallery/10-01-settings-menu.webp" alt="SETTINGS › Menu"></a><br><sub>SETTINGS › Menu</sub></td><td align="center" width="33%"><a href="gallery/10-02-settings-labs.webp"><img src="gallery/10-02-settings-labs.webp" alt="SETTINGS › Labs"></a><br><sub>SETTINGS › Labs</sub></td><td align="center" width="33%"><a href="gallery/10-03-settings-system.webp"><img src="gallery/10-03-settings-system.webp" alt="SETTINGS › System"></a><br><sub>SETTINGS › System</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/10-04-settings-about.webp"><img src="gallery/10-04-settings-about.webp" alt="SETTINGS › About"></a><br><sub>SETTINGS › About</sub></td></tr>
</table>

</details>

<details>
<summary><b>Versión 0.4: la disposición anterior</b> – 51 imágenes, haz clic para abrir</summary>

Generadas con el menú de entonces, sin el juego.

<table>
<tr><td align="center" width="33%"><a href="gallery-0.4/01-01-home-home.webp"><img src="gallery-0.4/01-01-home-home.webp" alt="HOME › Home"></a><br><sub>HOME › Home</sub></td><td align="center" width="33%"><a href="gallery-0.4/02-01-player-player-vitals.webp"><img src="gallery-0.4/02-01-player-player-vitals.webp" alt="PLAYER › Player & Vitals"></a><br><sub>PLAYER › Player & Vitals</sub></td><td align="center" width="33%"><a href="gallery-0.4/02-02-player-wanted-police.webp"><img src="gallery-0.4/02-02-player-wanted-police.webp" alt="PLAYER › Wanted & Police"></a><br><sub>PLAYER › Wanted & Police</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/02-03-player-cash-banking.webp"><img src="gallery-0.4/02-03-player-cash-banking.webp" alt="PLAYER › Cash & Banking"></a><br><sub>PLAYER › Cash & Banking</sub></td><td align="center" width="33%"><a href="gallery-0.4/02-04-player-weapons-loadouts.webp"><img src="gallery-0.4/02-04-player-weapons-loadouts.webp" alt="PLAYER › Weapons & Loadouts"></a><br><sub>PLAYER › Weapons & Loadouts</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-01-arsenal-give-weapon.webp"><img src="gallery-0.4/03-01-arsenal-give-weapon.webp" alt="ARSENAL › Give Weapon"></a><br><sub>ARSENAL › Give Weapon</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/03-02-arsenal-weapon-library.webp"><img src="gallery-0.4/03-02-arsenal-weapon-library.webp" alt="ARSENAL › Weapon Library"></a><br><sub>ARSENAL › Weapon Library</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-02-arsenal-weapon-library-workspace.webp"><img src="gallery-0.4/03-02-arsenal-weapon-library-workspace.webp" alt="ARSENAL › Weapon Library – workspace"></a><br><sub>ARSENAL › Weapon Library – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-03-arsenal-customize-weapon.webp"><img src="gallery-0.4/03-03-arsenal-customize-weapon.webp" alt="ARSENAL › Customize Weapon"></a><br><sub>ARSENAL › Customize Weapon</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/03-04-arsenal-weapon-workshop.webp"><img src="gallery-0.4/03-04-arsenal-weapon-workshop.webp" alt="ARSENAL › Weapon Workshop"></a><br><sub>ARSENAL › Weapon Workshop</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-05-arsenal-give-items.webp"><img src="gallery-0.4/03-05-arsenal-give-items.webp" alt="ARSENAL › Give Items"></a><br><sub>ARSENAL › Give Items</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-01-garage-vehicle-condition.webp"><img src="gallery-0.4/04-01-garage-vehicle-condition.webp" alt="GARAGE › Vehicle Condition"></a><br><sub>GARAGE › Vehicle Condition</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/04-02-garage-driving.webp"><img src="gallery-0.4/04-02-garage-driving.webp" alt="GARAGE › Driving"></a><br><sub>GARAGE › Driving</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-03-garage-saved-cars.webp"><img src="gallery-0.4/04-03-garage-saved-cars.webp" alt="GARAGE › Saved Cars"></a><br><sub>GARAGE › Saved Cars</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-04-garage-vehicle-hangar.webp"><img src="gallery-0.4/04-04-garage-vehicle-hangar.webp" alt="GARAGE › Vehicle Hangar"></a><br><sub>GARAGE › Vehicle Hangar</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp"><img src="gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp" alt="GARAGE › Vehicle Hangar – workspace"></a><br><sub>GARAGE › Vehicle Hangar – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-05-garage-vehicle-workshop.webp"><img src="gallery-0.4/04-05-garage-vehicle-workshop.webp" alt="GARAGE › Vehicle Workshop"></a><br><sub>GARAGE › Vehicle Workshop</sub></td><td align="center" width="33%"><a href="gallery-0.4/05-01-travel-teleport-places.webp"><img src="gallery-0.4/05-01-travel-teleport-places.webp" alt="TRAVEL › Teleport & Places"></a><br><sub>TRAVEL › Teleport & Places</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/05-02-travel-saved-positions.webp"><img src="gallery-0.4/05-02-travel-saved-positions.webp" alt="TRAVEL › Saved Positions"></a><br><sub>TRAVEL › Saved Positions</sub></td><td align="center" width="33%"><a href="gallery-0.4/05-03-travel-landmarks.webp"><img src="gallery-0.4/05-03-travel-landmarks.webp" alt="TRAVEL › Landmarks"></a><br><sub>TRAVEL › Landmarks</sub></td><td align="center" width="33%"><a href="gallery-0.4/06-01-world-time.webp"><img src="gallery-0.4/06-01-world-time.webp" alt="WORLD › Time"></a><br><sub>WORLD › Time</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/06-02-world-weather.webp"><img src="gallery-0.4/06-02-world-weather.webp" alt="WORLD › Weather"></a><br><sub>WORLD › Weather</sub></td><td align="center" width="33%"><a href="gallery-0.4/06-03-world-world-traffic.webp"><img src="gallery-0.4/06-03-world-world-traffic.webp" alt="WORLD › World & Traffic"></a><br><sub>WORLD › World & Traffic</sub></td><td align="center" width="33%"><a href="gallery-0.4/06-04-world-story.webp"><img src="gallery-0.4/06-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/07-01-people-people-nearby.webp"><img src="gallery-0.4/07-01-people-people-nearby.webp" alt="PEOPLE › People Nearby"></a><br><sub>PEOPLE › People Nearby</sub></td><td align="center" width="33%"><a href="gallery-0.4/07-02-people-bodyguards.webp"><img src="gallery-0.4/07-02-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td><td align="center" width="33%"><a href="gallery-0.4/07-03-people-clothing-library.webp"><img src="gallery-0.4/07-03-people-clothing-library.webp" alt="PEOPLE › Clothing Library"></a><br><sub>PEOPLE › Clothing Library</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/07-03-people-clothing-library-workspace.webp"><img src="gallery-0.4/07-03-people-clothing-library-workspace.webp" alt="PEOPLE › Clothing Library – workspace"></a><br><sub>PEOPLE › Clothing Library – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-01-discovery-npcs.webp"><img src="gallery-0.4/08-01-discovery-npcs.webp" alt="DISCOVERY › NPCs"></a><br><sub>DISCOVERY › NPCs</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-01-discovery-npcs-workspace.webp"><img src="gallery-0.4/08-01-discovery-npcs-workspace.webp" alt="DISCOVERY › NPCs – workspace"></a><br><sub>DISCOVERY › NPCs – workspace</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/08-02-discovery-animals.webp"><img src="gallery-0.4/08-02-discovery-animals.webp" alt="DISCOVERY › Animals"></a><br><sub>DISCOVERY › Animals</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-02-discovery-animals-workspace.webp"><img src="gallery-0.4/08-02-discovery-animals-workspace.webp" alt="DISCOVERY › Animals – workspace"></a><br><sub>DISCOVERY › Animals – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-03-discovery-props.webp"><img src="gallery-0.4/08-03-discovery-props.webp" alt="DISCOVERY › Props"></a><br><sub>DISCOVERY › Props</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/08-03-discovery-props-workspace.webp"><img src="gallery-0.4/08-03-discovery-props-workspace.webp" alt="DISCOVERY › Props – workspace"></a><br><sub>DISCOVERY › Props – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-04-discovery-prop-editor.webp"><img src="gallery-0.4/08-04-discovery-prop-editor.webp" alt="DISCOVERY › Prop Editor"></a><br><sub>DISCOVERY › Prop Editor</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-05-discovery-candidates.webp"><img src="gallery-0.4/08-05-discovery-candidates.webp" alt="DISCOVERY › Candidates"></a><br><sub>DISCOVERY › Candidates</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/08-05-discovery-candidates-workspace.webp"><img src="gallery-0.4/08-05-discovery-candidates-workspace.webp" alt="DISCOVERY › Candidates – workspace"></a><br><sub>DISCOVERY › Candidates – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-01-tools-explorer.webp"><img src="gallery-0.4/09-01-tools-explorer.webp" alt="TOOLS › Explorer"></a><br><sub>TOOLS › Explorer</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-02-tools-signal-recorder.webp"><img src="gallery-0.4/09-02-tools-signal-recorder.webp" alt="TOOLS › Signal Recorder"></a><br><sub>TOOLS › Signal Recorder</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/09-02-tools-signal-recorder-workspace.webp"><img src="gallery-0.4/09-02-tools-signal-recorder-workspace.webp" alt="TOOLS › Signal Recorder – workspace"></a><br><sub>TOOLS › Signal Recorder – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-03-tools-logger.webp"><img src="gallery-0.4/09-03-tools-logger.webp" alt="TOOLS › Logger"></a><br><sub>TOOLS › Logger</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-03-tools-logger-workspace.webp"><img src="gallery-0.4/09-03-tools-logger-workspace.webp" alt="TOOLS › Logger – workspace"></a><br><sub>TOOLS › Logger – workspace</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/09-04-tools-lua-mods.webp"><img src="gallery-0.4/09-04-tools-lua-mods.webp" alt="TOOLS › Lua Mods"></a><br><sub>TOOLS › Lua Mods</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-05-tools-mod-page.webp"><img src="gallery-0.4/09-05-tools-mod-page.webp" alt="TOOLS › Mod Page"></a><br><sub>TOOLS › Mod Page</sub></td><td align="center" width="33%"><a href="gallery-0.4/10-01-system-display.webp"><img src="gallery-0.4/10-01-system-display.webp" alt="SYSTEM › Display"></a><br><sub>SYSTEM › Display</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/10-02-system-settings.webp"><img src="gallery-0.4/10-02-system-settings.webp" alt="SYSTEM › Settings"></a><br><sub>SYSTEM › Settings</sub></td><td align="center" width="33%"><a href="gallery-0.4/10-03-system-menu-keys.webp"><img src="gallery-0.4/10-03-system-menu-keys.webp" alt="SYSTEM › Menu Keys"></a><br><sub>SYSTEM › Menu Keys</sub></td><td align="center" width="33%"><a href="gallery-0.4/10-04-system-labs.webp"><img src="gallery-0.4/10-04-system-labs.webp" alt="SYSTEM › Labs"></a><br><sub>SYSTEM › Labs</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/10-05-system-about.webp"><img src="gallery-0.4/10-05-system-about.webp" alt="SYSTEM › About"></a><br><sub>SYSTEM › About</sub></td><td align="center" width="33%"><a href="gallery-0.4/11-01-credits-credits-legal.webp"><img src="gallery-0.4/11-01-credits-credits-legal.webp" alt="CREDITS › Credits & Legal"></a><br><sub>CREDITS › Credits & Legal</sub></td><td align="center" width="33%"><a href="gallery-0.4/11-02-credits-special-thanks.webp"><img src="gallery-0.4/11-02-credits-special-thanks.webp" alt="CREDITS › Special Thanks"></a><br><sub>CREDITS › Special Thanks</sub></td></tr>
</table>

</details>

## De un vistazo

| Grupo | Qué contiene |
|---|---|
| **INICIO** | lo que está encendido ahora, tus filas fijadas (Num + fija una), las últimas filas usadas y las estadísticas de la sesión |
| **YO** | invulnerabilidad y constantes vitales, sin daño, sin caídas, regeneración, valores de entrenamiento (fijar, máximo, bajo, congelar), carrera rápida, supersalto, onda de choque, sigilo, gestos; nivel de búsqueda, seis estrellas y reacciones de la policía; conjuntos de ropa y armas con una pulsación; el editor de personaje con cuerpo, medidas y armario (más de 4800 prendas), los uniformes del juego y las piezas de cada uno; widgets, cámara, cámara libre y filtros de imagen |
| **INVENTARIO** | 117 armas por la vía del propio juego, conjuntos de armas, munición, efectos de impacto (explosivo, incendiario, teletransporte, borrar y empujar), el taller de armas con piezas, acabados y camuflajes; dinero a la cartera y al banco con las funciones del juego, más de 1600 objetos para dar |
| **VEHÍCULO** | reparación, protección, puertas, luces, intermitentes y motor; conducción, agarre, velocidad, combustible y nitro; juegos de neumáticos, altura y caída; el garaje con tus vehículos y coches guardados como tarjetas, cada garaje como una cuadrícula de 10 plazas, versiones de policía y de servicio, coches de policía para quedarte; el hangar con clases e imágenes; el taller de vehículos |
| **VIAJE** | teletransporte al punto de ruta que aterriza en el suelo, teletransporte hacia donde miras, conducción automática, saltos cortos, lugares propios con nombre sin límite, 178 lugares que merece la pena ver y los 149 puntos de inicio de las misiones |
| **GENTE** | gente cercana (órdenes para una persona) y el menú de conversación, cómo reacciona la multitud y órdenes para todos alrededor, hasta 20 guardaespaldas, el catálogo de personas y animales |
| **MUNDO** | hora, velocidad del juego y clima (con la corrección del clima), olas y nivel del agua, sucesos, tráfico y peatones, disturbios y guerra civil, interiores, objetos y su editor, herramientas de historia y relaciones, congelar el tiempo de las misiones |
| **MODS** | la biblioteca de mods, un gestor de mods: cada mod de Lua con su imagen, interruptores, ajustes, teclas, guía y registro; el orden de carga, perfiles, una revisión de problemas, recarga sin reiniciar |
| **INVESTIGAR** | el Discovery Logger y sus candidatos, recarga de bibliotecas, explorador de entidades, grabador de señales, carencias conocidas |
| **AJUSTES** | idioma, diseño del panel y minibarra, una tecla propia para cualquier fila, Labs y creación desde las bibliotecas, ajustes guardados, el registro de rendimiento, cambios, créditos y datos para informes de error; la lista de pruebas y las pruebas de los mods para quienes prueban |

### Todas las funciones

Cada fila del menú con su estado está en **[FEATURES.md](FEATURES.md)**, generada a partir del código. La
[wiki](https://github.com/BattleOnTheRock/VINCO/wiki) tiene la misma lista con las especificaciones.

<!-- features:start -->
| Grupo | Filas | Confirmadas en el juego | En pruebas | Lab |
|---|---:|---:|---:|---:|
| [**HOME**](FEATURES.md#home) | se crea al abrirla | – | – | – |
| [**ME**](FEATURES.md#me) | 220 | 71 | 55 | 24 |
| [**INVENTORY**](FEATURES.md#inventory) | 26 | 12 | 3 | 1 |
| [**VEHICLE**](FEATURES.md#vehicle) | 118 | 44 | 26 | 22 |
| [**TRAVEL**](FEATURES.md#travel) | 27 | 21 | 2 | – |
| [**PEOPLE**](FEATURES.md#people) | 51 | 27 | 4 | 1 |
| [**WORLD**](FEATURES.md#world) | 92 | 35 | 5 | 19 |
| [**MODS**](FEATURES.md#mods) | se crea al abrirla | – | – | – |
| [**RESEARCH**](FEATURES.md#research) | 50 | 31 | – | 3 |
| [**SETTINGS**](FEATURES.md#settings) | 57 | 14 | 9 | 10 |
<!-- features:end -->

*Confirmadas en el juego* = alguien vio que funcionan o una prueba en el juego lo midió. *En pruebas* = hechas, a la espera de eso. *Lab* = un experimento, bloqueado hasta
que enciendas Labs. Las demás filas están publicadas sin una confirmación registrada. Una confirmación es de la versión en la que se vio; el programa que hay detrás de
las filas se escribió de nuevo para la 1.0.0. Una fila que está en dos sitios del menú cuenta una sola vez.

## Widgets

Indicadores propios de VINCØ sobre la imagen del juego. Cada uno tiene su interruptor en *YO › Vista*, hay hasta ocho diseños y se mueven con el ratón.
**[Todos los widgets, las aplicaciones del teléfono y el mapa en detalle](WIDGETS.md)**

![Velocímetro con control de crucero, banner de navegación y widget del clima](images/hud-speedometer.webp)

<sub>Dibujo, no captura: compuesto con la imagen de los widgets y la disposición del juego, con valores de un viaje de ejemplo.</sub>

| En la carretera | A tu alrededor | Sobre ti |
|---|---|---|
| velocímetro con ordenador de viaje, control de crucero y límite de velocidad | el clima, con temperatura y lo que viene después | salud, resistencia, concentración, hambre, sed, descanso |
| banner de navegación con el próximo giro | brújula y nombres de calles | nivel de búsqueda y policía |
| flechas de ruta en la carretera, cámara de marcha atrás | nombres en el mapa del mundo | arma, munición, punto de mira, dinero |
| tu propia radio (en pruebas) | un minimapa propio (en pruebas) | hallazgos, armas que llevas, reloj (en pruebas) |

Cuáles quieres y dónde, lo eliges en la pantalla de inicio antes de que empiece el juego (en pruebas): *Estándar*, sin minimapa; *Estándar con ayuda*,
con minimapa; *Solo los del juego*; *Todo*, o tu propia selección. Ningún valor aparece dos veces, y lo que no hace falta en una pelea o una
conversación se retira.

| Noche | Día, con lluvia |
|---|---|
| ![Flechas de ruta de noche en la autopista, con valores de la historia, clima, navegación y velocímetro](images/route-arrows-night.webp) | ![Flechas de ruta bajo la lluvia, hacia el carril de salida](images/route-arrows-day.webp) |

<sub>Imágenes reales del juego, 2026-12-20.</sub>

## Mods

Con VINCØ vienen treinta y tres mods de Lua: treinta y dos sueltos y el paquete *Better Life* con 59 partes. La versión 1.0.0 tiene veinte y 49 de ellos; los demás llegaron con la 1.1.0. Son **trabajo propio del autor**, en algunos puntos con ideas, listas y datos abiertos de otros que se nombran en los
[créditos](../CREDITS.md) y en los [avisos](../NOTICE.md). Todos están apagados hasta que los enciendas en *MODS › Biblioteca*.

> [!NOTE]
> **Todos los mods de Lua están en pruebas.** Superan las pruebas automáticas fuera del juego. Cada uno pasó también por su propia prueba en el juego, entre el 26 y el 30 de diciembre de 2026, y la mayoría se volvió a cambiar desde entonces; la mayor parte de lo que hacen aún no la ha observado nadie.
> Tus informes deciden qué cuenta como confirmado.

**Hasta dónde están conectados:** de 91 mods y partes, 63 están conectados 🟢 y 28 en parte 🟡; ninguno es solo una base 🔴. Qué falta en cada uno:
**[lo que aún no está conectado](releases/1.1.0.es.md#lo-que-aún-no-está-conectado)**.

| Mod | Qué hace |
|---|---|
| **Better Life** | el paquete: *Tu vida* (necesidades, heridas, desangrarse, casa y sueño, vecinos, economía, agenda, trabajo, carné de conducir, permisos de armas, tiendas, pequeños negocios, amistades, noches de fiesta, casino, acampada y caza, autocaravana, inventario), *La ciudad* (tráfico, normas de tráfico, vida en la calle, policía, juzgado y cárcel, gente que contesta y habla contigo, noticias, tormentas, hospital, escenas del crimen, servicios de la ciudad), *Conducción* (control de crucero, flechas de ruta, cuidado del coche, compraventa de coches, concesionarios), las aplicaciones del teléfono y todos los indicadores |
| **Partner**, **Crew**, **Pet dog** | compañía que te sigue, te ayuda, te defiende y viaja contigo: pareja, equipo, perro |
| **Courier jobs**, **Taxi fares**, **City jobs**, **City careers** | trabajo: paquetes, pasajeros, bomberos, ambulancia, autobús y asistencia en carretera; correos, papeles del juzgado, vigilancia, basura y camión |
| **Air service**, **Harbour jobs** | trabajo en el aire y en el agua: pasajeros, búsquedas, mercancías, barcos y peces |
| **My plane**, **My boat**, **Doors** | aviones y barcos propios que se quedan donde los dejas; abrir o cerrar con llave una puerta real |
| **Big jobs**, **Cases**, **Arena**, **City hack** | tres objetivos para ti y tu equipo; pequeños casos por resolver; oleadas de rivales; coches y cajeros que alteras con el móvil |
| **Police duty**, **Bounty** | del lado de la ley, o cobrar por escapar de ella |
| **Speed records**, **Train driver** | cuarto de milla, distancia de frenado y saltos; conducir los trenes |
| **Photo mode**, **Come back here** | parar el mundo para una foto; volver a donde estabas después de cargar |
| **Hits and falls**, **Firefights** | la gente reacciona según dónde recibe el golpe; rivales que se cubren y trabajan juntos |
| **Outbreak** | los no muertos en la ciudad, por una noche o como campaña; después todo queda como estaba |
| **Street race**, **Match day**, **Strange Leonida**, **Film** | carreras callejeras; días de partido en el estadio; enigmas por todo el estado; recorridos de cámara para tus clips |
| **Chaos**, **Sandbox guns** | tornado, agujero negro, meteoros, terremoto; armas que derriban, congelan o hacen flotar |
| **Collector** | lo que llevas en la bolsa, lo que ya tuviste y lo que falta. Pregunta al juego en marcha qué hay; nadie ha comparado aún sus cuentas con la bolsa a mano, consulta los [problemas conocidos](#problemas-conocidos-y-trabajo-pendiente) |

### Mods nuevos sin un menú nuevo

Cada versión trae también los mods por separado, como `VINCO-<versión>-mods-only.zip`. Lo consigues desde [Antes de descargar](DOWNLOAD.es.md).

- **Quién lo necesita:** quien tiene VINCØ 1.1 o posterior y quiere mods más nuevos. En el paquete principal ya vienen incluidos.
- **Cómo:** cierra el juego, descomprime y ejecuta `install-vinco.ps1` con `-ModsOnly`. El script compara cada archivo con las sumas de verificación, hace una copia de seguridad y no toca tus ajustes, lo que has guardado ni los mods de otros. Los pasos están en `READ-ME-MODS-ONLY.txt`.
- **Auténtico o no:** la lista de los archivos está firmada por nosotros. El menú comprueba la firma y muestra como cambiado un mod cambiado.
- **Desde el propio menú: aún no en la 1.1.** Se está trabajando en un botón que traiga mods nuevos. Los descargará de las versiones de este repositorio, solo cuando lo pulses, y pasará primero por una beta. No mantenemos para ello ningún servidor ni base de datos propios.

**[Cada mod y cada parte en detalle](MOD-GUIDE.es.md)** · [planes para los mods](MOD-PLANS.md) · [escribe el tuyo](lua-api.md) · [ejemplos](../examples)

## Requisitos

| | |
|---|---|
| Juego | GTA VI, versión de Xbox Series («Scarlett») **1.0.2.1** (marca de tiempo PE **1794606036**). Otras versiones no son compatibles: las filas que usan direcciones del juego comprueban antes el código y se niegan |
| Modo | solo el modo historia, sin conexión |
| Capa | VINCØ funciona dentro de una capa de compatibilidad que inicia el juego en PC. La capa carga un solo archivo nuestro, `VINCOHook.dll` |
| Entrada | ratón y teclado; un mando también puede manejar el menú (opcional, apagado al principio, sin probar) |

**VINCØ se prueba y desarrolla en [VODKA](https://github.com/skuza-oss/vodka) desde el 2026-12-19.** VODKA funciona bien con VINCØ y la usan muchos jugadores, por eso las
versiones nuevas se prueban primero allí. VINCØ sigue abierto a cualquier capa: las filas para cosas que VODKA también hace (por ejemplo,
la corrección del clima) se quedan en el menú porque a otras capas les faltan. CNF-Larp se probó hasta 0.5.0. VINCØ también reconoce
Tequila, otras variantes de Larp, VIctory y sus variantes; no están probadas.

**Linux:** confirmado con Wine / Proton y una capa que funcione en Linux, por ejemplo VODKA. Eso fue con versiones anteriores a la 1.0.0; el nuevo hook aún
no se ha probado allí. **Mac:** sin probar; solo puede funcionar con una capa que use CrossOver o Wine.

Todas las capas con sus carpetas de mods: [INSTALL.es.md](INSTALL.es.md#las-capas).

## Inicio rápido

1. **Juega primero la historia**, mejor al 100 %, y **haz una copia de tus partidas**. La primera página de la configuración antes del juego tiene un botón para ello; si no lo pulsas, la propia configuración hace la copia antes de escribir nada.
2. Lee [Antes de descargar](DOWNLOAD.es.md): algunos antivirus marcan VINCØ. El enlace a `VINCO-1.1.0-win64.zip` está en esa página. Obtén VINCØ solo de este repositorio.
3. Descomprímelo y cierra el juego. Copia todo lo que hay en su carpeta `mods` a la carpeta de mods de tu capa (VODKA: `mods` junto a `vodka.exe`), o
   deja que lo haga el script, que antes guarda una copia de seguridad:

   ```powershell
   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
   ```
4. Inicia el juego. La primera vez VINCØ muestra su licencia: acéptala, elige tu tipo de juego (más que hacer, caos, profundidad y rol, *La elección de los creadores* o solo el menú) y luego pulsa **F4** o **B**.

En la carpeta de mods quedan un archivo, `VINCOHook.dll`, una carpeta, `VINCO`, con todo lo demás nuestro, y los mods de Lua en `scripts`.

| | |
|---|---|
| **Actualizar** | ejecuta el script del nuevo archivo zip. Antes guarda la versión que tienes. A mano: copia lo mismo que arriba. El primer inicio copia tus ajustes a `mods\VINCO` y añade `.disabled` a los archivos de programa de la versión antigua. Tras actualizar a mano, puede que ese inicio solo ordene y te pida **iniciar el juego una vez más** |
| **Volver atrás** | el mismo script con `-Rollback` al final |
| **Desinstalar** | borra `VINCOHook.dll`, la carpeta `VINCO` (tus ajustes están dentro) y nuestros mods en `scripts` |
| **Compilarlo tú** | haz doble clic en `SETUP-AND-BUILD.bat` |

**Los plugins (`.asi`) hechos para ViceHook, VISE o ScriptHook VI** pueden funcionar si VINCØ tiene las funciones que piden (en pruebas: probado fuera del juego, todavía
ninguno real en él). Necesitan una pequeña descarga aparte, `VINCO-1.1.0-other-loaders.zip`, que aún no está disponible. Cada uno está apagado hasta que lo enciendas en *MODS › Biblioteca › Hechos para otros cargadores*. Más en
[COMPATIBILITY.es.md](COMPATIBILITY.es.md). Con la 1.0.0 no funcionan. Los mods de Lua que usan
`vh` siguen funcionando. Cada paso, la lista de mods antiguos, dónde están tus ajustes y las sumas de comprobación: **[INSTALL.es.md](INSTALL.es.md)**

## Controles

| Tecla | |
|---|---|
| **F4** o **B** | abrir / cerrar el menú |
| Ratón | elegir, encender, desplazarse |
| Num 8 / 2, Num 4 / 6, Num 5 | moverse, cambiar un valor, ejecutar |
| Num 0 o Esc | volver |
| Re Pág / Av Pág, Num 7 / 9 | grupo, pestaña |
| Num / | buscar en todas las filas |
| Num + / Num - | fijar una fila en *INICIO* / darle una tecla propia |

**¿Sin teclado numérico?** Las flechas, Intro y Retroceso hacen lo mismo, y se puede cambiar cualquier tecla. Todas las teclas, la biblioteca de mods,
los estudios y cómo se guardan los ajustes: **[USING.es.md](USING.es.md)**

## Usar el menú

- Funciona en todo el modo historia: a pie, en un vehículo, en misiones y en el menú de pausa. El juego sigue en marcha detrás.
- Diez grupos como pestañas arriba, sus páginas a la izquierda, filas en tarjetas. A la derecha se lee qué hace una fila, su estado y si es arriesgada.
- *Studio*, a la izquierda, abre los editores a pantalla completa; *Minibarra*, una barra pequeña que te deja seguir jugando.
- Los ajustes se guardan en `mods\VINCO`, en archivos llamados `VINCO_*.ini`. Más: [USING.es.md](USING.es.md#usar-el-menú)

## Labs y filas arriesgadas

Las filas con **[Lab]** son experimentos. Siguen bloqueadas hasta que enciendas *AJUSTES › Labs › Funciones experimentales*. Muchas aún no están
confirmadas en el juego; la descripción dice qué llama cada fila y qué se sabe.

Las filas que pueden cambiar el resto de tu partida están marcadas como **arriesgadas**: por ejemplo, dinero, estado de la historia y relaciones, tiempos de
misión, descubrir el mapa, decorados de interiores, el cambio de personaje, registrar un vehículo propio y el experimento del garaje. Tienen una línea roja y preguntan
antes. **Haz una copia de tu partida antes de probarlas.** La lista completa: [USING.es.md](USING.es.md#labs-y-filas-arriesgadas)

## Problemas conocidos y trabajo pendiente

**Se sabe que no funciona**

| Fila o mod | Estado |
|---|---|
| Imagen pequeña de la cámara de marcha atrás | queda vacía, así que gira toda la vista, y eso funciona |
| *Coleccionista* (Collector, mod de Lua) | pregunta al juego en marcha qué hay, en el idioma en que juegas. La versión anterior superó sus 60 comprobaciones el 2026-12-24; nadie ha comparado aún sus cuentas con la bolsa a mano. No conoce los lugares donde están las cosas |
| *Viajes* (Rides, mod de Lua) y la patrulla de *Servicios de la ciudad* (City services, mod de Lua) | en la prueba del 2026-12-24 ni los taxis ni la patrulla lograron llegar, junto a una carretera dividida |
| Daño de las armas, segundo método [Lab] | sin efecto. La fila normal *Daño de las armas* funciona |
| Visión nocturna [Lab] | el efecto del juego no arranca; *Filtro de visión › Visión noct. táctica* da ese aspecto |
| Los símbolos del mapa del propio juego, por tipos | no se pueden ocultar: el juego acepta la orden, su mapa sigue igual |
| Cara y forma de la cabeza, elegir emisora de radio | no se conoce ninguna forma que funcione en esta versión |

**Poco probado:** todos los mods de Lua, las aplicaciones del teléfono, los estudios, los nombres en el mapa del mundo y casi todo lo nuevo desde la 1.0.0. Una prueba
completa del programa terminado el 2026-12-24: 5718 comprobaciones superadas, 31 fallidas, 257 cuya imagen debe revisar una persona, 21 omitidas. Una comprobación superada no significa que alguien haya jugado con ello. Ningún hablante nativo ha revisado el español, y algunos mensajes
están solo en inglés.

En total, 80 filas son filas Lab y 255 filas tienen una confirmación en el juego. La lista entera, con todo lo previsto o a medio hacer:
**[KNOWN-ISSUES.es.md](KNOWN-ISSUES.es.md)**. Los informes con las líneas del registro son muy bienvenidos.

## Hoja de ruta y wiki

| Paso | De qué se trata |
|---|---|
| **1.0 Preview Alpha** (1.0.0) | la plataforma está en pie: menú, cargador de mods e interfaz de Lua. Aún no está todo confirmado en el juego |
| **[1.1](releases/1.1.0.es.md)** (1.1.0) | la vida diaria y la ley (antecedentes, permisos de armas, empleos fijos, oficinas, dinero, concesionarios, caza), mods que siguen a tus partidas, mejores herramientas para autores de mods, un estilo para todos los widgets, trabajo policial, primeros auxilios, lugares reales y un gestor de mods. Se probaron partes sueltas en el juego, no todo |
| **1.1.x** | confirmar y corregir |
| **Después** | protección en línea 0.1: el menú y los mods se apagan solos en una sesión en línea |
| **Más adelante** | lo que falta por ahora, más idiomas |

Qué tiene que alcanzar cada paso, qué falta del antiguo plan para 1.0 y qué hemos decidido no hacer: **[ROADMAP.md](../ROADMAP.md)**.
El plan para la vida diaria y la ley, que no es una promesa: **[docs/ROADMAP.md](ROADMAP.md)**

La **[wiki](https://github.com/BattleOnTheRock/VINCO/wiki)** se genera a partir de este repositorio: cada grupo del menú con el estado de cada fila, las
[especificaciones](../specs/features.toml), la tabla de pruebas, la interfaz de Lua y las preguntas frecuentes. Las mismas páginas están en
[`docs/wiki`](wiki/Home.md).

**¿Quieres ayudar? Deja que el juego se pruebe solo.** Nuestros scripts de prueba son descargas propias junto a cada versión: la *versión de prueba*, que lo recorre todo sola, y las *pruebas de los mods* para la versión con la que juegas. [Qué hacen, cómo se usan y cómo se quitan](../tests-in-game/README.md) (en inglés). En la 1.0.0 todavía están en el propio menú ([cómo se hace](releases/1.0.0.es.md#ayúdanos-deja-que-el-juego-se-pruebe-solo)). O prueba algo tú y escribe lo que has visto: [cómo se prueba](BETA.md),
[formularios de incidencias](https://github.com/BattleOnTheRock/VINCO/issues/new/choose).

## Privacidad y seguridad

- **Dos accesos a la red, ambos solo si tú quieres.** El primero es la **búsqueda de actualizaciones**. Está **apagada de
  forma predeterminada**: solo con *Buscar actualizaciones al iniciar* encendido, o cuando pulsas *Buscar actualizaciones ahora* (*AJUSTES › Sistema ›
  Actualizaciones*), hace una petición HTTPS a la lista pública de versiones de VINCØ en GitHub (`api.github.com/repos/BattleOnTheRock/VINCO/releases`). La
  petición no lleva datos sobre ti ni sobre tu PC: es un GET simple con el nombre genérico `VINCO-update-check`; como en cualquier petición web, GitHub ve tu
  dirección IP. Solo lee los nombres de las versiones, nunca descarga ni instala nada, y el resultado va al registro. El segundo son los **informes de prueba**, en el punto siguiente. Sin tu sí,
  ningún registro ni informe sale de tu PC, salvo que lo copies tú. `VINCOHook.dll` no tiene código de red. Solo la compilación usa la red: descarga sus dos bibliotecas
  (MinHook de GitHub, Lua de lua.org), el script de preparación comprueba si se llega a github.com, e instala herramientas con `winget` solo después de que
  escribas *Y*.
- **Informes de prueba, solo con tu sí.** Una versión preliminar pregunta al iniciar el juego: *Sí*, *No* (entonces vuelve a preguntar en el siguiente inicio) o *No volver a preguntar*. Una
  versión final nunca pregunta; ahí están apagados hasta que los enciendas. Después de un sí, cuando hubo un fallo, un informe corto va a nuestro servidor en el siguiente inicio del juego,
  solo durante los primeros 7 días tras una versión.
  - **Qué contiene:** solo códigos fijos: tipo y lugar del fallo, los últimos 30 pasos anteriores, la situación por tramos (en coche, misión, tiempo), versiones y cuáles de nuestros mods estaban encendidos.
  - **Lo que no recibimos:** registros, nombres, nada que hayas escrito, rutas de carpetas, lugares del mapa, el hardware de tu PC, un identificador. El servidor ve necesariamente tu dirección IP mientras llega un informe; no la guardamos.
  - **Dónde y cuánto tiempo:** en Cloudflare, posiblemente fuera de la UE. El servidor solo suma y guarda unos pocos ejemplos de cada fallo; todo se borra 180 días después de la publicación.
  - **Tú decides:** apagarlo, o leer palabra por palabra lo que se enviaría y lo que se envió: *AJUSTES › Sistema › Informes de prueba*. Todo sobre ello: [aviso de privacidad](PRIVACY.es.md).
- **Sin datos personales a propósito.** VINCØ lee la memoria del juego, sus propios archivos en la carpeta de mods y, para las imágenes 3D, los modelos de tu copia
  del juego; no lee tus documentos, cuentas ni otros programas. **Hay una excepción que solo enciendes tú**, la radio propia (apagada al principio): lee los archivos de música de la carpeta que le des,
  o pregunta a Windows qué suena en tu reproductor, y ajusta su volumen. Nada de eso se envía; en el registro solo aparece el nombre de un archivo que no se puede reproducir ([radio.md](radio.md)). Los registros anotan sucesos del juego y del menú, y la ruta de tu carpeta de mods. En esa ruta
  aparece `<user>` en lugar de tu nombre de Windows; los demás nombres de carpetas se quedan, y los mods de Lua de otros escriben lo que quieren. Por eso,
  **revisa un registro antes de adjuntarlo** a un informe público. *Copiar para informe de error* da solo versiones, la versión del juego, el nombre de archivo de la capa,
  cuántas funciones del juego y hooks pudo usar el menú, con los nombres de las que no, y los nombres de archivo del registro y del último informe de fallo.
- **Todo lo demás se queda en tu PC.** También los registros. Ajustes, listas de hallazgos y las copias de tus partidas que el menú hace antes de cambiar dinero o garajes
  (`save-copies` en la carpeta de VINCØ, las diez más nuevas) se escriben en local y nunca se envían, con o sin informes de prueba. Solo se escribe en el portapapeles cuando
  haces clic en una fila que lo dice, como *Copiar* o *Escribir el informe de pruebas*.
- **Plugins y mods de Lua.** Los mods de Lua se ejecutan aislados: sin `io`, `os.execute`, `package`, `require` ni `debug`, con archivos solo en su propia
  carpeta y con límites de instrucciones y memoria. Los plugins `.asi` son código nativo con acceso total: instala solo los que te merezcan confianza.

## Registros y solución de problemas

Cada inicio del juego escribe registros nuevos en `mods\VINCO\logs`. Mira primero en el `VINCOHook_<fecha>_<hora>.log` más reciente y adjúntalo a una
[incidencia](https://github.com/BattleOnTheRock/VINCO/issues). *AJUSTES › Acerca de › Copiar para informe de error* copia las versiones al
portapapeles.

| Problema | Prueba esto |
|---|---|
| El menú no se abre | `VINCOHook.dll` tiene que estar en la carpeta de mods con la carpeta `VINCO` al lado, y el juego tiene que ser la versión 1794606036 |
| Una fila no hace nada | mira su estado; muchas filas [Lab] no están probadas. El registro dice qué contestó el juego |
| Un mod no hace nada | *MODS › Biblioteca › Problemas* lo nombra |
| Una ventana dice que la versión antigua se cargó primero | inicia el juego una vez más; ese inicio era solo para ordenar |
| Problemas tras actualizar | `install-vinco.ps1` con `-Rollback` |

Más, y las preguntas frecuentes: **[TROUBLESHOOTING.es.md](TROUBLESHOOTING.es.md)**

## Cómo se hizo VINCØ

VINCØ empezó como un menú sobre ViceHook, de Ethan Aldrich (línea 0.3), que se enganchaba a la máquina de scripts del juego, llamaba a sus funciones, cargaba plugins y
dibujaba encima de la imagen. El menú, los talleres, los estudios, los widgets y los mods se construyeron sobre esa base. Para la 1.0.0 se escribió de
nuevo cada parte que venía de otro proyecto. Los nombres y argumentos de las funciones del juego vienen de la NativeDB de ScriptHook VI, y cada método se
comparó antes con investigación pública. El código se escribió con ayuda de un asistente de IA (Claude Code). La historia completa:
[CREDITS.md](../CREDITS.md#how-vincø-came-about)

### Biblioteca de imágenes y nombres

**Las bibliotecas están llenas desde el principio**: 303 vehículos, 958 personas, 177 animales y 1.796 objetos vistos en el juego, con sus claves de
aparición ([`VINCO_BaseCatalog.tsv`](../VINCO_BaseCatalog.tsv)). Nadie tiene que escanear primero. Lo que encuentres queda en un archivo tuyo.

Las bibliotecas muestran nombres e imágenes de una colección ya preparada que viene con este repositorio (unos 300 MB). Sus archivos y cómo se rehacen:
[BUILDING.md](BUILDING.md#files-of-the-library). Las imágenes son de sus autores y no están bajo nuestra licencia: [NOTICE.md](../NOTICE.md)

## Fuentes, licencias y sumas de comprobación

VINCØ se apoya en trabajo que otros publicaron. **Lo que se incluye de otros, con licencia, versión y suma de comprobación, está en
[NOTICE.md](../NOTICE.md)**. Quién inspiró VINCØ y qué aprendimos de cada cual está en **[CREDITS.md](../CREDITS.md)**.

| | |
|---|---|
| **Inspirado en** | [ViceHook](https://github.com/0x000NULL/vicehook) – Ethan Aldrich, [Kerosene](https://github.com/ACDevkit/Kerosene) – ACDevkit, [VISE](https://github.com/letilav0/VISE) – letilav0, Riptide – Dev-gu, Cookie Trainer – sn7d, [MangoMenu](https://github.com/Lorkydey/MangoMenu) – Lorkydey, DeepPockets – tv7, gta6master – oakboat, gta6-mod-sdk – KillianG, LeonidaX – a0yark, VI-FirstPerson – erfet, gta6-fov-wheel – ChuangHoward902, [Leonida Map Tracker](https://github.com/dimouch-design/Leonida-Map-Tracker) y [todos los demás en la lista completa](../CREDITS.md#inspired-by) |
| **Datos aprendidos de** | VODKA – skuza, ScriptHook VI – modpapi, worldsmith – worldsmithh, save-garage – NotHGM, [vi-natives](https://github.com/ragetools/vi-natives) – ragetools |
| **Bibliotecas incluidas** | [MinHook](https://github.com/TsudaKageyu/minhook) – Tsuda Kageyu (BSD 2-Clause), [Lua](https://www.lua.org) – PUC-Rio (MIT), [miniz](https://github.com/richgel999/miniz) – Rich Geldreich y otros (MIT) |
| **Nombres y listas** | ScriptHook VI NativeDB – modpapi (CC BY 4.0), [gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) – NotHGM (MIT), listas de Kerosene – ACDevkit (MIT), [vi-data](https://github.com/ragetools/vi-data) – ragetools, wiki de SixStarMods |
| **Mapa y lugares** | *GTA VI Landmarks Data* – gtadb.org y *Open GTA 6 Map* – fbritoferreira (ambos CC BY 4.0), [street-names](https://github.com/DarthPotato/street-names) – DarthPotato (MIT), los inicios de las misiones y los colores de los marcadores – Ethan Aldrich (MIT) |
| **Imágenes** | six.mics.dev, gta6.house, [gta6.gg](https://gta6.gg/models/) con [LeonidaPedia](https://leonidapedia.wiki/), VicePreviews – afkarxyz, viced.gg (WAN Interactive Network), gtafits.com (Akrew) |

## Compilar y probar

`SETUP-AND-BUILD.bat` revisa el PC, compila, prueba y deja los archivos listos en `mods\`. A mano necesitas Visual Studio 2022 o posterior con C++,
CMake 3.21+, Git y Python 3:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1
```

Pruebas, galería, archivo zip, compilar sin red y el SDK para autores de plugins: **[BUILDING.md](BUILDING.md)**. GitHub Actions compila y prueba cada cambio, y una versión
tiene que superar antes `tools/release_gate.py`.

## Socios

**[LibertyCity](https://libertycity.net/)** – un gran sitio de mods y archivos para GTA. Nuestros mods también se ofrecen allí, subidos por nosotros: **[nuestro perfil oficial, Jannes233](https://libertycity.net/user/Jannes233/)**.

LibertyCity revisa primero cada subida, así que una versión puede aparecer allí algo más tarde que aquí.

## Agradecimientos especiales

- **A cyberleak** – nada de esto existiría sin ti. Gracias por abrir la puerta.
- **A todas las personas que crean y colaboran en GitHub** – quienes hacen ingeniería inversa, buscan funciones del juego, construyen herramientas, prueban, y
  todas las que compartieron en abierto investigación, volcados, scripts y correcciones. Cada fila del menú de VINCØ se apoya en trabajo que publicasteis
  gratis.
- **A todos los piratas del teclado** – a quienes ayudaron, probaron, informaron de errores y siguieron cavando cuando algo se rompía.
- **Sin muros de pago, sin porteros, sin exclusivas** – solo gente que comparte lo que sabe.

## Forks y redistribución

Los forks son bienvenidos, siempre que nadie tenga que pagar por ellos. Conserva con tu copia la licencia y su línea «Required Notice:»
([LICENSE.md](../LICENSE.md)) y [NOTICE.md](../NOTICE.md), dale un nombre propio, di que se basa en VINCØ y recibe los informes de error de tu versión en
tu propio repositorio, no aquí. El código para este repositorio empieza por una
[incidencia](https://github.com/BattleOnTheRock/VINCO/issues) ([CONTRIBUTING.md](../CONTRIBUTING.md)).

## Vulnerabilidades

Los problemas de seguridad se comunican en privado, nunca en una incidencia pública: consulta [SECURITY.md](../SECURITY.md).

## Licencia: de uso libre, pero no para vender

**Desde la versión 1.0.0, VINCØ tiene su propia licencia: la [PolyForm Noncommercial License 1.0.0](../LICENSE.md).**

**¿Por qué?** En este proyecto hay mucho tiempo personal. A su desarrollador le gusta hacerlo, lo ofrece gratis y se alegra de que otros lo usen, pero
no para que otros lo vendan y ganen dinero con ello. VINCØ ya incluye cosas que hasta ahora nadie más ofrece y que podrían interesar
a proveedores de rol más grandes.

| | |
|---|---|
| ✅ Gratis | jugar, leer, modificar, hacer forks, compartir, usar partes en proyectos gratuitos, crear tus mods, mostrarlo en vídeos y directos |
| 🚫 Solo con permiso | todo uso comercial, completo o en parte: venta, muros de pago, servidores que venden algo, servicios de pago, productos comerciales |

- [La licencia en palabras sencillas](../LICENSE-EXPLAINED.md) (en inglés) da ejemplos y explica cómo pedir una licencia comercial.
- Los mods llevan la misma licencia que el menú: los incluidos y todo mod que contenga nuestro código, nuestros ejemplos o partes del SDK. Puedes crear tus propios mods y regalarlos; para venderlos hace falta permiso.
- El código sigue abierto a la vista de todos. Como el uso comercial está excluido, se llama «source-available» y no «open source».
- Las versiones 0.3.4 a 0.10.0 siguen bajo la licencia MIT con la que se publicaron. Todo lo nuevo de la 1.0.0 está bajo la nueva. Las bibliotecas y los datos abiertos conservan la suya: [NOTICE.md](../NOTICE.md).

## Licencia y aspectos legales

- **El trabajo propio de VINCØ está bajo la [PolyForm Noncommercial License 1.0.0](../LICENSE.md)** (véase
  [arriba](#licencia-de-uso-libre-pero-no-para-vender)). El nombre y el logotipo están reservados. Las partes de terceros, entre ellas las bibliotecas de
  imágenes, conservan sus propias licencias ([NOTICE.md](../NOTICE.md)).
- **Todos los derechos del juego pertenecen a Rockstar Games y Take-Two Interactive**: Grand Theft Auto, GTA VI, Vice City, Leonida y todo el código, los datos,
  modelos, nombres, imágenes y marcas del juego.
- **Si pagaste por VINCØ, te engañaron.** Se regala: denuncia a quien te lo vendió. Venderlo sin permiso incumple la licencia, y vender el contenido, los
  nombres y las imágenes del juego sin el consentimiento de sus titulares puede ser además una infracción de derechos de autor (Alemania: §§ 97, 106, 108a
  UrhG; UE: Directiva 2004/48/CE). Detalles: [LEGAL.md](LEGAL.md).
- Se ofrece tal cual, sin garantía de ningún tipo. Modificar el juego puede dañar partidas o incumplir sus condiciones de uso. Este aviso no es
  asesoramiento legal. La versión que cuenta es la [inglesa](../README.md#licence-and-legal).
