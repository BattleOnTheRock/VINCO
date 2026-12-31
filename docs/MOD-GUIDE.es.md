# Los mods y cómo se usan

[← VINCØ](README.es.md) · [English](MODS.md) · [Deutsch](MOD-GUIDE.de.md) · **Español**

<!-- Written by tools/build_mod_guide.py out of guide.txt, the manifests and lang/. Do not edit: change those and run it again. -->

Qué hace cada mod incluido y cómo se usa, con las mismas frases que el menú: **32 mods de Lua sueltos** y el paquete **Better Life con 59 partes**.

> [!IMPORTANT]
> **Todos están en pruebas.** Mucho es una primera fase, y alguna función aún no está conectada. Cómo va cada mod, qué falta y de dónde vienen las ideas y los datos está en la página en inglés [MODS.md](MODS.md); debajo de cada mod hay un enlace. Haz una copia de tus partidas.

## Encender un mod

1. Abre el menú con **F4** o **B** y ve a *MODS › Biblioteca*.
2. Haz clic en un mod y enciéndelo. *Better Life* se abre por zonas con sus partes; cada parte tiene su propio interruptor.
3. *Abrir ajustes* muestra su página: las filas, las teclas y la guía. En el juego, la misma guía te lleva paso a paso en una tarjeta.
4. Cada tecla de abajo es solo la de fábrica; cámbiala en la página del mod. *Libre* significa: elige una allí.

Cada mod está apagado hasta que lo enciendas. Los mods que ponen personas o vehículos en el mundo necesitan la generación experimental de *AJUSTES › Labs*. Para las preguntas en pantalla hay tres teclas comunes: <kbd>J</kbd> sí, <kbd>N</kbd> no, <kbd>E</kbd> usar.

## Resumen

**Mods sueltos:** [Servicio aéreo](#servicio-aéreo) · [Arena](#arena) · [Grandes golpes](#grandes-golpes) · [Recompensa](#recompensa) · [Casos](#casos) · [Caos](#caos) · [Oficios de la ciudad](#oficios-de-la-ciudad) · [Hackear la ciudad](#hackear-la-ciudad) · [Trabajos de la ciudad](#trabajos-de-la-ciudad) · [Coleccionista](#coleccionista) · [Volver aquí](#volver-aquí) · [Mensajería](#mensajería) · [Banda](#banda) · [Puertas](#puertas) · [Película](#película) · [Tiroteos](#tiroteos) · [Trabajos del puerto](#trabajos-del-puerto) · [Impactos y caídas](#impactos-y-caídas) · [Día de partido](#día-de-partido) · [Mi barco](#mi-barco) · [Mi avión](#mi-avión) · [Outbreak](#outbreak) · [Compañero](#compañero) · [Perro](#perro) · [Modo foto](#modo-foto) · [Servicio policial](#servicio-policial) · [Leonida extraña](#leonida-extraña) · [Armas sandbox](#armas-sandbox) · [Récords de velocidad](#récords-de-velocidad) · [Carrera callejera](#carrera-callejera) · [Viajes en taxi](#viajes-en-taxi) · [Maquinista](#maquinista)

**Better Life: Tu vida:** [Primera semana](#primera-semana) · [Dos vidas](#dos-vidas) · [Necesidades](#necesidades) · [Heridas](#heridas) · [Desangrarse](#desangrarse) · [Inventario](#inventario) · [Hogar y sueño](#hogar-y-sueño) · [Vecinos](#vecinos) · [Economy (dinero y gastos)](#economy-dinero-y-gastos) · [Agenda](#agenda) · [Trabajo](#trabajo) · [Carné y cartera](#carné-y-cartera) · [Permisos de armas](#permisos-de-armas) · [Apps del teléfono](#apps-del-teléfono) · [Pequeños negocios](#pequeños-negocios) · [Trastienda](#trastienda) · [Amigos](#amigos) · [Viajes](#viajes) · [Salir de noche](#salir-de-noche) · [Noche de casino](#noche-de-casino) · [Tu canal](#tu-canal) · [Libreta de sellos](#libreta-de-sellos) · [Al aire libre](#al-aire-libre) · [Autocaravana](#autocaravana) · [Apps de compras](#apps-de-compras) · [Tiendas y mostradores](#tiendas-y-mostradores) · [Hardcore](#hardcore) · [Sensaciones del cuerpo](#sensaciones-del-cuerpo)

**Better Life: La ciudad:** [Tráfico de la ciudad](#tráfico-de-la-ciudad) · [Vida en la calle](#vida-en-la-calle) · [La gente responde](#la-gente-responde) · [Conversaciones](#conversaciones) · [Police Supremacy](#police-supremacy) · [Escena del crimen](#escena-del-crimen) · [Prisión](#prisión) · [Expediente y juzgado](#expediente-y-juzgado) · [Oficina judicial](#oficina-judicial) · [Control de tráfico](#control-de-tráfico) · [Normas de tráfico](#normas-de-tráfico) · [Ritmo de la ciudad](#ritmo-de-la-ciudad) · [Noticias de la ciudad](#noticias-de-la-ciudad) · [Temporada de tormentas](#temporada-de-tormentas) · [Hospital](#hospital) · [Servicios de la ciudad](#servicios-de-la-ciudad)

**Better Life: Conducción:** [Control de crucero](#control-de-crucero) · [Cuidado del coche](#cuidado-del-coche) · [Flechas de ruta](#flechas-de-ruta) · [Compraventa de coches](#compraventa-de-coches) · [Concesionarios](#concesionarios) · [Velocímetro y ordenador de viaje](#velocímetro-y-ordenador-de-viaje)

**Better Life: En pantalla:** [Indicador de estado](#indicador-de-estado) · [Efectos de estado](#efectos-de-estado) · [Indicador del clima](#indicador-del-clima) · [Indicador de búsqueda](#indicador-de-búsqueda) · [Indicador de arma y mira](#indicador-de-arma-y-mira) · [Barras de vida enemigas](#barras-de-vida-enemigas) · [Flechas de amenaza](#flechas-de-amenaza) · [HUD del juego automático](#hud-del-juego-automático) · [Marcadores del mapa](#marcadores-del-mapa)

## Mods sueltos

### Servicio aéreo

Encargos para un helicóptero o un avión que pilotas *tú*. Todo está en el panel del mod: *MODS › Biblioteca › Servicio aéreo › Abrir ajustes*.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Sube a un aparato. ¿No hay? En un helipuerto o aeródromo pulsa *Poner aquí un helicóptero*: cuesta una quinta parte de tu paga.
2. Acepta un encargo en el panel y vuela al marcador amarillo. La línea de arriba muestra la distancia y el tiempo.
3. Vuelos de *carga* y *urgentes*: aterriza en el círculo y quédate quieto hasta cargar. En el techo de un hospital solo cabe un helicóptero.
4. *Vuelo turístico*: sobrevuela tres lugares, ni muy bajo ni muy alto, y aterriza. *Búsqueda*: vuela bajo y despacio hasta ver a alguien.
5. Cinco estrellas por un *vuelo tranquilo*, un *aterrizaje suave* cerca del centro y *puntualidad*.
6. Cinco rangos abren aparatos medianos, *vuelos nocturnos*, aparatos grandes y rutas. Tu *libro de vuelo* está con tus documentos en el móvil.
7. Con *tormenta* no se manda a nadie al aire. Un encargo en marcha se cancela y te pagan la parte ya hecha. *Un trabajo cada vez*: termina antes el trabajo de otro mod. En pruebas.

[Estado y detalles (en inglés)](MODS.md#air-service)

### Arena

Oleadas de rivales, *donde tú quieras*: ve a un sitio tranquilo y pulsa *Empezar aquí* en el panel del mod.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Las armas las traes tú. Quien ya no puede más, huye.
2. Entre dos oleadas eliges *una de tres ayudas*, como salud completa o un rival menos.
3. Termina cuando lo paras, te alejas o estás casi vencido. Tu *salud* vuelve a ser la de antes.
4. Cuántas oleadas, qué llevan y la mejor marca están en el panel del mod. En pruebas.
5. *Tipo de combate*: oleadas, *aguantar en el sitio* tres minutos o tantos como puedas *contrarreloj*. Medallas de bronce, plata y oro.
6. En el panel hay también una *apuesta* y dos reglas, *Solo puños* y *Sin ayudas*. *Cinco sitios* tuyos guardan sus mejores marcas.

[Estado y detalles (en inglés)](MODS.md#arena)

### Grandes golpes

Tres objetivos nuestros para ti y tu banda: cajas, un camión de reparto, una caja fuerte. De $8,000 a $30,000, menos mientras Economy equilibra el dinero. Una vez cada tres días del juego, con dos horas de juego entre medias.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Elige uno en la página. El sitio está en tu mapa, junto a una carretera solitaria. Ve y échale un vistazo.
2. Prepárate: un *coche de huida* te da más tiempo, la *herramienta* reduce el trabajo a la mitad, unas *fotos* o medio minuto de vigilancia te dicen dónde están los guardias.
3. Trae a tu banda. Un *negociador* entretiene a los guardias, un *conductor* gana tiempo. Cada uno se lleva una décima parte.
4. En el sitio pulsa *Planear el golpe*: en silencio de noche, rápido a punta de pistola o a lo grande. Cuántas estrellas trae se dice antes de elegir.
5. Coge lo que has venido a buscar, lárgate y despista a la policía. Puedes irte con menos.
6. El botín pasa por la *trastienda*. Sin ella te paga un comprador. *Cancelarlo* en la página no cuesta nada.
7. *Un trabajo cada vez*: solo das el golpe cuando no hay en marcha ningún trabajo de otro mod. En pruebas.

[Estado y detalles (en inglés)](MODS.md#big-jobs)

### Recompensa

La policía pone precio a tu cabeza, y *tú* lo cobras si escapas.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Haz que te busquen, aguanta al menos 20 segundos por delante y luego despístalos. La recompensa sale arriba.
2. Se pagan las *máximas estrellas* que tuviste y *cada minuto*. Cambiar de coche por el camino suma un 10 % cada vez.
3. Escapa otra vez *en menos de diez minutos* y la paga sube un cuarto cada vez, hasta el doble. Morir o ser arrestado termina la racha.
4. Las cantidades, la persecución más corta y tus récords están en el panel del mod.
5. *Dejarlo pendiente* en el panel del mod mantiene el precio por tu cabeza: un cuarto más cada día de juego, tres días como mucho. Los cazadores también lo quieren. Con *otra ropa* y sin el coche del cartel nadie te reconoce.
6. *Un precio por tu cabeza* (en pruebas, actívalo): hiere a alguien ante testigos y alguien pagará por ti. Vienen dos personas, incluso días después. Págales, huye, pelea o salda el precio.
7. La *oficina de fianzas* busca a tres personas al día. Ve a la marca, pregunta a la gente y detenlas: con vida se paga todo. Con un delito grave en tu registro no te manda. En pruebas.

[Estado y detalles (en inglés)](MODS.md#bounty)

### Casos

Pequeñas historias policíacas por resolver. *Cada dos días de juego* alguien te llama: di que sí, o ahora no. O empieza una en el panel del mod.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Ve a la marca, *habla*, mira un lugar pieza a pieza, vigila una puerta, pregunta a los vecinos por la tarde. Tus respuestas deciden cómo sigue.
2. *Seguir* a alguien: quédate de 15 a 40 metros detrás. Muy cerca y se da cuenta, muy lejos y lo pierdes. Nada de eso acaba el caso.
3. Lo que sabes está en el *cuaderno*, en el móvil y en *El expediente*, una ventana de la página del mod: de quién y con qué seguridad. Pon *dos datos juntos*: encajan o uno es mentira. Eso trae nuevas preguntas.
4. Algunos casos tienen *sospechosos*. Vuelve a preguntarles cuando sepas más. Nombra a alguien solo con un dato que lo pruebe: el nombre equivocado te cuesta algo, pero el caso sigue.
5. Al final decides tú, y así se queda: dinero, tu fama en la calle, las noticias. Días después puede aparecer *alguien de un caso antiguo*.
6. *Apárcalo* cuando quieras: sigue en el mismo paso. Puedes escribir historias tú mismo, en un archivo de texto: *howto.txt*, en la carpeta del mod, explica cómo.

**Teclas:** El expediente (libre)

[Estado y detalles (en inglés)](MODS.md#cases)

### Caos

Desastres por diversión: *tornado, agujero negro, lluvia de meteoros* y *terremoto*.

1. Elige uno en el panel del mod, ajusta potencia, alcance y tiempo, y pulsa *Iniciarlo*. Termina solo.
2. *Noche de tormenta*: de tres a cinco con pausas, y puntos por cada minuto que aguantes. El mismo número trae la misma noche.
3. *Qué mueve* deja en paz a la gente, o a todo.
4. Tú y tu coche quedáis a salvo salvo que actives *Mi coche y yo no estamos a salvo*.
5. No se inicia en una misión y termina cuando empieza una. A la gente que la historia necesita no se la toca. El autoguardado puede conservar lo que pasó con tus coches.

**Teclas:** Empezar / parar (libre)

[Estado y detalles (en inglés)](MODS.md#chaos)

### Oficios de la ciudad

Cinco oficios para vivir: *Correos*, *notificador judicial*, *vigilante*, *recogida de basura* y *camionero*. Elige uno aquí o en el *tablón de trabajos* del teléfono.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Un turno dura unos veinte minutos: preséntate, ve de parada en parada y devuélvelo todo. La línea de arriba dice qué toca, la marca dice dónde.
2. Por el camino surgen cosas. Escucha y luego responde. *Lo bien que lo hiciste* es una buena parte de tu paga.
3. Una vez por turno hay una *decisión* que nadie ve. Tu jefe puede enterarse, y te lo dice en el siguiente turno.
4. Cada oficio tiene *cinco rangos*. Abren cosas más difíciles, rutas largas, un error que se perdona y alguien a quien enseñas.
5. Una misión, una muerte o cargar partida solo *interrumpe* un turno. Sigues donde estabas, hasta el final del día siguiente.
6. *Escuela nocturna*: cuatro asignaturas, tres clases cada una, entre las seis y las diez. Cada una terminada vale un tres por ciento más de paga.
7. *Ayudar* no da dinero. Después de tres veces hablan bien de ti, también ante un juez. Con *Trabajo* activado te pueden contratar, y también puedes perder el empleo.

[Estado y detalles (en inglés)](MODS.md#city-careers)

### Hackear la ciudad

Tu móvil entra en lo que tiene señal: *coches* delante de ti y *cajeros* a tu lado.

1. Elige una tecla en el panel del mod. Púlsala, elige qué hacer, *recuerda la señal* y escoge la correcta.
2. *Calar un coche*: su motor se apaga unos segundos.
3. Un *cajero* suelta unos billetes, cada uno una vez cada dos días.
4. Cada hackeo gasta *batería* y deja un *rastro*. Si es demasiado, la policía te encuentra. Se borra con el tiempo.
5. Cuanto más haces, mejor eres: más tiempo, más lejos y al final todos los coches a tu alrededor a la vez. En pruebas.

**Teclas:** Buscar una señal (libre)

[Estado y detalles (en inglés)](MODS.md#city-hack)

### Trabajos de la ciudad

Trabaja para la ciudad como *bombero, sanitario, conductor de autobús* o en el *servicio de averías*. Elige el trabajo en el panel del mod y pulsa *Empezar a trabajar*. Un turno dura cuatro horas del juego y acaba con una hoja.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. *Fuego:* primero mira, luego da la orden. Ten el *viento a la espalda*, apaga un foco tras otro y vigila el *depósito*. Una boca de riego lo llena. Empieza y acaba en un *parque de bomberos* y ganas una décima parte más. Todo en pruebas.
2. *Paciente:* mira, pregunta, mide, trata con tu *bolsa* y decide: a casa, *hospital* u otra ambulancia. Di la verdad al médico. Un hospital llena la bolsa. ¿No es seguro? *Espera en la esquina* (en pruebas).
3. *Autobús:* líneas con paradas reales. Sé puntual y sal cuando el reloj llegue a cero. Salir antes también cuenta como error.
4. *Avería:* mira el coche, encuentra la causa y repáralo, o haz que lo remolquen por menos.
5. El vehículo adecuado paga *la mitad más*: VEHÍCULO > Garaje > Versión de policía y servicios.
6. Cinco rangos abren el *plus nocturno, las grandes emergencias, la elección de avisos* y la *central*.
7. Después de un incendio, *mira los rastros* y anota qué lo causó (en pruebas). Un tribunal puede darte *trabajo comunitario*: avisos sin paga. Nadie empieza un turno *borracho* ni junto a otro trabajo.

**Teclas:** Empezar / terminar el turno (libre)

[Estado y detalles (en inglés)](MODS.md#city-jobs)

### Coleccionista

Muestra cuántas cartas, tesoros, libros, revistas, notas y objetos de valor llevas *en la bolsa*. Lo que *tuviste una vez* sigue marcado, vendido o no.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. *Qué falta*, en el panel del mod, lista los nombres que aún necesitas, grupo por grupo.
2. *Dame algo que buscar* elige uno como objetivo. Al encontrarlo, se tacha.
3. Un *grupo completo* te da un título y, una vez, una prima. *Mostrar mis grupos completos en el museo*: los visitantes pagan durante tres días y nada sale de tu bolsa.
4. *Mostrar mis hallazgos* pone tus lugares en el mapa. *Escribir mis hallazgos* hace con ellos un archivo de texto.
5. El mod no conoce lugares por sí mismo. El my-finds.txt de un amigo, llamado finds-1.txt, le dice algunos, y *Frío y caliente* te lleva allí.
6. *Comprar un mapa viejo*: tres acertijos seguidos y algo enterrado en el último lugar. Una pista es gratis. Qué pasa con el hallazgo lo decides cuando quieras: *Decidir sobre mi hallazgo*.
7. Con un interruptor, cada día alguien en una casa de empeños busca *una de tus cosas*: vender, regatear o cambiar. En pruebas.

[Estado y detalles (en inglés)](MODS.md#collector)

### Volver aquí

Tras cargar, el *menú* te lleva a donde guardaste, al instante y sin tecla.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Este mod añade lo demás: el arma en tu mano, el tiempo, tu destino y quién estaba contigo.
2. En su panel, *Dónde empiezas*: al instante donde guardaste, donde te pone el juego, o *Pregúntame*. Entonces pregunta y <kbd>Num *</kbd> te lleva de vuelta.
3. Mientras juegas anota el lugar, tu coche, el arma en la mano, la hora, el tiempo y tu punto de ruta.
4. Una tarjeta cuenta *lo que ha pasado*: dinero, quién iba contigo, lo pendiente y la próxima cita.
5. En el panel del mod: *casa*, *un lugar propio* y *los últimos diez lugares*.
6. Lo que vuelve, cuánto espera y *Sin preguntar* también están ahí.
7. Nunca anota un lugar mientras te persigue la policía o en una misión, ni actúa tras morir o cambiar de personaje. *Quién estaba conmigo* vuelve a llamar a compañero, banda y perro.

**Teclas:** Sí, llévame de vuelta <kbd>Num *</kbd>

[Estado y detalles (en inglés)](MODS.md#come-back-here)

### Mensajería

Lleva paquetes a la gente antes de que acabe el tiempo. Todo está en el panel del mod: *MODS › Biblioteca › Mensajería › Abrir ajustes*.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Primero *recoge la mercancía* en una tienda cercana (marcador verde). La comida se enfría, la electrónica no aguanta golpes, las medicinas tienen poco tiempo.
2. Elige allí el *tipo de paquete*. Exprés: menos tiempo. Frágil: los choques te cuestan. Mercancía robada: paga doble, pero la policía puede enterarse.
3. Pulsa *Que la oficina elija la dirección*, ve al marcador amarillo y *camina hasta el cliente*.
4. Las entregas puntuales seguidas suben tu paga un *5 % cada una*, hasta el 50 %. Si llegas tarde, vuelves a cero.
5. *Hacer una ruta*: de dos a seis direcciones seguidas, cada una paga más que la anterior.
6. Los clientes dan *estrellas*: los golpes, las prisas y los semáforos en rojo cuestan algunas. Cinco rangos abren *mercancía grande, palés* y una *empresa propia*.
7. Con *La caja está de verdad* la llevas tú: de la tienda al coche y hasta la puerta. *Llama al timbre* y entrégala. En pruebas.

**Teclas:** Que elija la oficina (libre) · Hacer una ruta (libre)

[Estado y detalles (en inglés)](MODS.md#courier-jobs)

### Banda

Tu propio grupo de hasta *cuatro personas* que conservan nombre, aspecto, arma y un *oficio* cada una. Trabajan para ti.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Apunta a alguien en la calle y pulsa *Se une la persona apuntada* en el panel del mod.
2. Pulsa <kbd>Num /</kbd>: vienen todos. La misma tecla los manda a casa.
3. El *conductor* trae un coche y te lleva a tu destino, el *médico* corta una hemorragia, el *negociador* quita una estrella, el *tirador* acierta más.
4. Un día de juego contigo cuesta *$200* por persona. Te lo piden y dices sí o no. A quien no pagas, dejas plantado o acaba herido le gustas menos, y al final se va. Una parte de un *gran golpe* es la paga de ese día.
5. *Clic derecho* en uno de ellos: prima, sueldo, cómo se siente. Quien confía en ti tiene una *petición*, y a cambio aprende un segundo oficio.
6. *Silenciosa* nunca dispara, *Defender* responde al fuego, *Atacar* va también a por quien apuntas, *No matar* usa los puños hasta que el otro se rinde.

**Teclas:** Llamar a la banda / mandarla a casa <kbd>Num /</kbd> · Esperar aquí / venir conmigo (libre) · El conductor me recoge (libre) · El conductor me lleva a mi destino (libre) · Calmar a la policía (libre)

[Estado y detalles (en inglés)](MODS.md#crew)

### Puertas

Delante de una puerta puedes *abrirla* o *cerrarla* con llave.

1. La tecla aparece en la puerta. Una puerta doble cuenta como una.
2. Una puerta abierta se cierra con llave en cuanto se ha cerrado.
3. Al alejarte, cada puerta recupera su cerradura. Puedes desactivarlo.
4. *Lugares que la historia mantiene cerrados*: con este ajuste se abre también la tienda o el piso tras la puerta, antes de tiempo. Se vuelve a cerrar detrás de ti. En pruebas.
5. Las puertas pintadas no se abren: muchas casas son solo fachada, sin nada detrás.
6. En una misión las puertas pertenecen a la historia y no se muestra nada. Encerrado en una celda tampoco funciona ninguna llave.

**Teclas:** Cerrar o abrir la puerta más cercana (libre)

[Estado y detalles (en inglés)](MODS.md#doors)

### Película

Recorridos de cámara suaves para tus clips. Graba tu programa de grabación: OBS, Windows o NVIDIA.

1. Elige *Poner los puntos* en el panel del mod y cierra el menú, o dale allí una tecla. La cámara es tuya: *W, A, S, D* y el ratón, *Espacio* y *Q* arriba y abajo, *Mayús* rápido, *Alt* lento.
2. Vuela a donde deba empezar el recorrido y pulsa *E*. Sigue y pulsa *E* otra vez: dos puntos ya son un recorrido.
3. *Izquierda* y *Derecha* eligen un punto, *Arriba* y *Abajo* cambian su valor, *Tab* pasa al siguiente: tiempo, objetivo, ritmo del mundo, duración de todo el recorrido.
4. *P* muestra el recorrido desde el punto elegido. *R* hace la cuenta atrás, se pone negro un momento y lo reproduce. Otra vez *R* es la siguiente toma.
5. *Qué muestra la película* en el panel: solo la imagen, los indicadores de los mods o todo. Los puntos, la cuenta atrás y las teclas nunca salen.
6. *Escape* lo termina, siempre. También las heridas, la policía y una misión, y todo vuelve a estar como antes.
7. En el panel del mod: un círculo listo a tu alrededor o de un vehículo, franjas negras, cámara en mano y tus recorridos como archivos pequeños para compartir.

**Teclas:** Film sí / no (libre)

[Estado y detalles (en inglés)](MODS.md#film)

### Tiroteos

Tres perfiles para los tiroteos: Película (fallan mucho, tú aguantas), Calle (igualado), Serio (unos pocos impactos lo acaban).

1. Fija cómo apuntan, a qué ritmo disparan, cuánto aguantan y qué te hacen sus armas, para quienes luchan contigo.
2. Los rivales tienen *nervios*: los heridos pueden huir, el último puede *rendirse*, uno puede *pedir ayuda*: impide la llamada en cinco segundos. La policía nunca se rinde.
3. Tras el combate acércate a quien se rindió o tenga heridas: *véndalo*, *interrógalo* o déjalo ir. La gente lo recuerda.
4. Cada uno tiene sus nervios: un golpe, un amigo que cae o que le apuntes los desgasta. Entonces *retroceden*, se *esconden*, se *rinden* o huyen. Algunos actúan juntos.
5. Quien se rinde puede *esperar a la policía*, y los heridos pueden recibir una *ambulancia*. Si disparas a alguien que se ha rendido, es asesinato si alguien lo ve.
6. Le dice a *Permisos de armas* quién empezó: un arma sin permiso cuenta menos si fueron *los otros*.
7. Cada pieza se ajusta aparte en la página de la parte; No devuelve los valores del juego.

[Estado y detalles (en inglés)](MODS.md#firefights)

### Trabajos del puerto

Trabajo en el agua. Todo está en el panel del mod: *MODS › Biblioteca › Trabajos del puerto › Abrir ajustes*.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. ¿Sin barco? En un puerto deportivo o una rampa pulsa *Poner aquí un barco en el agua*, o acepta *Trasladar un barco*: ese te espera.
2. Acepta *Mercancía en barco*: para en el primer muelle hasta cargar y luego en el siguiente. La línea de arriba muestra el camino.
3. *Salida de pesca*: aléjate 300 m, para 15 segundos y ve al siguiente punto. Cuanto más lejos, mayor la captura.
4. *Alguien en el agua*, desde el rango 2: acércate, reduce, pulsa la tecla y llévalo a tierra.
5. Los golpes, llegar tarde y demasiada velocidad en el muelle cuestan *estrellas*. Cinco rangos abren rescates, *entregas nocturnas*, barcos grandes y rutas.
6. Tu *captura* va al hielo. Cada puerto paga cada día su propio precio; el pescado fresco da más. El *Libro de pesca* del panel guarda tus mejores piezas.
7. *Avería del motor*, desde el rango 2: ponte al costado, pulsa la tecla y elige lo que necesita el motor.

[Estado y detalles (en inglés)](MODS.md#harbour-jobs)

### Impactos y caídas

La gente a tu alrededor reacciona según *dónde* recibe el impacto y desde qué lado.

1. Con un impacto leve se sobresaltan o se sujetan la herida. Uno grave en la pierna los derriba, uno en el vientre los dobla. Quien corre y recibe un impacto en la pierna tropieza. Varios impactos seguidos hacen ceder las rodillas.
2. En el suelo se sujetan la zona y se arrastran un poco, luego el juego los levanta. Durante un rato van despacio. Las caídas desde altura, los coches, las explosiones, el fuego y la pistola eléctrica tienen su propia forma.
3. *Con qué fuerza*: de contenido a fuerte. *Cada cuánto* y *Cuánto tiempo* también se ajustan, y cada reacción tiene su propio interruptor.
4. A ti, a Jason y Lucia, a la gente de la historia, a tus guardaespaldas y a quien esté ocupado con otro mod no se les toca. En una misión no pasa nada. Nadie recibe más salud de la que le da el juego. Quien muere, muere.
5. En pruebas: qué movimiento corresponde a cada impacto es una primera elección.

[Estado y detalles (en inglés)](MODS.md#hits-and-falls)

### Día de partido

Una liga de fútbol inventada con *seis clubes* y diez jornadas por temporada. Juegan en los cuatro estadios del mapa, los miércoles a las 19:00 y los sábados a las 15:00.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Elige *tu club* en la página. La gente te habla por la calle del próximo partido y del último. Quien cambia a mitad de temporada lo oirá.
2. Compra una *entrada* en el estadio: quédate quieto delante ese día, desde dos horas antes. El partido va con el reloj del juego, unos cuatro minutos reales.
3. El marcador está arriba en la pantalla. *Ver el partido* muestra la grada, a tu vecino y lo que puedes hacer.
4. En el descanso tus amigos hacen una *apuesta entre amigos*: $50 como mucho, con cuotas justas. Se paga al acabar el partido, aunque te vayas.
5. Tres partidos de tu club te hacen *socio*. Al final de la temporada los socios votan, y la siguiente cambia por ello.
6. Con *Ritmo de la ciudad* las calles del estadio se llenan. La tabla y los resultados están en el *navegador* del móvil.
7. Tras el pitido final, alrededor del estadio unos celebran y otros no, y la ciudad habla del resultado. Con tormenta las puertas no se abren y te devuelven la entrada.

[Estado y detalles (en inglés)](MODS.md#match-day)

### Mi barco

Compra un barco en un *puerto deportivo* y es tuyo. Jason y Lucia tienen cada uno el suyo.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Se queda *donde lo dejas*: sin garaje ni llamadas. Vuelve allí y estará anclado.
2. *Leva el ancla* cuando quieras salir, *échala* cuando pares. Cae sola cuando bajas.
3. Un *amarre* cuesta alquiler cada semana. Allí el barco está seguro. En otros sitios, el mar y la gente dejan sus marcas.
4. En un *muelle propio* está gratis y a salvo. Se compra con la parte Hogar y sueño.
5. Las *reparaciones* se hacen en cualquier puerto. Si se ha hundido, haz que lo *refloten*: lo llevan a tu amarre o al puerto más cercano.
6. Antes de una *tormenta* se te dice dónde está tu barco y si está anclado. Mientras dura la tormenta no se entrega ni se reflota ningún barco. En pruebas.
7. Necesita la *generación experimental* en SETTINGS > Labs. En pruebas.

**Teclas:** Echar o levar el ancla (libre)

[Estado y detalles (en inglés)](MODS.md#my-boat)

### Mi avión

Compra un avión o un helicóptero en la app *Hangar* del teléfono o en esta página. Jason y Lucia tienen cada uno los suyos.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Primero la *licencia de piloto*: diez preguntas y un vuelo corto. La app dice quién examina y te lleva allí. ¿Sin avión? Pide el *avión escuela* en un aeródromo.
2. Tu avión espera en una *plaza* del aeródromo que elijas. Después se queda *donde lo dejes*: sin garaje y sin llamarlo.
3. El *alquiler de la plaza* se cobra cada día, según tamaño y aeródromo. Si te atrasas, el avión queda *encadenado* hasta que pagues. Nunca se pierde.
4. Mientras esté en una plaza pagada tienes un *pase*. *Enséñalo en la puerta* y podrás entrar al aeródromo. Un delito allí sigue dando estrellas.
5. Fuera de una plaza se lleva golpes, y tras una semana lo remolcan a un aeródromo. En *terreno propio* no paga.
6. Con *tormenta* la escuela no presta ningún avión y no se examina a nadie. Un examen de vuelo en marcha se interrumpe y el siguiente es gratis. En pruebas.
7. Necesita la *generación experimental* en SETTINGS > Labs. En pruebas.

[Estado y detalles (en inglés)](MODS.md#my-plane)

### Outbreak

*Guarda antes a mano* y no se perderá nada. El juego puede guardar solo mientras dura el modo.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Fuera y a pie, pulsa *Empezar esta noche* para una noche o *Empezar una campaña nueva* para ir día a día.
2. Uno solo es lento y no da problemas. *Tu ruido* atrae a los demás: disparos, carreras, motores.
3. A quien atrapan se levanta como uno de ellos. *Ayudar a tiempo* salva a esa persona. La medicina baja tu propia infección.
4. En la campaña registras *salas y coches* de día, montas un *refugio* y duermes allí desde las 19:00.
5. Los supervivientes llaman por *radio*. Dos van contigo. Quien muere fuera muere para siempre.
6. Por debajo del 15 % de salud te vencen. Lo que cuesta depende de la dificultad.
7. *Parar* lo termina en cualquier momento y te devuelve reloj, tiempo, calles, salud y munición. La campaña espera en su lugar. En pruebas.

[Estado y detalles (en inglés)](MODS.md#outbreak)

### Compañero

Alguien con quien vivir: se queda contigo, lucha por ti, te lleva en coche y tiene su propio *ánimo*.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Pulsa <kbd>Num 0</kbd> para llamar a tu compañero. La misma tecla lo manda a casa. <kbd>Num 1</kbd> hace que te siga, <kbd>Num 2</kbd> que espere.
2. Apunta a alguien: durante 30 segundos es *tu objetivo*. <kbd>Num 3</kbd> manda a tu compañero a por esa persona, <kbd>Num 4</kbd> la retiene a punta de pistola, <kbd>Num 6</kbd> llama a la policía.
3. *Un deseo por día de juego*: comer juntos, ver el mar, un paseo. Los deseos, el tiempo y las *flores* suben el ánimo; las sirenas y las malas acciones lo bajan.
4. Por debajo de 25 hay una *pelea*. Pide perdón, promete un día tranquilo o deja que se vaya: luego *Hacer las paces* en la página o en tus contactos.
5. Si tienes casa, espera en la puerta, te llama y paga *parte del alquiler*. En tus turnos gana una décima parte más. Con un ánimo de 50 o más *responde por ti* en una oficina o ante el juez.
6. En un coche con un destino en el mapa, *Llévame a mi punto de ruta* le da el volante a tu compañero. <kbd>Num 8</kbd> guarda dónde está tu vehículo.
7. Nombre, aspecto, arma, salud, cada costumbre y cada tecla están en el panel del mod. *Clic derecho* en tu compañero para hablar.

**Teclas:** Llamar / despedir al compañero <kbd>Num 0</kbd> · Seguidme <kbd>Num 1</kbd> · Espera aquí <kbd>Num 2</kbd> · Atacar a mi objetivo <kbd>Num 3</kbd> · Encañonar a mi objetivo <kbd>Num 4</kbd> · Llamar a emergencias por mi objetivo <kbd>Num 6</kbd> · Guardar el lugar de este vehículo <kbd>Num 8</kbd> · Hablar (libre) · Llévame a mi punto de ruta (libre)

[Estado y detalles (en inglés)](MODS.md#partner)

### Perro

Tu propio perro: te sigue, viaja contigo, trae cosas, aprende *trucos* y te defiende.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Abre *MODS › Biblioteca › Perro › Abrir ajustes* y pulsa *Llamar a mi perro*. Hay ocho razas para elegir.
2. Pulsa <kbd>Num 5</kbd>: tu perro se queda. Púlsala otra vez y te sigue.
3. *Trucos, comida y un gato*: practica con un *premio*. Al principio un truco sale 20 de cada 100 veces, tras 20 intentos 95. Lo aprendido se queda.
4. Tiene *hambre, sed y se aburre*. Por debajo del 25 % no siempre obedece, si sois buenos amigos más a menudo.
5. *Buscar*: sigue un rastro y te lleva a una cartera, un paquete o una persona desaparecida. *Traer* lo manda por delante y de vuelta.
6. A quien te ataque, va a por él por sí solo. Malherido necesita un día de juego o la *clínica veterinaria* por $250. Un *gato* puede vivir en tu casa.
7. *Lanzar la pelota*: te la trae. Con *Tiene sus manías* se sienta, olfatea, se seca, teme los disparos y duerme en casa por la noche. En pruebas.

**Teclas:** Quieto / seguir otra vez <kbd>Num 5</kbd> · Llamar a mi perro (libre) · Traer (libre) · Lanzar la pelota (libre) · A por mi objetivo (libre) · Buscar (libre) · El truco que mejor sabe (libre)

[Estado y detalles (en inglés)](MODS.md#pet-dog)

### Modo foto

Congela el mundo y te da una cámara libre para una buena foto. Y da dinero: revistas, inmobiliarias y un equipo de carreras compran fotos.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Pulsa <kbd>Inicio</kbd>. El mundo se detiene y la cámara es tuya: vuela con las teclas de la cámara libre.
2. <kbd>Av Pág</kbd> cambia el filtro de pantalla. La foto real la haces con tu propia tecla de captura.
3. Pulsa <kbd>Inicio</kbd> otra vez y todo vuelve a estar como antes. El *temporizador* deja correr el mundo unos segundos más.
4. Dale una tecla al *disparador* en el panel del mod. Funciona con y sin modo foto y te dice qué sale en la foto, con una nota de 1 a 5.
5. *Encargos y álbum*: tres encargos por día de juego, de $150 a $900 según la nota. Lo bastante grande, en el centro, sin nada delante.
6. El *famoso* lleva guardaespaldas. Haz la foto y aléjate 50 m, o págale. El álbum guarda las últimas treinta como lista. *Antes y después*: la misma foto otra vez, más tarde.

**Teclas:** Disparador (libre) · Modo foto sí / no <kbd>Inicio</kbd> · Filtro siguiente <kbd>Av Pág</kbd> · Temporizador (libre)

[Estado y detalles (en inglés)](MODS.md#photo-mode)

### Servicio policial

Sé la policía: la radio te manda tras sospechosos. Activa *De servicio* en el panel del mod o pulsa *Llamarme ahora*. Todas las teclas del mod las eliges tú allí. *La mesa de servicio* muestra avisos, turno y libro de servicio en una ventana.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. *Apunta* al sospechoso a menos de 25 m o atrápalo a pie. Cuando levante las manos, *acércate* para esposarlo.
2. A 30 m vuelven a correr: esprinta justo detrás y sale *Derribar*. Los *armados* se defienden; vivos pagan el doble. Con la *pistola eléctrica* del panel quedan esposados al momento. Junto a tus refuerzos, *Dar una orden* les manda algo.
3. Persecución: ciérrales el paso. Al minuto sale en tu coche *Banda de clavos delante*: púlsalo y sigue cerca, sin aire en las ruedas van lentos. *Medio control de carretera delante* está siempre en el panel. Cada uno una vez por persecución y solo donde la vía sirva.
4. Cuando lleven las esposas, *regístralos*: tienes 20 segundos. Luego los recoge un coche patrulla, o los *llevas tú mismo* en tu propio coche (en pruebas). Tu *informe* da más dinero.
5. Algunos avisos tienen un *testigo* (en pruebas): pregunta qué vio, busca a esa persona y *háblale*. Las palabras van antes que la fuerza. *Avisos tranquilos*: primero escucha, luego decide. Acertar sube tu *reputación*, los errores cuestan.
6. Un *turno* empieza y acaba en una comisaría: 15 minutos reales, pagados por minuto. Entras al mostrador y recibes un *uniforme* y un *coche oficial* (en pruebas).
7. Diez arrestos, un rango más: *controles de tráfico*, un caso al día, tu perro, un control. Mira un coche y pulsa *Comprobar vehículo*: la radio dice qué consta. Al volante, el *radar* mide el coche de delante. ¿Va rápido? *Parar el coche medido*.

**Teclas:** La mesa de servicio (libre) · Llamarme ahora (libre) · Enviar refuerzos (libre) · Banda de clavos delante (libre) · Medio control de carretera delante (libre) · Pistola eléctrica: coger o guardar (libre) · Parar el coche de delante (libre) · Comprobar vehículo (libre) · Radar de velocidad: fijar o borrar (libre) · Sirena en mi coche (libre)

[Estado y detalles (en inglés)](MODS.md#police-duty)

### Leonida extraña

Ocho cintas viejas de un programa de radio, *ocho acertijos*. Cada uno describe un lugar real del mapa. No hay flecha ni distancia.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Lee el acertijo, piensa y ve. Algunos lugares piden cierta hora o que vayas a pie. Si algo falla, se te dice qué.
2. En cada lugar hay una carta con una palabra, y a menudo alguien que quiere algo de ti. Lo que decidas allí *queda*.
3. ¿Te atascas? *Dame una pista*, en la página o en *Documentos* del móvil. La última nombra la zona del mapa. Después puedes pedir que te muestren el lugar.
4. Solo hay un acertijo a la vez. Los demás esperan y no pierden nada. El orden da igual.
5. Quien tenga las ocho cartas puede poner las palabras juntas. Hay un noveno lugar.
6. Puedes escribir *tus propios acertijos* en archivos de texto. howto.txt, en la carpeta de esta parte, dice cómo. *Comprobar los acertijos* encuentra los fallos.
7. Todo es invención de VINCO. Nada de esto es un secreto del juego.

[Estado y detalles (en inglés)](MODS.md#strange-leonida)

### Armas sandbox

Tres juguetes para tu arma: *ragdoll*, *congelar* y *gravedad*. Elige uno en el panel del mod.

1. *Ragdoll:* apunta a alguien y pulsa <kbd>Num .</kbd>: se cae. Un disparo también vale.
2. *Congelar:* la persona o el coche se queda donde está. Otra vez lo suelta.
3. *Gravedad:* <kbd>Num .</kbd> agarra lo que apuntas y flota delante de ti. <kbd>Num .</kbd> otra vez lo lanza hacia donde miras.
4. *Tareas pequeñas* en el panel: un coche en un círculo, alguien flotando 30 segundos, coches apilados. *Todo a su sitio* lo ordena.
5. Tú, tu coche, el otro personaje y la gente que la historia necesita nunca se tocan, y en una misión los juguetes descansan. Experimental: desactiva el mod si algo va mal.

**Teclas:** Usar el arma <kbd>Num .</kbd> · Arma siguiente (libre) · Dejar con cuidado (libre)

[Estado y detalles (en inglés)](MODS.md#sandbox-guns)

### Récords de velocidad

Solo conduce, tú al volante: el mod guarda tu mejor velocidad, esprint, cuarto de milla, frenada y salto más largo de *cada modelo*, *cada clase* y las *calles* más rápidas.

1. Sube al coche que quieras probar.
2. Bronce, plata y oro se miden según lo que puede el coche. Cada día de juego tiene una pequeña *tarea*; está en el panel.
3. ¿Vas a modificar un coche? Pulsa antes *Recordarlo como está ahora* y verás después qué ha mejorado.
4. *Cuarto de milla desde el semáforo*: quédate quieto, cierra el menú y sal con *¡YA!*. Moverse antes es salida nula.
5. *Retar al coche de al lado*: poneos uno junto a otro en el semáforo. 300 m, por el honor o por una apuesta que eliges en los ajustes. Puedes ganar tres apuestas al día.

**Teclas:** Aceleración (libre) · Retar al coche de al lado (libre)

[Estado y detalles (en inglés)](MODS.md#speed-records)

### Carrera callejera

Corre solo o contra hasta cinco *rivales*. *Rivales justos*: su velocidad queda fijada antes de la salida y nunca se guía por ti; la página dice lo *fuerte* que es cada uno. Cometen errores, cuanto más flojos, más.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. *Circuito nuevo: ya*, en el panel, crea un circuito desde tu carretera. Párate en la salida y empieza la cuenta atrás.
2. Las flechas muestran el próximo punto; la caja de arriba, tu tiempo, el *límite* y dos *tareas* pequeñas.
3. *$1,000* dentro del tiempo, *$1,500* por cada rival si llegas primero, *$250* por cada pequeña tarea. *Relajado* paga la mitad, *Rápido* tres cuartos. Dos carreras con premio y tres apuestas ganadas por día del juego de 75 minutos; después, por el honor.
4. *Qué corres*: una carrera, una contrarreloj contra tu mejor tiempo, *eliminación* o *drift* con puntos.
5. *Próxima carrera de la temporada*: ocho rivales con coche, *carácter* y memoria. Ocho carreras, una tabla. Quien perdió contra ti puede pedirte la *revancha*.
6. *Beto*, en tus contactos, te busca un rival. Corre hasta el final: tendrá mejor opinión de ti y subirán las apuestas.
7. *Conservar el circuito nuevo* guarda uno que te guste. También puedes grabar, invertir y compartir circuitos. Bajarte o abandonar cuesta la apuesta; una misión, una detención o una carga la devuelve.

**Teclas:** Circuito nuevo: ya (libre) · Correr en este circuito (libre) · Empezar / terminar la grabación (libre)

[Estado y detalles (en inglés)](MODS.md#street-race)

### Viajes en taxi

Lleva gente por la ciudad y cobra. Todo está en el panel del mod: *MODS › Biblioteca › Viajes en taxi › Abrir ajustes*.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Sube a cualquier coche. Uno sin abolladuras gana un *10 % más*.
2. Abre el panel, pulsa *Pedir un viaje*, para junto al pasajero del marcador amarillo y espera a que suba.
3. Llévalo al lugar del mapa y *para a menos de 30 m*. El taxímetro de arriba muestra el precio, el tiempo y su comodidad.
4. Cada uno es distinto: unos tienen prisa, otros quieren un *viaje tranquilo*, uno pide un rodeo, otro lleva a la policía detrás, otro puede *irse sin pagar*.
5. *Ocho clientes fijos* vuelven y siguen con su historia. Una pregunta corta al volante: basta *sí o no*, o no digas nada.
6. Un semáforo en rojo o el exceso de velocidad cuestan una *estrella*. Desde 4,5 cada carrera paga un *15 % más*, por debajo de 3 apenas viene nadie.
7. ¿Quieres más? *Empezar mi turno* trae una carrera tras otra. Cada diez carreras sube tu rango: dos pasajeros, carreras nocturnas, *una empresa propia*.

**Teclas:** Empezar / terminar el turno (libre) · Pedir un viaje (libre)

[Estado y detalles (en inglés)](MODS.md#taxi-fares)

### Maquinista

Conduce tú mismo los trenes de la ciudad.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Sube a un tren o pulsa *Llévame al tren más cercano* en el panel del mod cuando haya uno a menos de 120 m.
2. <kbd>Re Pág</kbd> y <kbd>Av Pág</kbd> ajustan la velocidad, <kbd>Fin</kbd> hace sonar el silbato. La barra muestra la velocidad fijada y la real.
3. *Empezar un recorrido*: estaciones reales según un horario. La barra dice la próxima, a qué distancia está y a qué hora debes llegar.
4. Se paga cada parada: puntual, en el sitio justo, frenando con suavidad y despacio cuando lo indica la señal.
5. En el panel: parar o no en las estaciones, salir ya de la estación, velocidad máxima y tren indestructible.
6. *Ir de pasajero*: elige cuántas estaciones, compra un billete y deja conducir al juego. De vez en cuando alguien te habla.
7. Los rangos suben el sueldo, conducir con suavidad trae propinas. En pruebas, apagado al principio: *la central* con tramos lentos y señales.

**Teclas:** Más rápido <kbd>Re Pág</kbd> · Más lento <kbd>Av Pág</kbd> · Silbato <kbd>Fin</kbd>

[Estado y detalles (en inglés)](MODS.md#train-driver)

## Better Life

Varios mods pequeños en uno, para un juego más real y más cómodo. Cada parte tiene su *propio interruptor* en el panel del mod.

1. Los indicadores, la *mira*, las *barras de vida enemigas*, las *flechas de amenaza*, el *control de crucero*, las *apps del teléfono*, los *efectos de estado* y *Desangrarse* están activados desde el principio. *Flechas de ruta*, *Necesidades* y *Hardcore* no, hasta que los actives.
2. Una parte activada añade su propia página: está justo debajo de su interruptor, con su propia guía.
3. *Mover los widgets con el ratón*, arriba en el panel, te deja arrastrar cada widget; el *tamaño* y la *opacidad* están justo debajo.
4. La página del velocímetro ofrece también *Simple*: texto sencillo dibujado por el mod.
5. Los *efectos de estado* hacen que tu estado cuente: bien comido, hidratado y descansado te ayuda; pasar hambre cuesta salud máxima. Su página tiene una fila *Prueba* para probar cada efecto.
6. *HUD del juego automático* oculta el HUD del juego mientras el indicador de estado está activado. El menú de pausa, el mapa y la rueda de armas se siguen viendo, y en una misión todo vuelve solo.
7. Desactiva una parte y devuelve lo que cambió.

### Tu vida

#### Primera semana

¿Eres nuevo? Una parte al día con una pequeña tarea, y cada mañana decides si se queda. En pruebas.

1. Better Life tiene muchas partes. Esta te muestra siete, *una al día*, cada una con una pequeña tarea.
2. Por la mañana una tarjeta dice de qué va el día. *Enséñamelo* enciende la parte; *Hoy no* la pasa al final, una vez.
3. A la mañana siguiente decides: *quedártela*, *más tarde* o *nunca*. Lo que ya estaba encendido sigue encendido.
4. *Terminar la semana*, en su página, salta el resto con un clic.
5. Hay otra entrada: *Empezar desde cero* en la página de Better Life. Consigues documento, cuenta y permiso *uno tras otro*.

[Estado y detalles (en inglés)](MODS.md#first-week)

#### Dos vidas

Jason y Lucia tienen cada uno su día, su fama y su dinero, y pueden pedirse favores. En pruebas.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Jason y Lucia tienen cada uno su propio día. Al cambiar al otro, tres líneas cuentan qué hizo mientras tanto.
2. Puedes pedir un *favor* al otro: dinero, la compra, un paquete con vendas o unas palabras ante el juez. En *Contactos* del teléfono o en la página.
3. Es dinero de verdad: lo que da uno le falta en el bolsillo la próxima vez que lo juegues.
4. Pide demasiado sin devolver nada y la respuesta será no. De vez en cuando te piden algo a ti.
5. Cada uno tiene su *propia fama* en la ciudad, por lo que hiciste con él.
6. Con *El otro anda por la ciudad* el otro personaje está en un lugar real según la hora. Pregunta *¿Dónde estás?*, habla con él, llévatelo o acércalo a algún sitio. En pruebas.

[Estado y detalles (en inglés)](MODS.md#two-lives)

#### Necesidades

Hambre, sed y sueño: come, bebe y descansa, o se nota.

1. El *hambre, la sed* y el *cansancio* avanzan con el reloj del juego. Las barras están en tu pantalla.
2. Un *tentempié* dura tres horas, la *comida rápida* te deja pesado, una *comida de verdad* dura mucho. En casa con cocina puedes *cocinar*. En su página pides comida a donde estés.
3. El *café* te mantiene despierto cuatro horas, luego te cansas aún más. Duerme a la *misma hora* tres noches seguidas y te sentirás más fuerte.
4. La lluvia trae un *resfriado*, correr mucho al *sol del mediodía* te marea, la comida vieja te revuelve el estómago. Ayudan un techo, la sombra, el agua y la medicina.
5. *Correr y nadar* te ponen en forma, el *entrenamiento* de su página suma fuerza, resistencia y pulmones: una vez al día, mejor en un gimnasio.
6. Las peleas y la policía te desgastan los *nervios*. La *sangre y la suciedad* se ven: nada o dúchate. El alcohol calma, pero si te pasas te tambaleas, con *resaca* por la mañana.
7. Tú eliges lo estricto que es: solo mostrar, suave, realista o mortal. En *realista* te *desmayas* si una barra sigue vacía: pierdes horas. Solo *mortal* puede matarte. Los dos te avisan antes. En una *misión* no se quita nada.
8. Cada necesidad se puede desactivar en su página. Fumar y beber como *hábito* están desactivados hasta que los actives.

**Teclas:** Comprarle comida (libre) · Comprar una bebida (libre)

[Estado y detalles (en inglés)](MODS.md#needs)

#### Heridas

Heridas donde te dieron: hemorragias, cojera, huesos rotos. Vendas, clínicas y una factura.

1. Disparos, puñaladas, caídas y choques dejan *heridas* que se quedan: sangran, te frenan o te hacen temblar, hasta la muerte.
2. ¿Sangras? Quédate quieto y mantén <kbd>Fin</kbd> para *presionar la herida*. A los cinco segundos se cierran las pequeñas.
3. Una *venda* (la *Gasa* del juego) reduce la hemorragia a la mitad. *Analgésicos*, *Adrenalina* y un *Botiquín* de tu bolsa también sirven.
4. Doce clínicas son *marcadores rojos* en el mapa. Allí, *Hablar con la enfermera*: cada tratamiento tiene su precio. Con *Hospital* lo hace el médico dentro. *Cuenta al médico cómo pasó* y cuesta una décima parte menos. Tras una operación hay una *revisión* gratis.
5. Los huesos rotos necesitan una *férula*. Después cada herida está tratada, curándose y bien, según el reloj del juego. *Correr* la retrasa. Con una pierna herida de bala o rota solo trotas: vuelves a *esprintar* en el último cuarto de la curación.
6. *Dónde* te dan importa: cuello y muslo pueden sangrar mucho, una mano herida suelta el arma, una pierna te frena. Un *chaleco* ayuda. En *Difícil* un impacto puede matar al instante.
7. ¿Alguien está inconsciente? Un aviso ofrece una de tus vendas. Tus *primeros auxilios* aguantan, lo frenan o fallan. También funciona en *misiones*, ve preparado. *Ligero* nunca te deja morir desangrado.
8. ¿Has muerto? Despiertas cerca de una clínica, con una *factura del hospital*. Con *Hospital* puedes despertar allí. Con *Economy*, las facturas sin pagar son deudas.

**Teclas:** Mantener: presionar la herida <kbd>Fin</kbd> · Poner una venda (libre)

[Estado y detalles (en inglés)](MODS.md#injuries)

#### Desangrarse

No mueres al instante: estás en el suelo, y alguien todavía puede llamar a una ambulancia.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Cuando se te acaba la salud no mueres al instante: *estás en el suelo y te desangras*. La línea de arriba muestra cuánto tiempo tienes, al principio cinco minutos.
2. *Un agente que te vea* detiene el tiroteo, las estrellas desaparecen y llama a una ambulancia. Después te da *primeros auxilios*: tu tiempo puede pararse, ir más lento o seguir igual.
3. Los *transeúntes* que te ven se acercan y alguien llama. Eso tarda algo más. *Contéstales*: te mantiene despierto.
4. *¿No hay nadie?* Entonces nadie llama. Importa dónde caes. Una amistad o tu banda contigo llama enseguida.
5. La *ambulancia* te atiende donde estás y te lleva al hospital más cercano. La factura llega como siempre.
6. *Se acaba el tiempo*, o mantienes la tecla para rendirte: entonces llega la muerte del propio juego, y despiertas en el hospital.
7. Nunca en una misión, bajo custodia o en prisión. En el agua o en un coche en llamas llega al instante la muerte del propio juego.

**Teclas:** Mantener: rendirse <kbd>Espacio</kbd>

[Estado y detalles (en inglés)](MODS.md#bleeding-out)

#### Inventario

Todo lo que llevas en una ventana: armas, comida, herramientas y botín en bolsillos y una mochila que ordenas tú, con tus llaves y papeles.

1. Todo lo que llevas en una ventana. Dale una tecla en la página de esta parte o ábrela allí.
2. Señala una cosa para leer sobre ella. *Arrástrala* a otro hueco, o pulsa Espacio, elige el hueco y pulsa Espacio otra vez. Con mando: X y luego A.
3. En los *bolsillos* cabe lo pequeño, en la *mochila* también lo mediano. Los seis *huecos rápidos* de abajo son para un arma corta, dos largas, algo para el cuerpo a cuerpo y dos cosas pequeñas. Las teclas 1 a 6 ponen algo ahí.
4. *Intro* hace lo normal con ella: empuñar un arma, comer, beber. Comer necesita la parte Necesidades; vendas y medicinas, Heridas. Sin ellas lo hace la rueda del juego, como siempre.
5. *T* divide un montón, *R* lo ordena todo, *Supr* deja algo en el suelo. Antes pregunta, y queda ahí un día del juego.
6. ¿Demasiadas cosas? No se pierde nada. Lo que te da el juego siempre llega, en una fila propia.
7. *Llavero:* tus coches (Apps de compras) y tus casas (Hogar y sueño), y cómo llegar. *Papeles:* permisos, contratos y lo que coleccionas.
8. La ventana se cierra sola en una misión, en una escena, al morir y cuando te ve un agente que te persigue. Mientras la policía solo te busque, puedes abrirla.
9. Las armas solo se muestran y se empuñan. La rueda de armas del juego queda como está.

**Teclas:** Abrir y cerrar (libre)

[Estado y detalles (en inglés)](MODS.md#inventory)

#### Hogar y sueño

Compra y amuebla casas, guarda efectivo en una caja fuerte, cobra alquileres y duerme: en casa, en el coche o en la calle.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Más de cincuenta casas en venta, en la app *Casas* de tu móvil: precios por zona, tu *siguiente paso* y lo que te espera. En *Tierra, agua y aire* hay campos de vuelo, muelles, locales y parcelas. Tus aviones y barcos están allí gratis.
2. Antes de comprar: *ve al agente*, mira de día y de noche, pide una *inspección*. Luego *haz una oferta*: una razón cierta baja el precio, tres ofertas al día. Cuando sea tuya, *Amueblar esta casa* coloca muebles reales.
3. Una *tecla en la puerta* también muestra la oferta: pago completo o *hipoteca* con una cuota al día. Si compras por móvil, las *llaves* esperan en la puerta: cógelas una vez, y *Ir a casa* te lleva.
4. *Amuéblala*, con una *caja fuerte* para tu dinero. Para la *Sandbar House* de Key Lento hay siete mobiliarios a elegir. Sin alarma puede atraer *ladrones*: si estás cerca, puedes pillar a uno en la puerta. Ayudan las cámaras, un seguro o un perro en casa.
5. Las casas en las que no estás dan *alquiler* a mediodía: de un *inquilino* que eliges o de *huéspedes por noche*. Los buenos *vecinos* ahuyentan a los ladrones. *Habitaciones* en Big Day Motel, Easy Inn y Velvet Palm por un día: paga en la puerta, duerme o dúchate dentro.
6. Una casa cuesta un poco cada día: en *Mantenimiento* hay reparaciones y obreros. *Vende* con el agente o por tu cuenta. *Quién vive aquí* (en pruebas): da una llave a Jason o a Lucia, a quien no estés jugando. Solo vienen en persona si lo activas.
7. Pulsa <kbd>Num 7</kbd> para dormir. El reloj avanza y despiertas descansado. No mientras te buscan, luchas o conduces. *Esperar*, en la misma página, solo deja correr el reloj mientras estás ahí: no descansas, te entra hambre y sueño.
8. *Dónde* duermes importa: en casa cuenta cada hora, en el coche menos, bajo la *lluvia* casi nada. En la calle pueden despertarte o robarte. *Cuánto tiempo* está en la página Dormir. *Esconderse*: tras tu propia puerta, las estrellas se van una a una.

**Teclas:** Ir a casa (libre) · Llamar a mis animales (libre) · Amueblar esta casa (libre) · Dormir ahora <kbd>Num 7</kbd> · Esperar, o dejar de esperar (libre)

[Estado y detalles (en inglés)](MODS.md#home-and-sleep)

#### Vecinos

De cuatro a seis personas alrededor de cada una de tus casas. Recuerdan lo que hiciste y hablan a tu favor o en tu contra.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Alrededor de cada *casa* tuya viven de cuatro a seis personas. Necesitas una: activa *Hogar y sueño* y compra una.
2. Cada uno tiene su *carácter*. El estricto nunca olvida el ruido, el amable valora el doble cada ayuda.
3. De vez en cuando pasa algo: ruido, un coche ante la entrada, un paquete, dinero prestado. Una *carta* pregunta qué dices. Todo se puede responder por teléfono.
4. Una vez al día, uno de ellos está fuera de tu casa. *Habla* con ellos: en la puerta cuenta más que por teléfono.
5. Cada dos semanas hay una *fiesta en la calle*. Lleva algo, siéntate con alguien, di unas palabras o manda una tarta.
6. A partir de 60 de 100 *hablan por ti* en oficinas y en el juzgado, y vigilan la casa. Por debajo de 30 hablan contra ti.
7. Una *pelea* se puede arreglar: pide perdón, paga a alguien que medie, o nos vemos en el juzgado.

[Estado y detalles (en inglés)](MODS.md#neighbours)

#### Economy (dinero y gastos)

Impuestos, gastos de vida, facturas, inversiones, un coche que necesita papeles. El dinero cobra sentido.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. El dinero sirve para algo: *gastos*, *impuestos*, *tasas*, *seguros* y *facturas*, según los días del juego. Los precios van *sin impuesto de venta*, como en América: se suma después de cada compra.
2. El *equilibrio del dinero* decide lo que paga el trabajo y lo que cuesta un día: *como antes*, *equilibrado* o *estricto*. Equilibrado: una hora de cualquier trabajo da unos $4,000 al principio y $11,000 en el rango más alto, y el alquiler llega cada día.
3. Lo que no puedes pagar queda pendiente y se cobra en cuanto hay *efectivo*. A los dos días está *atrasado*. Si nunca pagas, va *por pasos*: carta, un tercio del sueldo, ahorros y al final un coche. Nunca tu casa.
4. Necesitas *permiso de conducir*, un coche matriculado y un seguro. Con el seguro del coche un perito mira el coche dañado y paga. También hay cobertura para *daños a otros*, un *abogado*, *baja laboral* y tu *negocio*.
5. Ingresa $10,000 que nadie pueda explicar y el banco *investiga*: tres días sin tu dinero del banco. *Enseñar tus papeles*, mandar a un *abogado* o esperar, todo vuelve.
6. En el *móvil*: *Banco*, *Invertir*, *Impuestos*, *Licencias* y *Documentos* con tus nóminas. En *Préstamo y crédito*: *por qué tu puntuación* es así, préstamos para *coche* o *negocio*, *plazos* y un *plan con administrador*.
7. *Impuestos*, en pruebas: por *tramos* o con un solo tipo, una vez al día, de cada sueldo como *empleado* o apartados por ti. Tras una declaración redondeada pueden pedirte *tres recibos*: nómina, *registro de viajes* y de dónde vino el dinero.
8. *El dinero de un vistazo*: qué vino de dónde, qué rinde una hora de trabajo, un *presupuesto*, tu próximo objetivo. *Libro de cuentas*, en pruebas: cada apunte de cada mod con recibo, y tras cargar, si libro y dinero *coinciden*.

[Estado y detalles (en inglés)](MODS.md#economy--money-balancer)

#### Agenda

Un calendario para todas las partes, tres ideas para hoy, metas largas y un diario que se escribe solo.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Un calendario para todos tus mods: juzgado, alquiler, un cliente fijo, un cumpleaños. *Seis minutos reales* antes de una cita te avisa y, si quieres, te muestra el camino.
2. Cada mañana trae *tres ideas* para el día: un trabajo, una persona y una sorpresa. Si las dejas, no pierdes nada.
3. Seis *caminos* de cinco pasos: casa, trabajo, gente, calle, conducir, colección. Dan *títulos* y abren cosas nuevas aquí.
4. El *diario* se escribe solo: unas líneas por cada día del juego, los últimos 30, con una frase tuya si quieres. También como *archivo de texto*.
5. *El largo camino*, en pruebas: ocho capítulos de un motel a una casa, una empresa y algo grande. La gente escribe, te espera y recuerda tus respuestas. Empiézalo en su página; descansa o termínalo cuando quieras.
6. Ponte un *objetivo con dinero*, en pruebas: el libro de cuentas cuenta lo que ganas, y el diario lo que un día trajo y costó.
7. Con *Apps del teléfono* lo tienes todo también en el teléfono: Navegador y luego Agenda.
8. Apunta una *cita propia* en el panel del mod, si quieres para el lugar donde estás.

**Teclas:** ¿Qué podría hacer hoy? (libre)

[Estado y detalles (en inglés)](MODS.md#planner)

#### Trabajo

Un tablón para todos los trabajos: ofertas, rangos que abren cosas nuevas, tu fiabilidad y trabajillos para empezar.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Un tablón para todos los trabajos: en el móvil en *Navegador, Tablón de trabajos* o en esta página por número. Elige uno y empieza el mod al que pertenece.
2. La *fiabilidad* va de 0 a 100. Un trabajo bien hecho da 3 o 4, uno abandonado cuesta 8. Los *pequeños trabajos* solo te necesitan a ti; tres veces *Vigilar* bien hecho cuenta como contrato de vigilante.
3. *Un empleo fijo:* solicítalo en el teléfono o en una oficina de empleo y responde a tres preguntas. Tendrás contrato, jefe, prueba y un próximo turno. Haz ese trabajo ese día, y el turno cuenta.
4. Si faltas a un turno, primero hay un aviso, luego una advertencia y luego el despido. *Avisa de que estás enfermo*, *tómate un día libre* o *renuncia* con tu jefe en los contactos. Una misión nunca cuenta como falta.
5. Lo que callas en la entrevista puede salir a la luz. Dilo, y algunas empresas te contratan igual.
6. Hay *oficinas de empleo* en seis centros cívicos, la página enseña el camino: *Corinne Vale* conoce tu historial, te dice qué empresas te van, responde por ti y te paga un tiempo si trabajaste y perdiste el empleo.
7. Los *cursos* duran unos diez minutos y abren puertas: carretilla, primeros auxilios, vigilante, camión, hostelería. Al salir de prisión o con el subsidio son gratis.
8. Cada trabajo tiene *cinco rangos*. Tu historial, contrato y referencia están en Documentos. Lo estricto que es tu jefe sigue el tono de Better Life, o tu propio ajuste.

[Estado y detalles (en inglés)](MODS.md#work)

#### Carné y cartera

Autoescuela, teórico y práctico. Una app con tu documento, tu carné y tus otros papeles.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Primero eliges: *Ya tengo carné*, y no cambia nada, o *Quiero sacármelo*. Sin él puedes conducir igual, solo la policía lo ve de otra manera.
2. La *Cartera* de tu móvil guarda tu DNI, tus carnés, los papeles del coche en el que estás, el seguro, la tarjeta del banco y los abonos. La *ficha ciudadana* dice quién eres, qué tienes abierto ahora y qué cerrado y por qué.
3. *Teoría*: diez preguntas, ocho tienen que estar bien. El *manual* en la cartera tiene todas las normas y lo que cuestan.
4. *Examen práctico*: siéntate al volante y empiézalo en el móvil. La *línea de arriba* dice qué hacer. El tercer error lo termina, un choque en el acto.
5. Las *prácticas* son tareas sueltas del examen. Nadie las suspende. Para *aviones y helicópteros* hay diez preguntas propias y un examen de vuelo: subir, girar y bajar donde empezaste.
6. Con *doce puntos* te quedas sin carné una semana; los novatos, con *seis*. Un *curso de conducción* quita cuatro.
7. Tu *carné de identidad* puede llevar una foto tuya: *Hacer una foto* en su página de la cartera. Es una *imagen provisional* y se queda en este PC.
8. También el *documento de identidad*, un *pasaporte* y una *licencia de pesca* están en la cartera. Quien pesca sin ella recibe una advertencia y luego una multa. Pon *Licencia de pesca* en *Ligero* y nadie pregunta.
9. Un carné caduca algún día: *renuévalo* en la cartera. Una tarjeta perdida se *pide* allí de nuevo. ¿Una tienda te escribe por algo que nunca compraste? *Denúncialo*, *bloquea* tus papeles, pide *nuevos*.

[Estado y detalles (en inglés)](MODS.md#licence-and-wallet)

#### Permisos de armas

Las armas necesitan un permiso: clases, un curso, una lista de tus armas y una prohibición para quien hace daño. Nunca se te quita un arma.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Ahora las armas necesitan un permiso: *pistolas*, *armas de caza* y *armas de colección* tienen cada una el suyo. Cuchillos, herramientas y bengalas siguen libres.
2. Primero eliges: *registrar lo que tienes* o *empezar de cero*. Nunca se te quita un arma.
3. Un permiso empieza con un *curso*: Marlene Okafor cuenta lo que le pasó a su gente, tú dices qué habrías hecho. En una armería o por teléfono.
4. Luego haces la *solicitud*, esperas la carta y practicas en un *campo de tiro* para el permiso de porte.
5. En la calle un arma va en la funda. Si un agente la ve en tu mano, te dice que la guardes.
6. Quien hace daño recibe una *prohibición de armas*. Un curso, gente que responda por ti y el tribunal la acortan; un indulto acaba con una para siempre.
7. En esta página se elige lo estricto que es. De entrada puedes usarlo todo y la gente reacciona. *Levantar ya la prohibición de armas* acaba con cualquiera.

[Estado y detalles (en inglés)](MODS.md#gun-permits)

#### Apps del teléfono

Correo, contactos, un navegador y todos tus documentos en el móvil, junto a las apps del juego. El banco, los impuestos y las licencias vienen con Economy.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Toca *K*: tu teléfono sale con nuestras apps y el del juego no se ve. Con el teléfono del juego en la mano, la misma tecla cambia al nuestro; una llamada va primero.
2. *Correo*: cartas del banco, las oficinas y quien te mande una factura. Desde la carta vas directo a la app, y algunas las puedes *contestar*.
3. *Contactos*: todos a los que puedes llamar ahora. Las *llamadas perdidas* y el *buzón de voz* están arriba; devuelve la llamada antes de un día.
4. Cuando alguien llama tienes *hasta tres respuestas*. Al volante es un sí o un no. ¿Mejor en silencio? Desactiva *Dejar que llame gente*.
5. *Documentos*: cada contrato, póliza, escritura e informe como papel. Un contrato nuevo también te envía una carta.
6. *Navegador*: calendario, trabajos, noticias, tus coches, notas de lugares y páginas de la ciudad, como casas en venta.
7. *Anuncios*: compra algo, espera el correo, revéndelo. Mira antes las *estrellas*: algunos paquetes no llegan nunca.
8. *Banco*, *Invertir*, *Impuestos* y *Licencias* vienen con *Economy (dinero y gastos)*. Tecla y tamaño: YO > Vista.

[Estado y detalles (en inglés)](MODS.md#phone-apps)

#### Pequeños negocios

Un negocio propio que gana según el reloj: mercancía, caja, gerente, ladrones.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Abre un negocio *donde estés*: un puesto de comida, un lavadero, un bar. Gana por *hora del reloj del juego* mientras esté abierto y tenga *mercancía*. *Regístralo* en el ayuntamiento, o por teléfono por un poco más. Un bar necesita licencia.
2. Pide mercancía o *recógela tú* en coche a mitad de precio. El dinero espera *en la caja*: recógelo, llévalo *al banco* o paga a un *encargado* que te trae el 85 % cada mañana.
3. *Precios y personal* es una página propia: barato o caro, mercancía sencilla o buena. Haz una o dos preguntas a quien pide trabajo antes de contratarlo. No todos son honrados.
4. El personal quiere un aumento, está enfermo o ha metido mano en la caja. Los clientes se quejan, y no siempre con motivo. Habla con ellos *en la tienda* o en *Contactos* en el móvil.
5. De vez en cuando alguien inspecciona *la caja* o *la cocina*. Manda limpiar, y sé sincero o no.
6. Un *puesto callejero* no necesita tienda: un permiso del ayuntamiento, mercancía y gente que dice un precio. Acércate a una tienda y habrá alguien tras el mostrador. *Atiende tú*: seis en tres minutos, dale a cada uno lo que encaja.
7. Una caja llena atrae *atracadores*. Llega a tiempo y huyen, o habla con ellos: páralos, paga una parte o hazles una foto.
8. Tres tiendas con buena fama pueden llevar *una marca*. Con *Economy* una tienda nueva es más grande y sus ingresos pagan impuestos. Las horas que duermes cuentan doce como mucho.

**Teclas:** Recoger la caja aquí (libre)

[Estado y detalles (en inglés)](MODS.md#small-businesses)

#### Trastienda

Un mercado negro en el teléfono: ofertas que cambian cada día, entregas escondidas, vendedores que engañan y un coche que buscan.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Un mercado negro inventado en las *apps de tu móvil*. Pulsa la tecla de las apps, al principio *K*.
2. Cada día *de cuatro a siete ofertas*. Paga en efectivo y recoge a tiempo el paquete junto a una carretera. La *confianza* dice cada cuánto te engañan.
3. Ocho vendedores, cada uno con *su terreno y su carácter*. Los buenos tratos dan confianza, llegar tarde la quita. Mira en *Quién es*.
4. *Regatear*: 10, 20 o 30 % menos, cada uno con su probabilidad. Compra *a crédito*: 15 % más, vence tras un día del juego, unas dos horas.
5. *Queda en persona*, desde el primer trato: ves lo que compras y de noche es más barato. Recuerdan cómo los tratas, y quizá te avisen o te digan qué se busca mañana. *Mira primero alrededor*: ¿dos coches con el motor en marcha? Entonces da la vuelta.
6. Buscan *un coche al día*, uno nuevo como pronto tras 40 minutos de juego: déjalo en el marcador. Algunos tienen que estar enteros o llegar de noche.
7. La *atención policial* crece con lo que compras. Cuanta más, más veces un paquete es de la policía. Baja cada día.
8. Lo que trae un *gran golpe* o tu *perro* se guarda para ti: vendido al momento, o por más a un comprador junto a la carretera. En una calle de mala fama alguien quiere *una décima parte*. El *perista* para tu bolsa está desactivado al principio.

[Estado y detalles (en inglés)](MODS.md#backroom)

#### Amigos

La gente de la calle se hace amiga: queda con ellos, te llaman, y los pierdes si nunca tienes tiempo.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Ponte junto a alguien en la calle y elige *Conocer a la persona de al lado*. Hasta seis personas pueden ser tus amigos.
2. *Quedar:* un amigo espera no muy lejos, con *Marcadores del mapa* en un café, bar, lugar de interés, campo de tiro o circuito real. Allí te hace dos pequeñas preguntas.
3. Cada uno tiene un *carácter*, un *trabajo*, dos gustos y un cumpleaños. El trabajo ayuda una vez cada tres días de juego: mecánica, enfermería, cocina.
4. También te llaman, para quedar o porque te necesitan: *diez minutos reales* para ello. Decir que no está bien, dejar que suene o no aparecer no.
5. El tiempo juntos hace crecer la amistad y calma tus *nervios*. Dejarlos plantados, o traer a la policía, no.
6. Los buenos amigos te prestan dinero y te presentan a alguien. Desde 75 *trabajarían para ti* (el mod Banda). A quien olvidas demasiado tiempo lo pierdes.
7. *Hablar por teléfono* es una charla de verdad: preguntan, y algunos tienen una *preocupación* que dura días. Tu consejo decide cómo acaba.
8. El encuentro necesita *AJUSTES › Labs › generación experimental*, el teléfono no. *Clic derecho* para hablar. En prisión viene a verte tu mejor amistad.

**Teclas:** Sí, quedemos (libre) · Conocer a alguien (libre)

[Estado y detalles (en inglés)](MODS.md#friends)

#### Viajes

Una app de taxi en el móvil: viene un taxi de verdad, te sientas detrás y te lleva. Necesita la generación experimental.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Pulsa la tecla de las apps del teléfono y elige *Viajes*: un taxi de verdad viene y te lleva. Necesita AJUSTES > Labs > *generación experimental*.
2. Di adónde: tu *punto de ruta*, una casa, una clínica, o la comida, tienda u hotel más cercano. Los lugares vienen de la parte *Marcadores del mapa*.
3. Elige *Taxi*, *Confort* o *Lujo*. La página muestra el camino, el precio y cuánto tarda.
4. La lluvia y la hora punta cuestan más, un *viaje compartido* menos. También puedes enviar un taxi a un amigo: *Para otra persona*.
5. El taxi para a tu lado: pulsa la tecla en *Subir*. Pagas cuando estás dentro. *¿No puede llegar hasta ti?* Espera donde está y tú caminas, un quinto más barato.
6. De camino una tecla ofrece *Saltar el viaje* y *Bajar aquí*. En el móvil también puedes pedir *ir más rápido* o marcar otro destino e ir allí.
7. Después valora a quien te llevó, con propina si quieres. Tres veces cuatro o cinco estrellas y será *tu conductor fijo*, un 10 % más barato. Se acuerdan de ti y *también te valoran*.

[Estado y detalles (en inglés)](MODS.md#rides)

#### Salir de noche

Una noche con amigos: cena, un bar, un club y la vuelta a casa.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Una noche de unos *treinta minutos reales*: algo de comer, un bar, un club y el camino a casa. Desde las 18:00, una vez por día de juego.
2. Pulsa *Salir esta noche* en la página. Con *Amigos* vienen hasta dos, uno en persona. Con *Marcadores del mapa* los sitios son reales.
3. Ve a pie. En cada parada tomas una pequeña decisión, y tu amistad tiene algo que decir. Los precios no pasan del *presupuesto* que fijes.
4. En el bar y en el club hay un *portero*: sin máscara, sin uniforme, sin suciedad, sin sangre. $50 pueden ayudar. Tras cinco noches te conoce.
5. Las bebidas cuentan en *Necesidades*. El alcohol se puede desactivar.
6. A casa en *taxi* (la parte Viajes), a pie o al volante. Nadie sube con un conductor borracho.
7. *Siguiente parada* y *Terminar la noche* están siempre ahí y no cuestan nada.

[Estado y detalles (en inglés)](MODS.md#night-out)

#### Noche de casino

Una sala de casino propia: blackjack, ruleta, tragaperras, póquer y juegos pequeños, con el dinero del juego, probabilidades reales y un límite que se cumple.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Una sala propia: *blackjack*, *ruleta*, tres *tragaperras*, *hold'em*, *videopóquer* y cinco juegos pequeños. Solo el dinero del juego, sin conexión con el exterior. Apagado hasta que lo enciendas.
2. Quédate quieto ante uno de los tres casinos del mapa entre las 18:00 y las 4:00 y pulsa la tecla que se muestra.
3. En la *caja* compras fichas. Al irte se pagan solas.
4. Primero fija *lo máximo que puedes perder en un día*. Bajarlo cuenta al momento. Subirlo cuenta desde el día siguiente del juego, nunca mientras juegas. Un día en las mesas va de mediodía a mediodía.
5. Nada está amañado a tu favor ni en tu contra. *Las probabilidades* dice lo que se queda la casa en cada juego. A la larga aquí no gana nadie.
6. Dana reparte. En la barra hay tres clientes, y una vez al día cada uno tiene algo que decir. Lo que contestes tiene consecuencias.
7. *Mostrar ya* salta al final de un giro. *Aspecto y ritmo* lo hace todo más rápido, o inmóvil.
8. Los niveles vienen de las rondas jugadas, no del dinero. Solo traen colores nuevos para la mesa y las cartas.
9. Si te levantas en mitad de una mano de póquer, te has retirado. Si te llama una misión o un peligro, recuperas tus apuestas.
10. *Basta por hoy* y *Siete días de pausa* cierran la puerta para los dos, Jason y Lucia. Nadie la abre antes.
11. Ganar mucho de noche no acaba en la caja: en la puerta puedes pedir un taxi a casa. Si vas a pie, puede que alguien haya visto el dinero.

[Estado y detalles (en inglés)](MODS.md#casino-night)

#### Tu canal

Te haces famoso por lo que de verdad has hecho. Seguidores, patrocinadores ridículos, olas de enfado. Todo inventado, nada sale a internet.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Te haces famoso por lo que *de verdad has hecho*: una huida, un salto largo, una carrera ganada, alguien a salvo. Todo inventado, nada sale a internet.
2. Cuando pasa algo digno de enseñar, espera dos días en la página y en el *navegador* del móvil. Tú decides si lo publicas y cómo.
3. *Tal como fue* es seguro. *Un poco más grande* atrae más gente, hasta que alguien lo descubre. *El mérito, para otros* crece despacio y hace amigos.
4. Los *patrocinadores* pagan bien y piden algo ridículo: un lema, un baño, un día sin correr. Quien rompe el trato devuelve el adelanto.
5. Si la gente se enfada, dura días. Pedir perdón, explicar, callar o atacar: lo que ayuda depende de si tienen razón.
6. La gente te habla por la calle. Lo que piden cuenta más en la siguiente publicación.
7. La publicidad se paga una vez al día. Jason y Lucia tienen cada uno su canal.
8. Un fan que te para se queda quieto y posa para la foto. Cuanto más grande es tu canal, más gente con la que hablas te conoce del móvil.

[Estado y detalles (en inglés)](MODS.md#your-channel)

#### Libreta de sellos

Sellos para los lugares de interés, ocho rutas y visitas guiadas con clientes que siempre quieren algo.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Un librito con 44 casillas vacías. Baja del coche junto a un *lugar de interés*, quédate quieto un momento y recibe su *sello*.
2. Los lugares forman *ocho rutas*, de la playa a la montaña. Quien tiene todos los sellos de una ruta recibe una vez una pequeña suma de la oficina de turismo.
3. Cada ruta que conoces puedes enseñarla a otros: *Hacer de guía*. Te esperan hasta tres clientes, con maletas y deseos.
4. Cada cliente *quiere algo*: un viaje tranquilo, una foto, algo de comer, una historia cierta. Lo que dicen por el camino te lo revela.
5. En cada parada les cuentas algo. La verdad o algo más bonito. Algunos saben más que tú.
6. La paga depende de las paradas, los clientes y tus *estrellas*. Cinco rangos, de Ayudante de verano a Voz de Leonida. Con *Trabajo* las visitas salen en su tablón.
7. Puedes cancelarla cuando quieras. Los clientes cogen un taxi y lo pagas tú.

[Estado y detalles (en inglés)](MODS.md#stamp-book)

#### Al aire libre

Monta una tienda, cocina, siéntate junto al fuego, observa animales y sigue por la mañana.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Monta una tienda, cocina, siéntate junto al fuego, duerme y sigue. Compra *equipo* y *provisiones* en la página: $120, $300 o $600.
2. Aléjate al menos *60 m de cualquier carretera* y de las tiendas, o ve a una *zona de acampada*, y pulsa *Montar el campamento aquí*. Junto al fuego: cocinar, sentarse, hablar, dormir, recoger.
3. En un *parque* o una zona necesitas el permiso de la ciudad o pagar una noche; si no, viene un ranger. Recoge antes de irte: si no, un cuarto del equipo se queda atrás.
4. La app *Al aire libre* del móvil: *Buscar rastros* e ir despacio, contra el viento. *Una caminata* con tres paradas y un diario de lo que pescaste.
5. La *Oficina de fauna* tiene un encargo al día: contar, hacer una foto (Modo foto) o seguir un rastro. *Avisa* de un animal herido, los rangers te lo agradecen.
6. Cazar: activa *La caza tiene reglas*. Entonces hay *temporadas*, un número al día y animales protegidos. Antes van un *curso* y la clase J de Permisos de armas.
7. ¿Has disparado a lo que no debías? *Llama tú a los rangers* y paga la mitad. Dos rangers controlan y se acuerdan de ti. Lo que no es claramente tuyo nunca se te echa en cara.
8. La *carne* va a la sartén, a casa, a un vecino o a una cocina. *Animales que he visto* se llena solo, con tu mejor foto.

[Estado y detalles (en inglés)](MODS.md#outdoors)

#### Autocaravana

Una autocaravana o furgoneta tuya es una pequeña casa: dormir, cocinar, una caja para tus cosas, en un camping o por libre.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Un *'78 Journey*, *'83 Moocher* o *'95 Trotter* tuyo es una pequeña casa, y una furgoneta tuya lo es cuando la *equipas*. Tuyos son los que compraste en la app *Forecourt* (la parte *Apps de compras*).
2. Apárcalo, baja y usa la tecla a su lado: *dormir*, *cocinar*, guardar cosas en la *caja* o *cambiarte de ropa*. Nunca ves el interior: la pantalla se oscurece durante la noche.
3. En una *zona de acampada* la noche cuesta una pequeña tarifa. En otro sitio es gratis, pero por la mañana puede llamar la *policía*, más aún en plena ciudad.
4. Se queda donde lo dejaste. Lo que hay en la caja es de *ese vehículo*: si lo vendes, tus cosas vuelven; robado para siempre, desguazado o embargado, se pierden con él.

**Teclas:** Qué hacer en el vehículo (libre)

[Estado y detalles (en inglés)](MODS.md#camper-van)

#### Apps de compras

Compra coches nuevos y usados, puja en subastas, opera con una moneda inventada y pide la compra a domicilio, todo desde el móvil.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Pulsa la tecla de las apps del móvil. *Forecourt* es para coches, *Gavel* para subastas, *Conch* una moneda inventada, *Larder* para la compra, *Locator* para encontrar tus coches.
2. *Forecourt*: compra un coche nuevo al contado o a plazos. A los tres minutos te espera en un concesionario, y *Enséñame el camino* te lleva. Necesita AJUSTES > Labs > *generación experimental*.
3. Los *coches usados* primero te los enseñan. Revisa el coche, condúcelo tres minutos y devuélvelo: cada fallo que encuentres baja el precio.
4. *Tus coches se quedan donde los aparcas*. Nadie te los trae: recuerda la calle o mira en *Locator*, encuentra coches con *rastreador*. Algunos lo traen, a otros se lo pone un taller. Un coche inalcanzable se puede *recuperar*.
5. *Gavel*: pujar no cuesta nada hasta que ganas. Di lo máximo que darías y la app puja por ti. Tus propios coches también pueden subastarse. Un concesionario nunca da más de lo que te costó el coche.
6. Los pujadores son gente que vuelve. Abre a uno en un lote: pregunta cuánto vale el coche para él, farolea o prométele el siguiente lote. Algunos dicen menos de lo que piensan, y recuerdan las palabras vacías.
7. *Conch* sube tanto como baja, y cada operación tiene una comisión: de media pierdes. Por encima de $5,000 todo el dinero sale de tu cuenta. Nada se paga dos veces, tampoco si cargas una partida entre medias.
8. *Larder*: la comida para tu cocina necesita la parte *Necesidades*. Las cosas para tu bolsa las trae un repartidor, o llegan en una caja a tu lado.

[Estado y detalles (en inglés)](MODS.md#market-apps)

#### Tiendas y mostradores

Tiendas, surtidores, cajeros, banco y hotel como páginas propias, con gente tras el mostrador que se acuerda de ti.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Cajeros, surtidores, tiendas y mostradores tienen páginas propias. Cada tipo tiene su interruptor en la página de esta parte; apagado es el menú del juego.
2. Quédate quieto delante de una tienda, un banco o un hotel. Un aviso abre el mostrador. Marcadores del mapa tiene que estar activado, conoce los sitios.
3. *¿No es la tienda correcta?* Elige "Esto no es correcto" en la página y di qué es. Queda guardado.
4. La gente tras el mostrador te conoce con el tiempo. Ven a menudo y con buenos modos, y sacarás algo de ello. Si la amenazas, también se acuerda.
5. *Repostar:* para junto al surtidor, elige un tipo y corta cuando quieras. Paga en el surtidor o dentro. No te vayas sin pagar.
6. *Banco:* el préstamo, los ahorros y las facturas necesitan Economy. El surtidor y el lavado necesitan Cuidado del coche.
7. *Salas en las que entras:* más de 800 cafés, tiendas, oficinas, consultas, hoteles y pisos. Ponte delante de la entrada, una tecla te lleva dentro. Ve al mostrador, y sal por la misma puerta.
8. *Recepciones reales:* la oficina municipal en el *edificio Harrelson*, el bufete *Harper Simmons*, los seguros en la *Limit Tower*, la oficina de empleo en *Cospace*, la inmobiliaria *Caminos Associates*. Entra desde la calle mientras haya alguien en el mostrador.
9. *Mostradores reales:* en unos 150 bancos, tiendas y restaurantes del juego te atienden en el propio mostrador. Entra por la puerta y ponte junto a la caja mientras alguien trabaje allí. Donde el juego vende por sí mismo, se queda su propio menú.
10. *Recuerdos y hoteles:* nueve tiendas de recuerdos venden cosas pequeñas en la caja; la ropa y las gafas de sol las vende el propio juego. En las recepciones del *Hotel Sapphire*, *The High Life*, el *High Tide* y el *Rico Huxley* hay una habitación para ti.
11. *Iglesia, juzgado, escuela nocturna:* hay una de cada, y todas las iglesias, los juzgados y las escuelas del mapa llevan a ella. En la iglesia puedes rezar, dar algo, hablar con el *pastor* o ayudar. *Los domingos de diez a doce* hay misa.
12. En una misión cada tienda es la del juego.

[Estado y detalles (en inglés)](MODS.md#shops-and-counters)

#### Hardcore

Un juego más difícil: lo que cambia está en su propia página.

1. Hace el juego más difícil y más real. Elige *Realista* o *Hardcore* en su página.
2. Te curas despacio o nada, vas más lento malherido y te quedas antes sin aliento. *Los tiros a la cabeza matan.*
3. En un coche, <kbd>Supr</kbd> abrocha el cinturón. Sin él, un choque fuerte te cuesta salud: cuanto más rápido ibas, más.
4. La policía recuerda el *coche en que huiste* y te multa por correr si lo ve. Morir cuesta una factura del hospital.
5. *Una vida*: empieza una partida en su página. Cuenta días, dinero y actos hasta que mueres. Tus partidas guardadas quedan como están.
6. El *libro de reglas* ajusta Necesidades, Heridas, Tiroteos, Police Supremacy y Economy con un solo nivel. *Desafíos*: sin armas de fuego, nunca al volante, empezar de cero.
7. En las misiones del juego nada de esto cuenta. Cada parte tiene su interruptor; si cambias uno, el nivel pasa a *Propio*. *No* lo devuelve todo.

**Teclas:** Cinturón puesto / quitado <kbd>Supr</kbd>

[Estado y detalles (en inglés)](MODS.md#hardcore)

#### Sensaciones del cuerpo

Tu estado se nota: sudor, ropa mojada y latidos en los bordes de la pantalla. Una vista que se balancea y una puntería inestable están en pruebas.

1. Tu estado se ve en tu personaje y en la pantalla: sudor, ropa mojada, un latido cuando tienes heridas graves.
2. La *vista se balancea* cuando te falta el aliento, tiembla cuando tienes frío y se desvía con mucho calor o alcohol. Solo se muestra la señal más fuerte.
3. Con Heridas y Necesidades activadas, un brazo herido y los nervios de punta te hacen temblar al apuntar.
4. En las misiones del juego hace pausa. Cada pieza tiene su interruptor en su página. La sangre, el aspecto de poca salud del juego y la marca de sangrado están en pruebas.

[Estado y detalles (en inglés)](MODS.md#body-feedback)

### La ciudad

#### Tráfico de la ciudad

Los conductores responden a tus luces, se quejan si estorbas y quieren arreglar los accidentes. Sirenas, hora punta, eventos de tráfico.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Los demás conductores tienen carácter: responden a tus ráfagas, se quejan si estorbas y quieren arreglar los accidentes.
2. Sube a un coche y ponte detrás de alguien.
3. Pulsa <kbd>Re Pág</kbd>: el coche de delante recibe tus ráfagas. Unos *aceleran* o *se apartan*, otros *frenan* o se enfadan.
4. ¿Le has dado a un coche? El conductor baja. *Acércate*: paga, avisa al seguro, discute o pregunta a quien lo haya visto. O vete y reza para que nadie apunte tu matrícula.
5. ¿Alguien está *herido*? Quédate: vienen una ambulancia y una patrulla. Si te vas, es una fuga. Un día después *te escriben*.
6. *Aparcar:* un coche dejado en la calzada recibe una multa a los diez minutos. Al lado y en los aparcamientos está seguro. ¿Diste a un *coche aparcado*? Deja una nota, o confía en que nadie mirara.
7. Con la *sirena* puesta, los coches de delante se apartan. La *hora punta* (apagada al principio) llena las calles según la hora, y un barrio está peor que el resto: las noticias dicen por qué.
8. *Sucesos:* un coche averiado, un conductor furioso, un autoestopista, un ladrón de coches, un accidente ajeno. Ahí baja y *mira primero*: no todos necesitan una ambulancia, y sacar a alguien puede empeorarlo.

**Teclas:** Dar luces al coche de delante <kbd>Re Pág</kbd>

[Estado y detalles (en inglés)](MODS.md#city-traffic)

#### Vida en la calle

A la gente de tu alrededor le pasan cosas: ladrones, atracadores, alguien que se desmaya. La calle recuerda lo que haces.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. De vez en cuando pasa algo cerca de ti, con gente que *ya está en la calle*. Se marca en el mapa y la tarea sale arriba. Hay dieciséis tipos, cada uno con su interruptor.
2. *Tirón:* atrápalo a pie. *Pelea:* apunta o ponte en medio. *Desmayo:* quédate al lado 6 s. *Turista perdido:* acompáñalo hasta la marca.
3. *Música, alcohol, despiste, discusión, colecta, pedida, coche abierto:* acércate y elige. Hay dos o tres salidas, y no todas son amables.
4. *Cada barrio* tiene su propia opinión de ti. Solo cuenta lo que alguien ve, y un día después lo saben los barrios vecinos.
5. Quien recibió tu ayuda o fue atrapado por ti puede *volver* uno o dos días después. Y *la calle se acuerda:* durante tres días, donde hiciste algo bueno o malo, la gente se gira, graba o saluda.
6. *El pánico se contagia:* uno huye del peligro y unos pocos a su lado corren también. Y alguien puede *grabar* lo que haces: apúntale o acércate, o la gente te conocerá por el clip unos días.
7. Las *bandas* también te recuerdan. Si hieres a uno, van a por ti; los regalos y los paquetes hacen amigos. Los trabajos y rangos se activan en *En pruebas*.
8. Prueba uno: *Iniciar un evento ahora*, en el panel. En una calle concurrida funciona mejor.

**Teclas:** Decir que sí en un evento (libre) · Iniciar un evento ahora (libre)

[Estado y detalles (en inglés)](MODS.md#street-life)

#### La gente responde

La gente te habla con las voces del juego: cuando chocas, les apuntas, los salvas, estás herido o te buscan. Se acuerdan de ti.

1. Los transeúntes dicen algo acorde: cuando chocas con ellos, les apuntas, los salvas, o si estás herido, te buscan o llevas un coche rápido.
2. Hablan con las voces del juego. Si una voz no tiene esa línea, sale un texto corto junto a la persona.
3. Ven más cosas: tu perro, ropa nueva, una máscara, un coche destrozado, lo que este barrio piensa de ti y lo que escriben las *Noticias de la ciudad*.
4. Responde: asigna la tecla *Responder: elegir qué decir*. Tienes ocho segundos, cinco maneras de decirlo y una ronda más después.
5. Te recuerdan un tiempo: trátalos mal o bien y vuelve a verlos.
6. Es poco frecuente a propósito. *Cuánto hablan* y *Pausa tras un comentario* lo cambian, y cada motivo tiene su interruptor.
7. *Toca la bocina* y se quejan. Si nadie lo hace nunca, pon en *Mi tecla de bocina* la tecla con la que tocas.
8. También notan la *sangre*, el *alcohol* y la *suciedad*. Si alguien pregunta por tu perro, di que sí: se sienta y lo acarician.

**Teclas:** Mi tecla del claxon (libre) · Responder: elegir qué decir (libre) · Responderles: con amabilidad (libre) · Responderles: con descaro (libre)

[Estado y detalles (en inglés)](MODS.md#people-answer)

#### Conversaciones

Habla con cualquiera: quiénes son, la hora, el tiempo y lo que has hecho deciden lo que dicen. Se acuerdan de ti y a veces te hablan primero.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Habla con la gente y reaccionará: lo que dicen encaja con quiénes son, la hora, el tiempo y lo que has hecho. Quien lo *vio* te hablará de ello durante diez minutos: explícate, pide perdón o invita a un café.
2. Con las manos vacías, mira a alguien a menos de cuatro metros y pulsa *brevemente* el botón derecho del ratón. El enfoque propio del juego sobre ellas no aparece, salvo con personas de la historia o de un evento.
3. Responde con 1 a 9, las flechas o el ratón; el signo › abre más respuestas. Alejarte o un segundo clic derecho lo termina. En una misión todos quedan en manos del juego.
4. Lo recuerdan. Quien te dice su nombre o habla contigo un buen rato es *conocido*: lo encuentras en su sitio de siempre a la misma hora, o con cita.
5. *Preguntar algo*, luego *Quiero preguntarte otra cosa*: rumores, trabajo o lo que les preocupa. Hay quien tiene una *historia*, contada en tres a cinco encuentros.
6. ¿Alguien coge el teléfono tras una amenaza? Tienes *diez segundos* para volver a hablar con esa persona o marcharte.
7. Con ropa de policía hay *Asunto policial*: documentación, testigos, un arresto. El coche patrulla de *Servicios de la ciudad* se lleva a la persona.
8. Tus propias frases van en *my_lines.txt*, en la carpeta de la parte. Para autores: *docs/lua-api.md*, Conversations, y *examples/small-mission*.

**Teclas:** Tecla para hablar, además del clic derecho (libre) · Hablar por la ventanilla (libre)

[Estado y detalles (en inglés)](MODS.md#conversations)

#### Police Supremacy

La policía hace su trabajo: para, multa y arresta, a ti y a otros.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. La policía hace ahora *trabajo policial*. Correr, un choque o un *coche robado* cuentan si un agente lo *ve*: para, quédate en el coche y enseña tus papeles. Si sigues, una estrella. Con *Control de tráfico* el agente viene a tu ventanilla.
2. Lo que alguien vio entra en tu *expediente*. Tras un veredicto es una *condena*: también la ven las empresas y el banco. *Documentos*, *Registro* dice cuánto dura cada anotación, qué hace y qué puedes hacer.
3. Lo que no pagas trae dos avisos y luego una *orden de arresto*: el próximo control acaba en arresto. Paga aquí o en el móvil y desaparece. Un asunto abierto puede traer a un *detective*: admítelo, calla o cuenta una historia.
4. ¿Ningún agente cerca? Solo un *testigo* puede avisar, y tarda 12 segundos: apunta al marcador rojo o paga $100. ¿Empezaron ellos? *Quédate* 20 segundos: tus estrellas esperan y solo será una nota.
5. ¿Una o dos estrellas? Guarda el arma y *quédate quieto* cerca de un agente: una multa o, con *Prisión*, una condena corta si quieres. Abatido con estrellas, *te esperan* fuera del hospital (en pruebas).
6. Quien pelea o roba coches cerca de un agente es *detenido*, y también quien *te ataca* si un agente lo ve. Devuelve el golpe solo con los *puños* y no se te culpa de nada. Solo se dispara a quien dispara. *Servicios de la ciudad* los recoge.
7. Tú eliges lo estricta que es la vida: *relajada*, *seria* o *estricta*, para todas las partes. En pruebas: con tres estrellas puede haber una *banda de clavos* delante, con un hueco al lado. Apagado al principio: *controles*, *uniforme de policía*, agentes que *te derriban*.
8. Si estás en un coche o llevas un arma, un agente cercano *te dice qué hacer* (en pruebas): fuera, guarda el arma, quieto. Si huyes, primero hay un aviso. Con las esposas puedes *hablar*, callar o pedir un *abogado*.

**Teclas:** Pagar al testigo (libre)

[Estado y detalles (en inglés)](MODS.md#police-supremacy)

#### Escena del crimen

Donde ha pasado algo grave, la policía corta la calle: vallas, policía científica, focos por la noche, curiosos y la prensa.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Donde alguien ha sido *asesinado o herido de gravedad*, la policía acordona el lugar. Necesita *Servicios de la ciudad*. Todo está en pruebas.
2. Dos agentes ponen vallas a ambos lados y los coches *dan la vuelta*. Si conduces, busca otro camino.
3. *Detrás del cordón* no pintas nada: dos avisos y luego una multa. De servicio puedes entrar.
4. La *policía científica* va de huella en huella. De noche hay *focos*. Lo que encuentren cuenta al final.
5. Habla con *la policía* o con los curiosos. Puedes contar lo que viste. No todo el mundo dice la verdad.
6. La *prensa* también puede preguntarte. Lo que digas sale en el periódico, y alguien puede recordarlo.
7. ¿Fuiste *tú*? Entonces puedes recoger los casquillos antes de irte, o no acercarte. Ocho horas después ya no hay nadie.
8. Uno o dos días después hay un *resultado*. Donde murió alguien hay velas y flores durante tres días.

[Estado y detalles (en inglés)](MODS.md#crime-scene)

#### Prisión

Tras un arresto, si dices que sí: una condena corta en Hamlet, con tareas que la acortan y fianza.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. En pruebas. Tras un arresto se te pregunta si quieres cumplir condena en *Hamlet*. Si dices que no, no pasa nada. Si te entregas a *Police Supremacy*, eliges entre condena o multa. *Expediente y juzgado* también puede mandarte aquí.
2. Un día allí son diez minutos reales, según el reloj de la prisión: *recuento, desayuno, trabajo, patio, cena, cierre*. Una condena corta empieza poco antes del patio. Primero un agente *os anota a ti y a tus armas* en la comisaría. Siguen siendo tuyas.
3. Duermes y comes en el *bloque de celdas* del juego, junto al patio. Con *Tiendas y mostradores* hay un *taller* para el trabajo. Si una sala no aparece, la sustituye el vestíbulo de la comisaría.
4. Ve a un símbolo y úsalo. El *trabajo* tiene varios pasos, da un sueldo y acorta la condena. La buena *conducta* también, un tercio en total.
5. En el patio hay un guardia y dos de cuatro presos. El *matón* puede pedirte dinero: llama al guardia, paga, plántate o vete. Las armas y las peleas activan la *alarma*. Una llamada al día y, con una condena más larga, una visita.
6. *Pagar la fianza* lo termina en cualquier momento, salvo tras una muerte. Se te pregunta antes, y es dinero de verdad. *Nunca buscado* y *La policía te ignora* están activos mientras cumples, y después como antes.
7. Una condena del juzgado puede esperar tres días con la *oficina de fianzas*, o una corta se cumple por las noches: *tercer grado*. Si mueres allí, despiertas en la *enfermería* y la condena sigue.
8. *Pararlo* siempre te devuelve al instante a donde estabas. Desactivar esta parte también. *Probar* lo muestra todo sin arresto.
9. Tras diez minutos o más, o una condena del tribunal, hay *condicional*: dos charlas con tu *agente* en una comisaría, sin armas ante la policía, una noche en casa. Un *nuevo comienzo* trae tres empresas, un paquete y un cuarto. Termínala en la página.

**Teclas:** Pagar la fianza (libre) · El plan del día (libre)

[Estado y detalles (en inglés)](MODS.md#prison)

#### Expediente y juzgado

Lo que hiciste recibe una fecha, un abogado y una sentencia. Puedes prepararte hasta el último momento.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Un delito *medio* o *grave*, o el tercero leve en cinco días del juego, trae una *citación*. Llega por correo y está en *Documentos* en tu móvil.
2. El papel muestra la *probabilidad de condena* y de qué se compone. Lo que hagas antes de la vista la cambia.
3. Contrata a un *abogado* en un bufete o por móvil. En persona también *prepara una cosa* contigo (en pruebas). Paga los *daños* o habla con el *testigo* cerca del lugar. Uno de cada tres sobornos se descubre.
4. Llega *puntual* al juzgado, con buen aspecto y sin arma en la mano. La vista son cuatro preguntas cortas, en la *sala del tribunal* si Tiendas y mostradores está activado.
5. ¿Sin tiempo? *Adelántala* por $500 o deja que se decida *por escrito* sin ti.
6. El veredicto: libre, una multa, trabajo comunitario, libertad condicional, prohibición de conducir, un curso o prisión. *No culpable* te devuelve la multa.
7. *Algo grave* cuesta una parte de tu dinero, unos minutos de cárcel y una larga *libertad condicional*. Si te condenan otra vez antes de que termine, cumples también el *resto* (en pruebas).
8. ¿Una multa pequeña o un veredicto te parecen injustos? *Recurre* en siete días. Un veredicto también puede empeorar.
9. Sin delito, pero en el juzgado: *servicio de jurado*, donde decide tu voto, y *pequeñas demandas* por un sueldo, una fianza o un daño. ¿Solo curiosidad? *Probar: una vista ahora* no tiene consecuencias.

[Estado y detalles (en inglés)](MODS.md#record-and-court)

#### Oficina judicial

Pequeñas demandas: un sueldo, una fianza, una abolladura o una mala reparación. Tú reúnes pruebas y un juez decide.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Alguien te debe un sueldo, una fianza o el precio de una abolladura, o te lo reclama a ti. No es un delito, y acaba en el *juzgado de pequeñas demandas*.
2. Una carta dice de qué se trata y hasta cuándo responder. El papel está en *Documentos* en tu teléfono: *Pequeñas demandas*.
3. Reúne primero *pruebas*: escríbelo, haz fotos donde pasó, pregunta a alguien experto o a alguien que confíe en ti.
4. Un *requerimiento certificado* cuesta poco. Algunos pagan al ver el sello.
5. *Preséntala* en el juzgado entre las 9 y las 16, o por teléfono: más caro y un día después.
6. La vista son dos o tres decisiones. Ve en persona o declara por teléfono: entonces te creen un poco menos.
7. ¿Debes algo? Págalo, ofrece la mitad o deja que decida el juzgado. Lo que no puedas pagar de una vez va en *cuatro partes*.
8. Si no dices nada, se decide *sin ti*.

[Estado y detalles (en inglés)](MODS.md#court-office)

#### Control de tráfico

Una patrulla te para, el agente se acerca a tu ventanilla y quiere ver tus papeles.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Ibas *demasiado rápido*, quieren ver tus *papeles* o tu coche *encaja con una descripción* (en pruebas): una patrulla se acerca por detrás con las luces puestas. Échate *a la derecha* y para. Si frenas, tienes más tiempo.
2. Quédate en el coche. Un agente va a *tu ventanilla*, el otro no te quita ojo. Los dos se van cuando termina.
3. El panel muestra *cuánta paciencia* les queda. Sé amable, bromea, discute o calla: los tranquilos perdonan más, los estrictos no se ríen. *Se acuerdan de ti* durante semanas: una mentira, un aviso, una buena palabra.
4. *Sin permiso*: primero multa y un día para enseñarlo, luego el coche se queda, a la tercera te *detienen*. *Retirado*: se queda al momento. Sigue siendo tuyo, marcado en el mapa. Si te lo llevas *antes de tiempo*, la próxima patrulla lo sabe.
5. ¿Demasiado alcohol, un coche robado o una *orden de arresto*? Eso va en serio. Puedes ofrecer dinero. Pocos lo aceptan. Los *puntos esperan* hasta que acabe el día siguiente: *recurre* en Documentos, y cuenta lo que dijiste en la ventanilla.
6. Si no paras, hay un aviso más. Después consta en tu *expediente*. Solo hay una estrella si lo activas.
7. *Terminar esto*, en la página o con una tecla, lo acaba en cualquier momento, sin consecuencias. *Prueba: un control general* te enseña uno al momento.
8. En pruebas. Al principio desactivado: los *controles* al lado de la carretera.

**Teclas:** Terminar esto (libre)

[Estado y detalles (en inglés)](MODS.md#traffic-stop)

#### Normas de tráfico

El límite de la carretera en pantalla. Correr, los semáforos en rojo, la acera y el sentido contrario son infracciones.

1. Las carreteras tienen su propio *límite de velocidad*: el juego lo conoce y esta parte lo muestra en pantalla.
2. Correr, un semáforo en rojo, la acera, ir en sentido contrario, golpear un coche o a alguien y conducir borracho son infracciones. Un *agente tiene que verlo*.
3. La parte *Control de tráfico* manda al agente a tu ventanilla. Sin ella te para *Police Supremacy*, y sin ambas recibes una multa.
4. *Radares*: treinta fijos, tres cambian cada día. Un destello, y una o dos horas del juego después una *carta* con la multa y los puntos.
5. Siete días limpios del juego quitan *tres puntos*. El *curso de conducción* de esta página quita cuatro: frenada de emergencia, mantener el límite, marcha atrás.
6. Una multa se paga al momento, pero sus *puntos esperan* hasta que acabe el día siguiente. *Recúrrela* en Documentos en tu móvil o, más barato, en una ventanilla: si se anula, vuelve el dinero.
7. *Cómo conduces* es una nota de 0 a 100. Desde 80 las multas por carta cuestan menos, por debajo de 35 más.
8. Cada infracción tiene su interruptor en la página de la parte. En pruebas, desactivado al principio: girar sin intermitente.

[Estado y detalles (en inglés)](MODS.md#traffic-rules)

#### Ritmo de la ciudad

Las calles siguen el reloj, la lluvia y el tipo de lugar: vacías de noche, llenas en hora punta, animadas en la playa.

1. Las calles siguen la hora, el tiempo y el tipo de lugar: vacías a las cuatro de la mañana, llenas en hora punta.
2. Sal a distintas horas: tranquilo con lluvia, animado en la playa de noche, muerto en un centro comercial tras el cierre.
3. El *fin de semana* la noche acaba dos horas más tarde y la playa está llena de día, mientras las oficinas están medio vacías.
4. Algunos días hay *partido* en un estadio o *mercado*. Alrededor las calles siguen llenas; la página y las noticias dicen dónde.
5. Solo quita gente y tráfico, nunca añade nada a lo que pone el juego.
6. La ciudad tiene un *año* de ocho semanas: cuatro festivos con paga doble, día de paga cada dos viernes, *semana de carreras*, *semana de la música* y *temporada de tormentas*.
7. *Trabajar gratis*: el banco de alimentos, el refugio o la playa, entre las nueve y las cinco. Sin dinero, pero tras tres veces responden por ti, también ante un juez.

[Estado y detalles (en inglés)](MODS.md#city-rhythm)

#### Noticias de la ciudad

Una página en el navegador del móvil donde la ciudad habla de lo que pasó de verdad.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. La ciudad habla de lo que ha pasado de verdad. Cada línea viene de algo que hiciste tú u otra persona; nada es inventado.
2. En el teléfono: *Navegador* y luego *Noticias de la ciudad*. La página de esta parte en el menú muestra lo mismo. Hasta cinco noticias por día del juego, la más importante primero.
3. Lo importante dura días: lo que se sabe, lo que encuentra la científica, cómo termina. *Dos periódicos* lo cuentan, uno sobrio y otro ruidoso, y la primera noticia a veces se equivoca. Lo que *nadie vio* no sale en el periódico.
4. Al principio eres *alguien*. Luego conocen tu coche, tu ropa y al final tu nombre. Los días tranquilos hacen olvidar.
5. Una *entrevista*, una vez al día: con calma mejora tu nombre, a lo grande te hace famoso. *Ines Calder* y *Rocco Vane* escriben sobre ti. Llaman, están en tus contactos y recuerdan cuándo mientes.
6. Una mala noticia desaparece por entre $500 y $5,000, una vez cada tres días; una *falsa* se corrige gratis. Pagan por una buena foto del lugar y por algo que nadie sabe. Las amenazas acaban en el periódico.
7. La *pista del día* es verdad: un trabajo que alguien ofrece ahora, o algo en venta.

[Estado y detalles (en inglés)](MODS.md#city-news)

#### Temporada de tormentas

Cuando el tiempo se pone feo: un aviso, ventanas que asegurar, salidas de ayuda y daños después.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. El mal tiempo importa. Esta parte nunca cambia el tiempo; espera las tormentas que trae el juego.
2. Un *aviso de tormenta* te da unos dos minutos. Ve a la puerta de tus casas y tiendas y *asegura las ventanas*, o llama a *Reparaciones de tormenta*.
3. Cada minuto de tormenta cuesta dinero donde las ventanas están abiertas. Los sitios asegurados están casi a salvo, con *sacos de arena* aún más. Un *kit de tormenta* ayuda si se va la luz.
4. Ahí fuera la gente necesita ayuda: tablas, sacos de arena, un camino a un sitio seco. Están marcados en el mapa.
5. Después: arregla el daño en la puerta por un cuarto del precio. A los dos días lo hace un albañil y manda la factura. Durante un tiempo existe el trabajo *Limpiar tras la tormenta*.
6. *Perseguir la tormenta*: con un medidor de viento hacia la marca, mide desde 600 m, no a menos de 150 m. Cuando gira tienes 25 segundos. Vende los datos y las fotos.
7. En *Las calles* puedes activar más, en pruebas: gente que corre a casa, ramas y un carril cortado después, y vecinos a los que puedes ayudar a limpiar.
8. Con *Un tornado de vez en cuando* una mala tormenta puede traer uno. Se te avisa un minuto antes: apártate de su camino.
9. ¿Ninguna tormenta a la vista? El *Simulacro de tormenta* de la página lo enseña todo, sin daños.

[Estado y detalles (en inglés)](MODS.md#storm-season)

#### Hospital

Una ambulancia te lleva a ti o a un herido. Con sanitarios, médicos y hospitales marcados en el mapa.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. *Llama a una ambulancia* en esta página o por teléfono: vienen un conductor y dos sanitarios. Hasta entonces una voz te dice qué hacer: *hacerlo ayuda* (en pruebas). Quédate quieto mientras te atienden.
2. Luego elige: *ir con ellos*, *estar allí al momento* o quedarte. Durante el viaje una tecla te lleva allí o te deja bajar. Tu coche espera, y después te preguntan cómo vuelves.
3. En el hospital: *examen*, *tratamiento* y lo que te llevas, cada respuesta con su precio. *Cuenta al médico cómo pasó*: la verdad ayuda. Una *operación* necesita tu sí, y salir demasiado pronto se paga (en pruebas).
4. Déjalo cuando quieras: solo pagas lo hecho. Llévate una *baja*, *pastillas* o una *revisión*, y tómate las pastillas cuando te avisen. ¿Con salud? En la entrada puedes *donar sangre* (en pruebas).
5. ¿Hay alguien herido en el suelo? *Llévalo a un hospital*: en ambulancia o en tu propio coche. Lo entregas *dentro* al médico (en pruebas). No cuesta nada, y puedes *visitarlo* durante tres días.
6. Doce hospitales son *marcas rojas* en el mapa. En la entrada una tecla te lleva dentro, con el médico. Si no se puede entrar, el médico sale.
7. En pruebas: en el vestíbulo puede haber otros antes que tú: espera tu turno o paga. En el *Vice City Hospital* puedes entrar andando. Tras morir *despiertas en el hospital*: $300. Un interruptor lo desactiva.

[Estado y detalles (en inglés)](MODS.md#hospital)

#### Servicios de la ciudad

El lado público de la ciudad: una ambulancia de verdad con sanitarios, bomberos, autobús y tren entre las estaciones, oficinas con horario, avisos.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. La ciudad en tu teléfono: pulsa *K* y abre *Ciudad*. Sin *Apps del teléfono* está lo mismo en la página del mod. Las estaciones y oficinas vienen de *Marcadores del mapa*.
2. *Ambulancia:* dos sanitarios van a ti por *$220*, el seguro paga su parte. Los *bomberos* vienen gratis. Una *patrulla* recoge a los detenidos. La *grúa* lleva tu coche a un taller o a casa, desde *$120* (*en pruebas*).
3. *Otra persona necesita ayuda:* llama a la *central* en Contactos o en la app City y di lo que ves: de eso depende quién viene. Si hay peligro, la policía entra primero. Una falsa alarma es una advertencia, luego *$150*.
4. *Denunciar un delito:* viene una patrulla y el agente vuelve a preguntar. El resultado llega a tu correo al día siguiente. En el mostrador de *Hamlet* entras a ver a un agente. Una denuncia inventada cuesta *$150*.
5. *Mostradores:* ante el ayuntamiento, la oficina de impuestos y la comisaría hay alguien con una carpeta mientras están abiertos. Coge número. El pase de un día cuesta allí *$7*, en el teléfono *$10*.
6. *Ayuntamiento:* tu dirección, un abono semanal por *$25*, permisos para acampar y para un puesto callejero, un nombre nuevo. Cada diez días, una *asamblea*: ve y habla, o vota por escrito. Lo que decide vale diez días. *En pruebas.*
7. *Correos:* las cartas certificadas esperan allí cinco días, o te las leen por teléfono por *$9*. Los *objetos perdidos* se entregan en cualquier mostrador. En festivos las oficinas cierran, el teléfono nunca.
8. *Autobús y tren:* ponte a menos de 120 m de una estación y elige destino, por *$2.50 a $6*. Llega un autobús: sube, y una tecla salta el resto del viaje.
9. Los vehículos y las personas necesitan *AJUSTES › Labs › generación experimental*. Sin eso todo va por el camino corto: un momento a oscuras o una llamada de la policía.

[Estado y detalles (en inglés)](MODS.md#city-services)

### Conducción

#### Control de crucero

Num 9 mantiene tu velocidad, Num + y - la cambian; al frenar se apaga. También un limitador.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Mantiene tu velocidad para que disfrutes del paisaje.
2. Sube a un coche y ve a más de 20 km/h.
3. Pulsa <kbd>Num 9</kbd>: el coche mantiene esta velocidad.
4. <kbd>Num +</kbd> y <kbd>Num -</kbd> la cambian. Cuánto suma cada pulsación lo eliges en su página.
5. El freno, el freno de mano, bajar del coche o un choque lo apagan al instante. *Reanudar* recupera la última velocidad.
6. *Aparte* puede más: respetar el límite de la calle y mantener distancia con el coche de delante. Al principio ambos están apagados.
7. El *limitador* de su página funciona al revés: conduces tú, pero nunca más rápido que la velocidad fijada. Descansa durante una misión.

**Teclas:** Control de crucero sí / no <kbd>Num 9</kbd> · Más rápido <kbd>Num +</kbd> · Más lento <kbd>Num -</kbd> · Reanudar (libre)

[Estado y detalles (en inglés)](MODS.md#cruise-control)

#### Cuidado del coche

Un coche gasta combustible, se ensucia, y su motor y neumáticos se desgastan. Gasolineras, bidón, lavado, asistencia, intermitentes.

1. Un coche gasta combustible, se ensucia y se desgasta. El nivel de combustible está en el widget Indicadores de mods y en el velocímetro.
2. Siéntate al volante. La página de la parte muestra por lo que ha pasado el coche.
3. Un motor gastado falla, los neumáticos gastados patinan con lluvia, y el aceite viejo y la batería agotada también se notan. Distancia, desgaste y *choques* bajan el precio al venderlo; una revisión compensa un poco.
4. *Llena el depósito* en una gasolinera; Marcadores del mapa te lleva. ¿Sin gasolina por el camino? Ve *a pie* a por un bidón, espera a la asistencia o pregunta a alguien en la acera.
5. *Talleres:* para en uno de los 41 y elige: aceite, frenos, batería, neumáticos, neumáticos de lluvia o todo. El trabajo barato no es el mejor.
6. *Asistencia:* llega un mecánico y mira el motor. Quédate con el coche; pagas cuando termina.
7. *Un coche volcado* (en pruebas): ponte al lado cuando esté quieto. Empújalo hasta ponerlo sobre las ruedas si hay sitio, o deja que lo levante la asistencia.
8. Intermitentes y *luces de emergencia*: asígnales teclas en la página de la parte. *Frenos gastados, averías y arranques en frío* tienen allí interruptores, en pruebas.

**Teclas:** Repostar o usar un bidón (libre) · Asistencia en carretera (libre) · Intermitente izquierdo (libre) · Intermitente derecho (libre) · Luces de emergencia (libre)

[Estado y detalles (en inglés)](MODS.md#car-care)

#### Flechas de ruta

La ruta GPS como flechas en la carretera.

1. Flechas 3D luminosas muestran el camino *sobre la carretera*.
2. Pon un punto de ruta en el mapa y abre su página en Better Life para cambiar el aspecto de las flechas.
3. Están en tu lado de la carretera y suben y bajan con ella. Unos segundos antes del *próximo giro* se iluminan, y abajo pone izquierda o derecha, la calle y a qué distancia está.
4. En el destino hay una *señal*. Poco antes lees qué hay allí, si suele estar abierto y dónde puedes aparcar.
5. Todo el camino o solo cerca de los giros, hasta dónde, forma, tamaño, altura y flotar: todo en su página. Durante las misiones descansan, salvo que las quieras ahí.

**Teclas:** Todo el camino / solo en giros (libre)

[Estado y detalles (en inglés)](MODS.md#route-arrows)

#### Compraventa de coches

Mira coches usados, encuentra sus defectos ocultos, arréglalos y véndelos con beneficio.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Compra coches usados, arréglalos y véndelos con ganancia. *Cuatro anuncios al día*, nuevos como pronto tras 40 minutos de juego: en el teléfono, en *Navegador › Coches usados*, o en esta página.
2. *Ir a verlo*: coche y vendedor esperan junto a una carretera cercana. Hay cinco cosas que mirar y *tiempo para dos*. Una frase del anuncio puede ser una pista.
3. Cada fallo que encuentras juega a tu favor. *Pide un 10 o un 20 % menos*, cada uno con su probabilidad. Pregunta por qué se vende: el motivo también cuenta. Si pides dos veces en vano, se van.
4. ¿No cuadran los papeles? Entonces el coche es *robado*. La policía se lo lleva tarde o temprano, y consta en tu expediente.
5. Puedes tener *dos coches a la vez*, tres días cada uno. Un *experto* encuentra todos los fallos por $150, el *taller* arregla lo que conoces.
6. El coche *se queda donde lo aparcas*. Ve hasta él, *lávalo* y pon un anuncio en el periódico: los compradores van al coche. Un precio bajo trae a tres personas, uno alto solo a una.
7. Los compradores también encuentran fallos. Di lo que está mal y te descontarán menos. Si lo callas, quizá *se quejen uno o dos días después*: responde en Contactos o en la página. Algunos vuelven y esperan *un precio de cliente fijo*.
8. Tras tres días *se lo queda un concesionario* por el 60 % de lo que vale. Con *Cuidado del coche*, los choques y las revisiones que faltan bajan el precio. Las sumas de más de $5,000 pasan por tu cuenta.

[Estado y detalles (en inglés)](MODS.md#car-trade)

#### Concesionarios

Alguien delante de diez concesionarios: consejo, prueba, regateo, tu coche viejo como parte del pago, cuotas y garantía. Necesita Apps de compras.

**Necesita:** *AJUSTES › Labs*, generación experimental.

1. Diez *concesionarios* del mapa tienen a alguien delante, de 9 a 20 horas, o dentro si las puertas están abiertas (en pruebas). Cada uno tiene una forma de tratar y memoria. Necesita la parte *Apps de compras*, que guarda los papeles de tus coches.
2. Habla con ellos: *pide consejo*, mira lo que hay y haz que *saquen un coche a la calle*. Tienes tres minutos al volante. Devuélvelo entero. Si lo compras, está ahí y te lo llevas tú.
3. *Regatear*: cada forma muestra sus posibilidades. Unos bajan el precio, otros prefieren añadir algo. Ve a fin de mes, o por la tarde a quien esté cansado.
4. *Entrega tu coche viejo* por uno nuevo. Miran lo que ha pasado: los choques y las revisiones perdidas (*Cuidado del coche*) te cuestan dinero.
5. Paga al contado, en *5, 10 o 20 cuotas*, o en *leasing* un coche nuevo y decide al final. Con buen crédito es más barato; con tres cuotas sin pagar se lo llevan.
6. El contrato está en *Documentos* y en la app *Showroom*: una matrícula provisional, una garantía, a veces una *llamada a revisión*. Si te saltas una revisión, se acaba la garantía.
7. *Rudy* tiene coches baratos y no lo dice todo. Mira, conduce, lleva a Ines, que sabe de motores, y *pídelo por escrito*: en el juzgado de pequeñas demandas cuenta el papel.
8. Sin generación o Marcadores del mapa todo va por la app *Showroom*. Quien vuelve paga menos.

[Estado y detalles (en inglés)](MODS.md#car-dealers)

#### Velocímetro y ordenador de viaje

La velocidad en pantalla mientras conduces, y un ordenador de viaje: distancia, tiempo, media y máxima.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. La velocidad en pantalla mientras conduces, y un ordenador de viaje: distancia, tiempo, media y máxima.
2. Sube y conduce a alguna parte. La velocidad se ve desde el primer metro.
3. *Registro:* un minuto después de bajar, el viaje queda anotado: desde, hasta, distancia, tiempo.
4. Un viaje durante un trabajo cuenta como *trabajo*. En la página o en Documentos del teléfono puedes indicarlo tú.
5. *Para los impuestos:* Documentos, en el móvil, suma los últimos 7 días, cuánto fue trabajo y cuánto de eso es solo tu palabra.
6. Todo se ajusta en su propia página.

[Estado y detalles (en inglés)](MODS.md#speedometer-and-trip-computer)

### En pantalla

#### Indicador de estado

Salud, resistencia, enfoque y tus necesidades en un widget, con marcas de lo que va mal o bien.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Salud, resistencia, enfoque y tus necesidades en un widget, con marcas de lo que va mal o bien.
2. *Solo lo que falta* en su página deja la pantalla vacía: aparece una línea para lo que escasea, y señales de agujetas, nervios y condicional.
3. Todo se ajusta en su propia página.

[Estado y detalles (en inglés)](MODS.md#status-display)

#### Efectos de estado

Lo que te hace tu estado: bien comido, descansado e hidratado ayuda; el hambre, la sed y el cansancio te pasan factura.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Lo que te hace tu estado: bien comido, descansado e hidratado ayuda; el hambre, la sed y el cansancio te pasan factura.
2. Con Necesidades activado también cuentan el *entrenamiento*, el café, la comida rápida, un resfriado, el estómago revuelto, el calor y tus nervios.
3. Su página muestra cada efecto con su *causa*, cuánto dura y *qué ayuda*.
4. Todo se ajusta en su propia página. *Prueba* te deja probar los efectos.

[Estado y detalles (en inglés)](MODS.md#status-effects)

#### Indicador del clima

El clima actual y la hora en pantalla.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. El clima actual y la hora en pantalla.
2. *En el aire* dice lo que de verdad cae y sopla: lluvia ligera o fuerte, una pausa seca, viento, niebla. *Lo siguiente* dice cuánto ha avanzado el cambio.
3. En su página hay también un *consejo*: chaqueta si llueve, agua si hace calor, luces con niebla. Un interruptor lo lleva a la pantalla.
4. Todo se ajusta en su propia página.

[Estado y detalles (en inglés)](MODS.md#weather-display)

#### Indicador de búsqueda

Las estrellas de policía, cuánto falta para la siguiente y si te persiguen o solo te buscan.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Las estrellas de policía, cuánto falta para la siguiente y si te persiguen o solo te buscan.
2. En su página: una *orden de arresto*, la *libertad condicional* y si la *descripción* de tu ropa y tu coche aún encaja. Un interruptor lo lleva a la pantalla.
3. Todo se ajusta en su propia página.

[Estado y detalles (en inglés)](MODS.md#wanted-display)

#### Indicador de arma y mira

El arma de tu mano con calibre y balas, y una mira mientras la del juego está oculta con su HUD.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. El arma de tu mano con calibre y balas, y una mira mientras la del juego está oculta con su HUD.
2. Con *Hardcore* y su interruptor *Las armas pueden encasquillarse* la página dice también lo sucias que están tus armas.
3. Con *Permisos de armas* dice si el arma en tu mano tiene su permiso; un interruptor lo pone en pantalla.
4. Todo se ajusta en su propia página.

[Estado y detalles (en inglés)](MODS.md#weapon-display-and-crosshair)

#### Barras de vida enemigas

Una fina barra roja sobre la cabeza de quienes luchan contra ti. Se vacía con la salud que pierden.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Una fina barra roja sobre la cabeza de quienes luchan contra ti. Se vacía con la salud que pierden.
2. Quien se rinde tiene una barra *pálida*.
3. Con un interruptor, la gente que buscas para la oficina de fianzas y los cazadores que van a por ti llevan su *nombre* encima.
4. Todo se ajusta en su propia página.

[Estado y detalles (en inglés)](MODS.md#enemy-health-bars)

#### Flechas de amenaza

Pequeñas flechas rojas señalan a quienes luchan contra ti fuera de la vista.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Pequeñas flechas rojas señalan a quienes *luchan contra ti* y no están a la vista.
2. Cuanto más cerca, más *intenso* el rojo. Una flecha vale por todos los de esa dirección.
3. El propio juego dice quién lucha contra ti. No se marca a quien solo parece peligroso.
4. Tres interruptores te avisan pronto, en *ámbar*: cazarrecompensas que llegan, tu *perro* si hay alguien armado cerca y agentes que ven tu arma.
5. El alcance, el tamaño y la distancia al centro son controles de la página de ajustes de esta parte.

[Estado y detalles (en inglés)](MODS.md#threat-arrows)

#### HUD del juego automático

Oculta el HUD del juego mientras el indicador de estado está activado, y con él su minimapa: el juego nunca lo dibuja solo.

**Encendida desde el principio** en cuanto *Better Life* funciona.

1. Oculta el HUD del juego mientras el indicador de estado está activado, y con él su minimapa: el juego nunca lo dibuja solo.
2. En una *misión* ambos vuelven por sí solos: solo ellos muestran el objetivo. Después se van otra vez.
3. *Solo nuestros indicadores*, en pruebas: un interruptor para todo. Primero mira si los nuestros están activos: salud, estrellas, arma y camino. Tras una *muerte* o una *detención* vuelven un rato los del juego, y mientras mantengas una *tecla* a tu elección.
4. *Perfiles*: una opción propia para ir a pie, pelear, conducir y hacer fotos. Desactivado hasta que lo actives.
5. Todo se ajusta en su propia página.

**Teclas:** Mantén para ver los del juego (libre)

[Estado y detalles (en inglés)](MODS.md#game-hud-automatic)

#### Marcadores del mapa

Símbolos sobre hospitales, policía, gasolineras y otros lugares cercanos, tus propios lugares en el mapa, tu coche aparcado y una flecha que te guía.

1. Marca lugares en tu mapa y vuelve a encontrarlos.
2. *Marcar este sitio*, en el panel, pone un marcador donde estás; *Marcar mi punto de ruta*, donde está tu punto. Hasta 20. Los cinco más cercanos esperan también en el borde del *minimapa* del menú.
3. Dale a cada uno un nombre, un color y una *nota* que lees al llegar. *Llévame allí* muestra una flecha y la distancia.
4. Baja de tu coche y tendrá su propia marca; *Llévame a mi coche* te lleva de vuelta. *Todos mis coches en el mapa* muestra los que son tuyos.
5. *Lugares de Leonida* encuentra el hospital, gasolinera, banco, tienda o sitio de interés más cercano de 46 tipos, dice si suele estar abierto y te lleva.
6. Los lugares cercanos llevan un *símbolo*; en una sala, solo aquel al que te guía. El mapa del menú de pausa los muestra *todos con su nombre*: apunta a uno para ver su horario habitual y si puedes *entrar*. La página *Mapa del mundo* elige los tipos.
7. Las *puertas* más cercanas por las que puedes entrar también están en el minimapa, como símbolos verdes. En pruebas.
8. Tus *citas* del próximo día de juego y el *trabajo* cercano también tienen su señal, si otras partes los crean. El nombre del barrio aparece al llegar. Aquí también están las casas, clínicas y circuitos de otros mods.

**Teclas:** Marcar este sitio (libre)

[Estado y detalles (en inglés)](MODS.md#map-markers)
