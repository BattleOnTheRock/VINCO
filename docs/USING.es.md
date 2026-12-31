# Usar VINCØ

[← VINCØ](README.es.md) · [English](USING.md) · [Deutsch](USING.de.md) · **Español**

Las teclas, cómo funciona el menú, la biblioteca de mods y qué significan *Lab* y *arriesgado*.

## Controles

| Tecla | Ratón | |
|---|---|---|
| **F4** o **B** | | abrir / cerrar el menú (al cerrarlo, el juego recupera el ratón y el teclado). **B** es la segunda tecla, para teclados sin teclas F o con ellas detrás de Fn; cámbiala o quítala, y cambia también F4 si quieres (siempre queda una de las dos): *AJUSTES › Menú › Teclas para filas del menú, segundas teclas del menú › Abrir / cerrar menú* |
| | clic | elegir un grupo, una pestaña o una fila; pulsar un interruptor o un botón de una fila |
| | rueda, barra de desplazamiento | recorrer listas |
| Num 8 / Num 2 | | moverse |
| Num 4 / Num 6 | flechas del valor | cambiar un valor |
| Num 5 | | elegir / ejecutar |
| Num 0 / Esc | | volver |
| Re Pág / Av Pág | | grupo anterior / siguiente |
| Num 7 / Num 9 | | pestaña anterior / siguiente de un grupo |
| Num . | | el siguiente control de una fila combinada (varios botones o valores en una línea); en otros sitios, la segunda acción |
| Num + | | fijar la fila en *INICIO* o quitarla |
| Num - | | una tecla propia para esta fila, que la ejecuta con el menú cerrado |
| Num * | | espacios de trabajo (selector) |
| Num / | | buscar en todas las filas |
| Insert | | recargar el menú y todos los plugins, sin reiniciar el juego |

**¿Sin teclado numérico?** Cada tecla del menú tiene otra: normalmente las flechas mueven y cambian valores, Intro elige y Retroceso vuelve. Todas se pueden cambiar en *AJUSTES › Menú › Teclas para filas del menú, segundas teclas del menú*. Con el teclado numérico, deja Bloq Num encendido.

**El teléfono:** nuestras apps se abren con su propia tecla mientras vas a pie (*YO › Vista › Tecla de las apps del teléfono*). Las flechas o el ratón eligen, Intro abre, Retroceso vuelve, **Q** y **E** cambian de pestaña, la rueda desplaza, Esc lo guarda.

**Primer inicio:** VINCØ muestra una vez su [licencia](../LICENSE.md). El menú y los mods funcionan en cuanto la aceptas.

## Usar el menú

- **Dónde funciona:** en todo el modo historia: a pie, en un vehículo, en misiones y en el **menú de pausa** del juego. Cuando el contador de imágenes del juego se para (menú de pausa), VINCOHook mantiene el menú en marcha con el reloj normal, así que puedes cambiar ajustes con el juego en pausa.
- **El juego sigue en marcha** con el menú abierto: abrirlo no pausa el juego. Mientras está abierto, el menú toma el ratón y el teclado (sin mirar alrededor, sin teclas del juego); **F4** lo cierra y devuelve los dos.
- **Distribución:** diez grupos como pestañas arriba (*INICIO*, *YO*, *INVENTARIO*, *VEHÍCULO*, *VIAJE*, *GENTE*, *MUNDO*, *MODS*, *INVESTIGAR*, *AJUSTES*), a la izquierda las páginas del grupo, debajo el cambio rápido, los estudios, la minibarra, el registrador y Labs, en el centro las secciones de la página como tarjetas en dos columnas, y a la derecha un panel con la descripción de la fila, su estado, etiquetas para LAB, RIESGO y una confirmación, y dónde estaba antes la fila. Las filas parecidas comparten una línea. *INICIO* muestra lo que está encendido, tus filas fijadas (Num +) y las últimas que usaste.
- **Diseños:** *AJUSTES › Diseños* muestra todos los diseños que pueden tener los indicadores. Un clic da a todos el mismo, y debajo eliges uno a uno: velocímetro, navegación, mira, mensajes, el menú y la página de pausa. *Volver a mis diseños* deshace lo que cambiaste desde que abriste la página. La configuración también tiene una página así: *¿Qué aspecto debe tener?* (Probado solo fuera del juego.)
- **Otros aspectos:** *AJUSTES › Menú › Aspecto del menú*. *Moderno* es el que se describe aquí. *Studio* y *Clásico* tienen los grupos a la izquierda y las páginas como pestañas encima de la página. El aspecto no cambia ninguna función, tecla ni ajuste guardado.
- **Labs:** las filas experimentales están bloqueadas hasta que *AJUSTES › Labs › Funciones experimentales* esté encendido (mira [Labs y filas arriesgadas](#labs-y-filas-arriesgadas)).
- **La configuración antes del juego** pregunta qué tipo de juego quieres: *Más que hacer*, *Caos*, *Profundidad y rol*, *La elección de los creadores* o *Solo el menú*. La vida también puede empezar desde cero, sin casa, coche, carné ni cuenta. El dinero, los coches y las casas del juego se quedan como están. También puede enseñarte tus teclas en una imagen.
- **Novedades:** el botón de la primera página antes del juego abre una ventana pequeña con lo nuevo de esta versión y una segunda pestaña con lo que está previsto. Haz clic en una línea para leer más; la x o Esc cierra la ventana y nada más. Tras una actualización sale una vez por sí sola, y hasta que hayas recorrido la configuración en la versión nueva, una línea de la primera página te lo pide: un clic en ella la empieza. (Probado solo fuera del juego.)
- **Los ajustes se conservan:** *AJUSTES › Sistema › Ajustes guardados › GUARDAR* guarda cada interruptor y cada elección; los colores del panel y *Mantener Labs y la generación desbloqueados* se guardan al momento. Los archivos (`VINCO_*.ini`) están en `mods\VINCO`.
- **Los mods de Lua** pueden traer sus propias páginas y teclas; sus teclas funcionan con el menú cerrado. Los mods están en `mods\scripts`, cada uno en su carpeta. *MODS › Biblioteca* enciende o apaga cada mod al momento (se guarda en `VINCO_LuaMods.ini`).
- **El gestor de mods (en pruebas, 2026-12-30):** *MODS › Biblioteca* tiene tres columnas. A la izquierda el resumen: todos los mods, lo que está encendido, favoritos, problemas y las categorías. En el centro tus mods, como lista o como tarjetas, por categoría, nombre, en marcha o favoritos, con una búsqueda (NUM /). A la derecha el elegido: una imagen, qué hace, su interruptor y un botón para sus ajustes, que abre todas sus páginas con sus valores, teclas y registro. También dice qué necesita el mod, con qué hace más y quién lo necesita, cada cosa con un interruptor, y pregunta antes de que apagues algo que usan otros.
- **A la izquierda, debajo de las categorías,** están *Orden de carga*, *Perfiles*, *Hechos para otros cargadores* y *Revisión y herramientas*. *Better Life* se abre por zonas con sus partes; *Cada parte por separado* muestra las partes como mods. Un mod enseña su propia imagen si hay un `preview.png` en su carpeta. *Vista clásica de esta página* recupera la página de antes.
- **Orden, perfiles y revisión:** *Orden de carga* numera los mods encendidos: el número 1 se carga primero, va primero en cada ciclo y oye primero un evento. Arrastra una fila, usa las flechas, o haz clic en un número y escribe otro. Cuenta desde la próxima carga, o al momento con *Cargar de nuevo*. Lo que un mod necesita se carga siempre antes que él; la fila lo dice. *Volver al orden de carga normal* los ordena otra vez por el nombre de sus carpetas. Los *Perfiles* cambian mods, partes y ajustes de una vez, dicen antes qué cambia y se pueden deshacer; *Revisión y herramientas* nombra los mods que fallaron, lo que falta y las teclas usadas dos veces, y escribe un informe sin rutas privadas. Las dos páginas de antes se conservan: *AJUSTES › Menú › Biblioteca de mods › Clásico* las devuelve como pestañas, al momento. También es nuevo un juego de colores tranquilo para todo el menú: *AJUSTES › Menú › Skin del menú › Pizarra*.
- **Mods incluidos (en pruebas):** esta versión trae treinta y tres mods de Lua en `mods\scripts`, todos **apagados** hasta que los enciendas en *MODS › Biblioteca*. Treinta y dos son mods sueltos, el último es el paquete *Better Life*, con un interruptor para cada una de sus 59 partes. Cada mod tiene su propio panel (estado, ajustes, teclas que puedes cambiar) y una guía paso a paso en una tarjeta en el juego que espera hasta que hayas hecho cada paso (NUM . sigue adelante). Qué hace cada uno: [MOD-GUIDE.es.md](MOD-GUIDE.es.md). **Todos los mods de Lua están en pruebas**, así que pueden no funcionar como se describe; cuéntanos lo que veas.
- **Estudios:** *Studio*, a la izquierda del menú (arriba en los aspectos *Studio* y *Clásico*), abre cinco editores a pantalla completa: vehículo, arma, personaje con armario, y el visor de personas, animales, objetos, vehículos y armas.
- **Una tecla para cualquier fila:** Num - en una fila y luego la tecla, también con Ctrl, Alt o Mayús. Las filas que preguntan antes o que pueden cambiar tu partida se rechazan.
- **Idioma:** *AJUSTES › Menú › Idioma*: inglés, alemán o español, y cualquier otro idioma para el que pongas un archivo de texto en la carpeta `lang`: [TRANSLATING.md](TRANSLATING.md) (en inglés). Ningún hablante nativo ha revisado el español, y algunos mensajes están solo en inglés.

## Cosas más grandes y dónde están

El propio menú explica cada fila: elígela, y el panel de la derecha dice qué hace, qué necesita y qué se sabe. Num / busca en todas las filas por su nombre. Esto necesita más de un paso:

| Qué | Dónde | Cómo |
|---|---|---|
| La guía de un mod | *MODS › Biblioteca*, el mod, *Abrir ajustes* | La guía está en la página del propio mod, con sus teclas y ajustes. Una tecla sin letra está libre: elige una allí. |
| Conducción automática | *VIAJE › Ir a* | Pon un punto de ruta en el mapa y luego *Punto de ruta del mapa › CONDUCCIÓN AUTOMÁTICA*. *Conducción automática: dar vueltas* va a cualquier parte. Con W o S vuelves a llevar tú el volante. |
| Conducción suave con el teclado | *VEHÍCULO › Conducción* | Elige Ligero, Mediano o Fuerte. Solo coches y motos. Apagada al principio. |
| Modos de disparo | *INVENTARIO › Armas* | Enciende *Modos de disparo*, ponte en *Siguiente modo de disparo* y dale una tecla con Num -. Cada arma recuerda el suyo. |
| Pegatinas en tu coche | *VEHÍCULO › Taller* | Siéntate en el coche, elige el sitio y recorre las pegatinas con - y +. *Pegatinas: imagen en vivo* abre el estudio. |
| Lista de lugares en el mapa del mundo | *YO › Vista › Lugares en el mapa del mundo › Con lista propia* | En el mapa del menú de pausa, haz clic en un tipo para mostrarlo u ocultarlo. Necesita *Better Life › Marcadores del mapa*. |
| Tiendas, cajeros y otras pantallas nuestras | *YO › Vista › Pantallas de los mods* | Un interruptor para todas, uno para cada tipo. *Ventanas de tienda* elige lo grandes que son. |
| Nieve `[Lab]` | *MUNDO › Hora y clima* | Enciende *Labs* y luego elige *Nieve en el suelo* y *Nevada*. |
| Recuperar una partida | *AJUSTES › Sistema › Partidas* | La página muestra las copias y dice paso a paso cómo recuperar una a mano. |
| ¿Qué mod hace que el juego se cierre? | *AJUSTES › Acerca de* | La búsqueda apaga la mitad de los mods, tú juegas y dices si se cerró, hasta que queda un solo mod. |

## Labs y filas arriesgadas

Las filas con **[Lab]** son experimentos. Siguen bloqueadas hasta que enciendas *AJUSTES › Labs › Funciones experimentales*. Muchas aún no están confirmadas en el juego; la descripción dice qué llama cada fila y qué se sabe.

**Juega primero la historia.** Mejor al 100 %: algunos mods usan lugares de la historia, por ejemplo una casa o una oficina, y eso puede estorbar a una misión. La primera página de la configuración tiene un botón que copia tus partidas, y si no lo pulsaste, la configuración hace esa copia ella misma antes de cambiar nada. Las copias están en la carpeta propia de VINCØ, con una nota que dice adónde van; la primera nunca se borra.

Las filas que pueden cambiar el resto de tu partida están marcadas como **arriesgadas**: dinero (cartera y banco), rellenar comida y bebida, estado de la historia y relaciones, tiempos de misión y hacer fracasar una misión, descubrir el mapa, decorados de interiores, convertirse en otra persona, la forma Hulk y el sustituto del personaje, desbloquear las piezas de uniforme en tu armario, registrar un vehículo propio, las tres filas de coches de policía (*Aspecto policial en este coche*, *Quedarte este coche de policía* y *Hacer mío este coche policial*), montar piezas sin comprobar el kit, *Congelar la IA del mundo*, *Guerra civil* y las filas del garaje (10 huecos, copiar y quitar). Una fila arriesgada tiene una línea roja debajo, un cuadro rojo en la descripción y una confirmación. **Haz una copia de tu partida antes de probarlas.** Las filas del garaje copian ellas mismas la carpeta de partidas antes de escribir.
