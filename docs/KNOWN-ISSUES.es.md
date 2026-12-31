# Problemas conocidos y trabajo pendiente

[← VINCØ](README.es.md) · [English](KNOWN-ISSUES.md) · [Deutsch](KNOWN-ISSUES.de.md) · **Español**

Lo que no funciona, lo que no está terminado y lo que nadie ha visto funcionar todavía en el juego. Revisado para la 1.0.0 el 2026-12-24 y puesto al día para la 1.1 el 2026-12-30. Lo que aquí está arreglado «después de la 1.0.0» está arreglado en la 1.1.

> [!IMPORTANT]
> **La 1.0.0 funciona con un programa nuevo.** El hook, el cargador, el dibujo, el entorno de Lua y muchas partes del menú se escribieron de nuevo para esta versión. Superan las pruebas fuera del juego. **Una pasada completa del programa terminado el 2026-12-24: 5.718 comprobaciones superadas, 31 fallidas, en 257 una persona tiene que mirar la imagen, 21 omitidas.** Duró unas dos horas y media y no se cerró. Lo que esta página y el menú llaman confirmado o medido se vio con las versiones anteriores, hasta las de prueba de diciembre de 2026, donde no ponga 2026-12-24.

## Lo que se sabe que no funciona

| Fila o idea | Estado |
|---|---|
| Plugins (`.asi`) hechos para ViceHook, VISE o ScriptHook VI | no funcionan con la 1.0.0. Con la 1.1 pueden funcionar si VINCØ tiene las funciones que piden (en pruebas: probado fuera del juego, todavía ninguno real en él). Cada uno está apagado hasta que lo enciendas en *MODS › Biblioteca › Hechos para otros cargadores*. Mira [COMPATIBILITY.es.md](COMPATIBILITY.es.md) |
| Daño de las armas, segunda vía [Lab] | sin efecto (medido el 2026-12-22); la fila normal *Daño de las armas* funciona, 15 puntos de vida pasaron a ser 107 con x5 |
| Tipos de símbolos del mapa propio del juego | no se pueden ocultar. El juego acepta la orden para cada tipo, pero su mapa queda igual (11 tipos cambiados el 2026-12-30). Nuestra lista y nuestros símbolos no se ven afectados |
| *Tiendas y mostradores*: mostradores vacíos | el 2026-12-30 no había nadie en el mostrador de *Vetiver Minimarket* ni del *Grayson Motel*, y de vez en cuando otro mostrador se quedaba vacío un rato. En Caminos Associates faltaba la persona de la inmobiliaria. Entonces allí no atiende nadie |
| Ascensores del juego | no se abren, así que por ahí no se llega a los pisos de arriba |
| Comisaría de Hamlet: el garaje | nadie ha entrado todavía. Las puertas para detenidos y la sala de pruebas funcionan |
| Herido en tu propio arresto | un agente se arrodilla a tu lado y ayuda; que después te alcance la ambulancia aún no se ha visto |
| Agentes del juego | con tres estrellas nunca cortaron una carretera por sí mismos en nuestras mediciones. Los controles y las bandas de clavos son nuestros |
| Elegir emisora de radio | quitado: no se encontró ninguna función del juego que sirva |
| Nieve [Lab] | quitada el 2026-12-20 porque el juego dibujaba granizo en su lugar. En la 1.1 ha vuelto, con el manto de nieve que el juego tiene pero nunca muestra. A lo lejos los bosques siguen verdes, y de día los copos son pequeños y algo grises |
| Tornado de *Caos* y *Temporada de tormentas* | se dibuja encima de la imagen del juego, como todo lo que dibuja un mod. Por eso queda delante de ti y de las casas que hay antes que él |
| Taller de armas: acabados | el juego rechaza algunos acabados, por ejemplo en la AdB PD-90 (medido el 2026-12-28). El taller lo dice. Estamos buscando el motivo |
| *Servicios de la ciudad*: el camino al coche patrulla | tras un arresto puedes quedarte quieto una vez unos dos segundos por el camino (2 de 3 recorridos el 2026-12-28), y luego sigue |
| Tras un arresto del juego | el juego conserva su cámara hasta medio minuto después de que quedes libre (28 segundos el 2026-12-28) |
| Cara y forma de la cabeza | haría falta cambiar el código del juego en marcha; no está hecho |
| Espejo real | funciona desde el 2026-12-22 (el coche de detrás se vio donde tenía que estar, y durante el viaje se mantuvo recto y en su sitio). Medido otra vez por la prueba automática el 2026-12-24: 0,02 grados torcido de media durante el viaje, 0,41 como mucho. Es un reflejo con trazado de rayos del juego, así que el trazado de rayos tiene que estar encendido. En la vista interior no hay ninguno. Un espejo plano muestra tamaños reales: un coche a menos de unos 17 m detrás de ti queda por debajo de su borde con el tamaño normal; el espejo curvo muestra más. Un techo bajo o un camión en medio lo quitan. El cristal ancho es un objeto del juego hecho de dos piezas, y el borde entre ellas puede verse como un corte en el centro; aún no sabemos por qué el juego dibuja separadas las mitades. *Imagen del retrovisor › Vista dibujada* no necesita nada de esto |
| Cámara de marcha atrás como imagen pequeña | ningún cristal de espejo la mostró nunca, tampoco el 2026-12-24; en su lugar gira toda la vista, sea cual sea la imagen elegida, y eso funciona |
| Un coche que acabas de usar y has borrado | en la prueba del 2026-12-22 volvía a estar en el mismo sitio cada 30 segundos más o menos; lo más probable es que el juego recupere el último coche que usaste. Conduce otro coche o bórralo una vez más |
| *Sensaciones del cuerpo*: la vista que se balancea | no se vio en las pruebas del 2026-12-22, y con otro temblor de cámara tampoco el 2026-12-24. Resuelto en la 1.1: el mod gira él mismo un poco la vista, y en la prueba del 2026-12-25 se vio sin aliento, tiritando, con demasiado calor y borracho. Solo a pie, no en coche. El sudor, la ropa mojada, la sangre y los latidos funcionan |
| *Guerra civil* | las tropas se quedan si se recarga el menú durante una guerra; apaga antes la guerra |
| Los estudios | un estudio se queda abierto si empieza una escena mientras está abierto. Tampoco está previsto bajar del coche mientras se prueba una variante |
| Indicadores en otras pantallas | los widgets, los paneles y el teléfono están colocados para 16:9 |
| *Viajes*: el taxi | un taxi todavía puede no llegar hasta ti: la mañana del 2026-12-24, dos taxis pedidos junto a una carretera con mediana se acercaron una vez y no llegaron en 78 segundos. Entonces el mod se rinde y no pagas nada. Desde entonces conducen con más brío, y el único taxi pedido con esta versión esa misma tarde llegó, después de acercarlo una vez |
| *Compraventa de coches*: el coche que te traen | en la 1.0.0 puede acabar encima de otro coche en un aparcamiento lleno (visto el 2026-12-24); pide que te lo lleven junto a una carretera despejada. Arreglado después de la 1.0.0 y probado solo fuera del juego: primero busca un sitio libre, y espera en el patio hasta tres minutos si no hay ninguno. *Trastienda*, *Apps de compras*, *Grandes golpes*, *Trabajos de la ciudad*, *Banda*, *Servicio aéreo*, *Volver aquí*, *Compañero*, *Carrera callejera*, *Trabajo* y *Servicio policial* hacen lo mismo. Ven vehículos y personas, no paredes ni objetos |
| *Servicios de la ciudad*: el coche patrulla para otros | el coche patrulla que se lleva a alguien no llegó el 2026-12-24: salió a 186 m junto a una carretera con mediana, se atascó dos veces y se rindió. Nadie lo ha visto funcionar desde las versiones de prueba del 2026-12-22 y el 2026-12-23. Arreglado después de la 1.0.0 y probado solo fuera del juego: sale más cerca y se acerca si su carretera se aleja. El que te recoge a ti en *Arresto como escena* llegó el 2026-12-24 |
| *Trastienda*: el coche que compras | en la 1.0.0 quedaba 13 grados torcido respecto a la carretera (2026-12-24). Arreglado después de la 1.0.0 y probado solo fuera del juego: un coche que queda torcido recibe otro sitio |
| *Banda*: su propio coche | en la 1.0.0 a quien conduce se le dice solo una vez que te siga, así que el coche puede quedarse atrás del todo. Arreglado después de la 1.0.0 y probado solo fuera del juego: se le dice otra vez por el camino |
| *Banda* y *Compañero*: el subfusil | en la 1.0.0 es un fusil táctico. Arreglado después de la 1.0.0: una Vom Feuer VF5 |
| Personas con las manos en alto | en la 1.0.0 el juego baja las manos a los 20 segundos, pida lo que pida un mod (medido el 2026-12-25). Arreglado después de la 1.0.0: se les dice otra vez antes |
| Nombres en el mapa del mundo | los nombres están donde deben, pero en la 1.0.0 algunos quedan sobre las pestañas, el dinero y las teclas de la página del mapa del juego, y los condados salen dos veces, porque el juego también los escribe (imágenes del 2026-12-24). Arreglado después de la 1.0.0 y probado solo fuera del juego: los nombres se desvanecen antes de esos sitios, y lo que escribe el propio juego se omite. Aún pendiente: un nombre puede quedar sobre el cuadro que describe un marcador, porque el juego no dice dónde está ese cuadro |
| Cargar una partida anterior después de comprar algo a un mod | en la 1.0.0 te devuelve el dinero y te deja la cosa: coche, casa, monedas o mercancía. Arreglado después de la 1.0.0 y probado solo fuera del juego: VINCØ guarda los datos de todos los mods con cada partida del juego y los recupera cuando la cargas (*AJUSTES › Sistema › Los mods siguen tus partidas*). Si no es seguro qué datos son los suyos, se te pregunta una vez. No conoce una partida de antes de este cambio o hecha sin VINCØ: entonces los mods conservan lo que tienen, y los que venden algo preguntan, lo deshacen o lo pagan. Si se reconoce una carga real solo se puede ver en el juego. Los ajustes y teclas de los mods nunca vuelven atrás |
| *Coleccionista* (mod de Lua) | pregunta al juego en marcha qué hay, en el idioma en que juegas. Sus 60 comprobaciones se superaron el 2026-12-24 con la versión anterior; nadie ha comparado aún a mano sus cuentas con la bolsa. No conoce ningún lugar donde haya cosas |
| Gravedad | a pie funciona contigo (una caída de 3,4 m duró 1,05 s en vez de 0,80 s, medido el 2026-12-24), y con vehículos (tu coche tardó 2,08 s en vez de 1,08 s en 6 m, 2026-12-24; uno vacío 1,88 s en vez de 1,11 s, 2026-12-23). Las demás personas a pie caen como siempre, y los vehículos solo se frenan mientras caen a menos de 80 m de ti |
| Peso del vehículo [Lab] | el peso elegido se mantiene desde el 2026-12-22 (de 1.945 kg pasó a 2.918 kg y volvió); nadie ha juzgado aún cómo se siente al volante |
| Visión nocturna [Lab] | el efecto de visión nocturna del propio juego no arranca en esta versión (el juego dice enseguida que está apagado); *Filtro de visión › Visión noct. táctica* da ese aspecto |

**Una franja oscura en el borde inferior de la imagen** cuando está oscuro no es del menú. La dibuja VODKA 0.8.1 con su reescalado en *ultra quality* en 4K, siempre al 85 % de la altura. Con *quality* desapareció en las 59 imágenes de prueba (2026-12-22). Pon el reescalado en *quality* si la ves.

### Casas con habitaciones

Cuatro caravanas de Port Gellhorn y dos pisos pequeños tienen habitaciones detrás de su propia puerta y están en venta. Recorrimos los seis el 2026-12-30; comprar uno y vivir allí solo se ha probado fuera del juego. Hay más con el interruptor *Casas con habitaciones, en pruebas* de *Hogar y sueño*, apagado al principio. Los lugares donde alguien te ataca o una puerta sigue cerrada no están en venta. La mayoría de las casas no tiene ninguna habitación.

### Expediente, juzgado y licencia de armas

Encontrado el 24 de diciembre de 2026 leyendo el código de los mods de Lua, no jugando. **Estos errores están en la 1.0.0, y en el código fuente están arreglados desde esa misma tarde.** Los arreglos superan las pruebas fuera del juego; nadie los ha visto aún en él.

| Qué pasa en la 1.0.0 | Desde el arreglo |
|---|---|
| **Entregarte lo borra todo.** Todo lo pendiente sin multa se cierra a la vez, incluso un robo | solo se cierra lo que pertenece a esta persecución, y un asunto grave no se arregla con una multa. Lo que estaba pendiente de antes sigue pendiente |
| **Algo queda pendiente y no hay nada que pagar**, cuando *Expediente y juzgado* o su *Citación judicial* está apagado. Eso bloquea *Servicio policial* y la licencia de armas | un día después, una orden penal pone una suma, y pagarla cierra el asunto. Si lo enciendes más tarde, el juzgado se queda con lo que siga pendiente |
| **La violencia falta en el expediente** | disparar, herir y matar se anotan cuando tienes estrellas, cuando un agente lo ve o cuando un testigo lo denuncia. Un asunto por persecución, con el cargo más grave, y nunca en una misión. Atropellar a alguien sigue siendo una infracción de tráfico |
| **Una condena cuenta como limpio** | una condena cuenta durante 3, 10 o 20 días del juego, según lo grave que fuera. Durante ese tiempo *Servicio policial* no acepta a nadie, y la licencia de armas espera tras todo lo que sea más que una falta leve. La libertad condicional impide las dos cosas |
| **Una licencia de armas nunca se retira** | se retira unos días tras violencia o una sentencia grave, con una carta que dice el motivo y el final. Después vuelve a valer sola |
| **Hay dos licencias de armas** con reglas distintas, una en *Economy (dinero y gastos)* y otra en *Carné y cartera* | una licencia con un solo juego de reglas. La guarda la cartera mientras esté encendida, si no lo hace Economy; las licencias que tienes se conservan |
| **Jason y Lucia comparten expediente** | cada uno tiene su expediente, sus citaciones y sus sentencias. Lo que antes era común pasa a quien juegues primero |

## Trabajo pendiente

| Qué | Estado |
|---|---|
| Actualizar a mano desde la 0.10.0 o anterior | el primer inicio puede acabar con una ventana que te pide iniciar el juego otra vez; está previsto así ([por qué](INSTALL.es.md#de-la-0100-o-anterior-a-la-100)). Con `install-vinco.ps1` no pasa |
| Informe de cierre | las versiones anteriores nunca llegaron a escribir uno con VODKA. Desde la 1.0.0 se hace de otra forma; solo un cierre real puede demostrar que funciona |
| Grabador (`tools/recorder`) | **pre-alfa**, desde el 2026-12-28. Dos grabaciones cortas en un PC salieron bien, con sonido y montaje. La película solo es tan fluida como vaya el juego. Otras tarjetas gráficas, dos pantallas y películas largas no están probadas. Es una descarga aparte. H.264 es el ajuste normal; una película cortada se repara. Se puede elegir HEVC, pero una película HEVC cortada no se puede reparar. Lo que hace su panel con clips, cámaras y recorridos apenas se ha probado a mano. Mientras haya abierta una ventana de conversación, su tecla no responde: termina primero la conversación y luego la grabación. Microsoft marca el programa, lo que creo que es una falsa alarma, mira [#17](https://github.com/BattleOnTheRock/VINCO/issues/17) |
| Pintura con brillo | con algunos tipos de pintura un color nuevo no siempre se ve, porque el brillo del primero queda encima. El taller lo dice. Volver a pintar no ayudó en la prueba del 2026-12-28; previsto para más adelante |
| Mandos | el menú se puede manejar con un mando (*AJUSTES › Menú*), apagado al principio. **Sin probar**: nadie con un mando lo ha probado aún para nosotros. La configuración antes de que empiece el juego necesita ratón o teclado |
| Ampliar garajes (más coches que huecos) | *Copia de garaje › COPIAR* está confirmado en el juego (2026-12-17, se conserva tras guardar y cargar); *Todos los garajes: 10 huecos* y *Copia de garaje › QUITAR* son filas Lab que esperan su prueba en el juego ([GARAGE-RESEARCH.md](GARAGE-RESEARCH.md)) |
| Robar y vender vehículos automáticamente | previsto; necesita un registro de las funciones durante un robo y una venta hechos a mano |
| Ocultar el HUD y el minimapa del juego | funciona desde el 2026-12-21 saltándose el dibujo de esas capas (a esta versión le falta la función DISPLAY_HUD); ya no es una fila Lab. El juego dibuja su minimapa solo junto con su HUD, así que al ocultar el HUD se va también el minimapa. Los dos vuelven solos mientras hay una misión en marcha, mientras el juego no diga durante cinco segundos si la hay, y cuando mueres o te arrestan, cada vez con una línea en el registro (`gamehud:`); en una misión que la prueba finge volvieron y se fueron otra vez (2026-12-24); **aún no se ha probado una misión de verdad**. Si te falta un objetivo, apaga *YO › Vista › Ocultar el HUD del juego*. La mira y la munición se van con el HUD; la mira propia del menú y el widget *Arma* las sustituyen y necesitan quien los pruebe |
| Los indicadores en conjunto (conjuntos, sitios centrados, imán, *Ordenar todo*, *Qué se ve y cuándo*) | nuevo el 2026-12-24. En una prueba corta en el juego esa misma tarde ningún indicador quedó sobre otro, a pie, en coche y en una misión; nadie ha jugado mucho con ello todavía. Los sitios y ajustes de una versión anterior se quedan como estaban, con dos excepciones: hambre, sed y descanso están en el *Estado* y ya no en un cuadro propio mientras el estado esté encendido, y un indicador que estaba casi en el centro se centra una vez |
| Elegir y colocar indicadores en la pantalla de inicio | nuevo el 2026-12-24. En una prueba corta en el juego cada indicador quedó donde había estado su copia en la página. El menú toma la elección una vez, cuando estás en el juego; sin una elección nueva no cambia nada |
| Nuestro propio minimapa | nuevo el 2026-12-24, apagado al principio. En su primera prueba en el juego las calles y sus nombres eran correctos y no costó casi nada; nadie ha jugado mucho con él todavía. Pregunta al juego por sus calles mientras juegas, así que se llena en los primeros segundos, y no conoce casas, parques ni vías de tren. También falta el agua mientras el juego no diga dónde está. Los marcadores de las misiones del juego no están en él: con *Minimapa: ocultar el del juego* el mapa del juego vuelve en una misión |
| Tu propia radio | nueva el 2026-12-24, apagada al principio. Medida en el juego el 2026-12-25 y 26: suena, mantiene su punto y termina; nadie la ha escuchado aún allí. La radio del juego puede sonar a la vez; apágala en el vehículo. *La radio del juego › Apagada con la mía* es una fila Lab, porque no está demostrado que el juego obedezca ([radio.md](radio.md)) |
| *¿Qué mod hace que el juego se cierre?* | nuevo el 2026-12-26, probado solo fuera del juego. Un cierre que ocurre pocas veces puede despistarlo: *Fue bien* solo es cierto si has jugado bastante. Revisa nuestros mods y las partes de Better Life; los ajenos solo se nombran |
| *DualSense*: barra de luz y gatillos [Lab] | nuevo el 2026-12-26, apagado al principio. **Nadie los ha probado aún en un mando**, ni por cable ni por Bluetooth; están hechos según la descripción pública de SDL y del mando. Una vibración del juego va primero, así que en un coche que vibra siempre los gatillos pueden cambiar tarde. Si el juego se cierra a la fuerza, los gatillos pueden quedarse duros hasta que apagues y enciendas el mando |
| Reloj, hallazgos, armas que llevas, nadar y trepar, vuelo y barco, cabina, marcador de impacto | nuevo el 2026-12-24, apagado al principio, aún sin ver en el juego |
| Apuntar a partes del cuerpo | previsto, sin empezar |
| Otras capas de compatibilidad | se reconocen 24 capas, pero solo VODKA y CNF-Larp se probaron de verdad. El pintor para Wine sin Direct2D solo ha funcionado en pruebas en Windows. El Mac no está probado. VODKA es la capa de pruebas desde el 2026-12-19 (CNF-Larp hasta la 0.5.0); Linux funcionaba con Wine / Proton con VODKA y las versiones anteriores a la 1.0.0; el hook nuevo se carga allí, pero en la 1.0.0 el menú no se ve con Proton, porque a su `dxgi.dll` (DXVK) le falta una función que necesita Direct2D ([incidencia 18](https://github.com/BattleOnTheRock/VINCO/issues/18)). La 1.1 dibuja entonces el menú con un pintor propio, aún sin probar en Linux. Las demás capas no están probadas. Con victory-bogdy para AMD el inicio puede acabar en una pantalla blanca ([incidencia 16](https://github.com/BattleOnTheRock/VINCO/issues/16)), porque toma la pantalla de inicio de VINCØ por la ventana del juego; la 1.1 espera a que el juego esté en marcha, aún sin probar en el juego. |
| Segundo diseño mínimo | hecho el 2026-12-16: *AJUSTES › Menú › Estilo del panel › Minibarra (izquierda)*, una barra pequeña con las funciones más usadas, en siete pestañas; opcional, la pantalla completa sigue siendo lo normal; los dos diseños cambian al momento con el menú abierto |
| Alemán y español | desde la 1.0.0 (*AJUSTES › Menú › Idioma*); ningún hablante nativo ha revisado el español, algunos mensajes están solo en inglés |
| Protección en línea 0.1 | prevista, sin empezar (juego limpio, mira la [hoja de ruta](../ROADMAP.md#after-100)): bloquea las funciones del menú y los mods de Lua en cuanto el juego está en una sesión en línea. VINCØ es y seguirá siendo un proyecto para un jugador |

## Hecho desde la 0.9.0

Esto estaba aquí como previsto: la **búsqueda de actualizaciones** (opcional, *AJUSTES › Sistema › Actualizaciones*; mira [Privacidad y seguridad](README.es.md#privacidad-y-seguridad)) y el **gestor de errores**: [formularios](https://github.com/BattleOnTheRock/VINCO/issues/new/choose) para errores, ideas, mods de Lua y resultados de pruebas, con etiquetas por zona y madurez. La [hoja de ruta](../ROADMAP.md) enumera todo lo hecho.

## Aún sin confirmar en el juego

Filas que funcionan en teoría y necesitan quien las pruebe: la velocidad máxima con potencia del motor, los disturbios y la guerra civil rehechos, el barrido de objetos, el experimento del garaje, el sustituto del personaje y «Resiste explosiones fuertes» (la primera versión no tenía efecto; rehecha). El estado de cada fila está en [FEATURES.md](FEATURES.md); los informes con las líneas del registro son muy bienvenidos.

**La protección de partidas y la página Partidas son nuevas** (*AJUSTES › Sistema*). La protección está apagada hasta que la pongas en Preguntar o Bloqueada. Lo que no está demostrado ahí:

- Si el juego conserva de verdad las armas que te das, un expediente borrado, un coche que has hecho tuyo, los valores de la historia y el mapa descubierto. La página *Partidas* lo dice junto a cada uno; se retienen de todos modos.
- Los cambios en un coche que te quedas (pintura, piezas, aspecto policial), la hora y el lugar también van a la partida. La protección no pregunta por ellos.
- Lo que un mod llama él mismo en el juego solo se comprueba en las pocas funciones que se sabe que cambian una partida. Los plugins (`.asi`) no se comprueban.
- Las copias antiguas de tus partidas (`saves.before-vinco-...` junto a la carpeta del juego) se quedan donde están. Las nuevas están en la carpeta propia de VINCØ, las diez más recientes.

**Guardar en un cuerpo prestado** (*Conviértete en la persona a la que apuntas*, *Forma Hulk*, *Sustituto del personaje*) es nuevo desde la 1.0.0 y solo se ha probado fuera del juego. La partida solo conoce a Jason y Lucia. Si abres la página del juego para guardar o cargar en el cuerpo de otra persona, VINCØ la cierra, te devuelve a tu propio personaje y lo dice; ábrela entonces otra vez. El sustituto espera mientras tanto. Lo que no está cubierto:

- **El guardado automático del juego no se puede detener.** Llega más o menos una vez por minuto y se escribe con el cuerpo prestado. VINCØ lo dice (como mucho cada diez minutos, y cada vez en el registro). Antes de dejar de jugar, vuelve a tu propio personaje y deja que el juego guarde otra vez.
- Que se encuentre la página de guardar, desde el menú de pausa y en una cama, no se ha visto en el juego. Si no se encuentra, solo queda el mensaje después de guardar.
- Si tu propio personaje no está o falla el camino de vuelta, la página sigue abierta, para que puedas cargar tu última partida.

**Todos los mods de Lua están en pruebas.** Superan las pruebas automáticas fuera del juego. Cada uno de los 91 mods y partes de la 1.1 pasó también su propia prueba en el juego, entre el 26 y el 30 de diciembre de 2026; la mayoría se cambió otra vez después, y casi nada de lo que hacen lo ha observado aún una persona. 23 de ellos llegaron después de la 1.0.0. [MODS.md](MODS.md) nombra el estado de cada mod y dice qué funciones no están conectadas todavía.

**La prueba automática en el juego.** Tres pasadas largas el 2026-12-22 probaron el menú y los mods dentro del juego con las versiones de prueba, una cuarta el programa terminado. La más reciente, el 2026-12-24: 5.718 comprobaciones superadas, 31 fallidas, en 257 una persona tiene que mirar la imagen, 21 omitidas. De las 31, 10 son de mods y están en la tabla de arriba, 8 de partes del menú arregladas desde entonces (abajo), y 13 de las propias comprobaciones: leían el valor equivocado, eran demasiado estrictas o tuvieron mala suerte con el sitio.

**La prueba de la versión y tu partida.** (En la 1.0.0 y en la versión de prueba de las posteriores: [pruebas en el juego](../tests-in-game/README.md).) Si el juego se cierra mientras la prueba mueve dinero (las partes Money, Homes y Prison), al guardado automático le puede faltar esa cantidad: haz estas partes con una partida que no necesites. Las imágenes de cada pasada se quedan en `mods\VINCO\logs`; las carpetas antiguas las puedes borrar.

**Lo que encontraron las pruebas de diciembre de 2026 está arreglado en la 1.0.0**, salvo lo que se nombra en esta página: funciones del juego que se cortaban sin decir nada, un menú que no volvía tras un fallo, ajustes de un mod que se perdían cuando otro programa tenía cogido el archivo, un control de crucero que empujaba un coche con el motor muerto. Nadie lo ha comprobado aún uno por uno en el juego. La lista: [texto de la versión](releases/1.0.0.es.md#arreglado-al-escribir-de-nuevo-el-programa).

**Falló en la pasada del 2026-12-24 y está arreglado desde entonces.** Aún sin volver a ver en el juego:

- *Taller de armas*: ninguna pieza se montaba en un arma, y ninguna se quitaba.

Probado otra vez en el juego ese mismo día, más tarde, y funciona:

- *Taller de vehículos*: una rueda que no encaja (*Wheel 38*) tiraba otras piezas, y no volvían.
- *Suspensión*: un coche parado conservaba su altura en cada paso de la altura de la carrocería.
- *Coche de policía para quedarte*: el coche nuevo quedaba junto a su sitio y en el aire.
- *Aspecto policial en este coche*: ninguna pieza se montaba en un coche normal.
- *Vista de la policía* mientras tienes una estrella: la comprobación leía un valor del juego que entonces no dice nada. El widget en sí acertaba en los nueve sitios; ahora la comprobación usa otro valor.

**Corregido tras una pasada posterior el 2026-12-22, aún sin volver a ver en el juego:** la carretera en la vista trasera dibujada (la imagen del 2026-12-24 se tomó junto a la carretera y no muestra ninguna).

**Visto funcionando desde entonces:** el taxi con su carrocería y su letrero, un solo teléfono a la vez, una puerta de motel en *Casas*, personas en *Conversaciones* que huyen, se defienden o levantan las manos; en la pasada del 2026-12-24 también lo que lleva puesto alguien, la lista de piezas propia del coche, piezas de vehículo que se montan (pintura, ruedas y una pieza de carrocería) y *Cuidado del coche*, donde un motor muy gastado sigue en marcha; esa tarde un taxi de *Viajes* que se vuelve a acercar a ti, y *Desangrarse* con su ambulancia.
