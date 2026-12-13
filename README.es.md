# MHXX + Generations para Android y PC

Juega tu propia copia de Monster Hunter XX o Monster Hunter Generations en Android, de forma nativa y con controles
táctiles pensados para el teléfono, y en una PC con Windows con teclado, ratón o mando ([PC (Windows)](#pc-windows)).
No es un emulador: el código del juego se recompila de antemano a código nativo de tu aparato, y corre sobre un runtime
propio que hace el trabajo de la consola, con los gráficos dibujados con Vulkan.

**Este proyecto no incluye código del juego, archivos del juego, ROMs, parches ni keys. Necesitas tu propia copia del
juego.**

MHXX + Generations para Android y PC es el cuarto port de la serie, hecho igual que
[MH4U para Android y PC](https://github.com/khorne-hub/4u-native),
[MHGU para Android y PC](https://github.com/khorne-hub/gu-native) y
[MH3U para Android y PC](https://github.com/khorne-hub/3u-native): la misma app, opciones, controles, multijugador y
comodidades, sobre estos dos juegos. Una sola app juega los dos, cada versión con su propio código del juego:

| Versión | Qué necesitas |
|---|---|
| **Monster Hunter XX 1.4 en inglés** | XX de Japón, y su actualización 1.4 con la traducción al inglés de la comunidad |
| **Monster Hunter XX 1.4 en español** | XX de Japón, y su actualización 1.4 con el parche en español de la comunidad |
| **Monster Hunter Generations 1.0** | Generations de EE. UU., el juego solo |

XX solo salió en japonés, así que juégalo con una traducción: la de inglés o la de español, sobre la actualización 1.4.
Sin la actualización, la app igual abre XX 1.0, en japonés.

[Read this guide in English](README.md)

Habla con otros jugadores y pide ayuda en el [Discord](https://discord.gg/sk5xEjEMwF) de la comunidad.

## Qué ofrece

### Imagen y rendimiento

- **60 FPS y más:** el **Límite de FPS** va de 15 a 240. El juego mantiene su velocidad; solo se dibujan más o menos
  cuadros
- **La resolución de tu teléfono** para la imagen 3D por defecto. Bájala en el engranaje, **Gráficos y audio**,
  **Resolución 3D**, hasta la de la consola
- **Pantalla ancha igual a tu pantalla**, de los teléfonos más anchos a las portátiles 4:3, o una forma que elijas (de
  4:3 a 21:9). El 2D nunca se estira, el **campo de visión** se puede cambiar, y las pantallas de carga llenan la
  pantalla
- **El HUD en los bordes de la pantalla**, con **Tamaño del HUD** de 60 a 100 %
- **Modo gama baja** para teléfonos débiles, con **Tostadora** y **Ladrillo** como sus otras opciones
- Interruptores propios para los **filtros de pantalla** del juego, sus **efectos** de partículas y su **pasto**. Se
  apagan al momento
- **Generación de cuadros**, **FSR 1**, **Color**, el **filtro PS1**, **packs de texturas HD** y **tu propio driver de
  GPU**, por tu cuenta y riesgo
- **Modo de pantalla única:** los menús de la pantalla táctil aparecen sobre la principal cuando el juego abre uno, y
  nunca mientras juegas: el menú del título, la elección de la partida, los mostradores de misiones, las tiendas, la
  herrería, las cajas de objetos, las Artes de Caza y los estilos, los menús del Felyne, el bistró de Generations, las
  preguntas de sí / no. Los manejas con los botones, el pad de menú o deslizando. El botón de la pantalla táctil la trae
  de vuelta para lo que todavía necesita un dedo
- **La app en carmesí y dorado**, los colores del logo del XX
- Un contador de FPS opcional, con la temperatura del teléfono
- La pantalla táctil también puede ir junto al juego, debajo o en una esquina (movida, de otro tamaño, transparente u
  oculta)
- **SGSR 1** (engranaje, **Gráficos y audio**, **Filtro de escalado**): Snapdragon Game Super Resolution 1 agranda la
  pantalla de arriba en una sola pasada, más liviano que FSR 1, en cualquier GPU, con su propia **Nitidez de SGSR 1**
  (80 % por defecto). En el teléfono el filtro también tiene **Píxeles nítidos**
- **Resolución 3D por encima de la pantalla:** **Resolución 3D** también tiene 125, 150 y 200 % (en rojo): la imagen se
  dibuja más grande y se achica, más nítida, pero usa más GPU y memoria y puede bajar los FPS, calentar el teléfono o
  cerrar el juego. Bajo tu responsabilidad
- **Viñeta** (engranaje, **Gráficos y audio**, **Color**, apagada por defecto): las esquinas de la pantalla de arriba más
  oscuras, de 0 a 100, nunca la pantalla táctil ni este menú
- **Límite de calor** (engranaje, **Gráficos y audio**, y en la pantalla de creación, el mismo ajuste): **Normal**, para
  teléfonos, o **Alto (ventilador)**, solo para equipos con ventilador como las consolas portátiles: el juego no manda
  sus hilos a los núcleos de ahorro y sube los relojes antes, y la creación en el teléfono aguanta un escalón de calor
  más y pausa con la batería a 52 °C en vez de 47 °C. En un teléfono sin ventilador puede calentarse demasiado y gastar
  la batería más rápido: bajo tu responsabilidad
- **Tamaño del contador de FPS:** Chico, Mediano (por defecto) o Grande
- **Límite de calor: Sin límite** (1.2; engranaje, **Gráficos y audio**, y en la pantalla de creación), además de
  **Normal** y **Alto (ventilador)**, con su aviso en rojo: el equipo puede calentarse mucho y gastar mucha más batería.
  Bajo tu riesgo

### Controles táctiles

- Una palanca, la cámara arrastrando, una píldora de ataques, y botones para rodar, cubrirse, envainar, apuntar, fijar y
  centrar la cámara
- **Los controles siguen al juego:** la cacería, los menús, las charlas, y arcos y ballestas con un diseño propio (un
  botón de disparo grande, recargar, apuntar, capas y munición)
- **Las Artes de Caza como botones:** cada uno muestra si se está cargando, si está listo o en uso
- **Los movimientos de apoyo del Felyne cazador como botones,** con la carga real del medidor y el nombre del movimiento
- **La patada en ZR y la cámara de objetivo en ZL**
- **La barra de objetos sin la cruceta:** un toque usa el objeto, deslizar gira la barra, y sus flechas la siguen. Los
  atajos de objetos del juego están en la pantalla principal
- **El pad de menú:** una cruceta con L y R bajo tu pulgar en los menús del juego, también en las ventanas que preguntan
  cuántos
- **La glaive insecto y el hacha cargada:** R+X, R+A y R+B para la glaive, y los frascos del hacha cargada en el HUD
- **Fijar:** la cámara sigue girando hacia el monstruo (el de la cámara de objetivo, o el grande más cercano). Arcos y
  ballestas giran hacia él al apuntar
- **La cámara:** arrastrar, la palanca derecha, un ratón o el **giroscopio** giran la cámara del propio juego en una
  cacería
- **El mapa como pieza del HUD,** y un botón **Mapa** que lo muestra o lo oculta
- **Controles y HUD a tu gusto:** mueve y cambia de tamaño cada botón y cada parte del HUD (el reloj, la vida y el
  aguante, el filo, el nombre del cazador, el mapa, la barra de objetos), y oculta las que no quieras. **Acomodar el HUD
  para el táctil** corre el HUD para que no lo tapen los controles táctiles
- **10 perfiles de controles**, botones combinados, botones que quedan apretados (**Mantener**) y tus propias imágenes en
  los botones
- **Las acciones del pueblo** (Gestos, Conectar, Amigos, el Mapa del mundo) sin la pantalla táctil
- **El teclado del teléfono** para el nombre de tu cazador y las otras cajas de texto del juego: lo que escribes va a la
  caja del propio juego
- **Juegos de imágenes, por nombre y por arma:** una imagen con el nombre de un botón va sola a ese botón al agregarla:
  `<botón>.png`, como `attack.png`, `dodge.png`, `guard.png`, `sheathe.png`, `stick.png`, `stick_knob.png`,
  `menupad.png`, `ml.png` o `combo1.png` (la ventana **Imagen** del editor dice el nombre de cada botón). Con un arma
  adelante, `<arma>-<botón>.png`, se ve solo con esa arma en la mano: `gs`, `ls`, `sns`, `db`, `hammer`, `hh`, `lance`, `gl`, `sa`, `cb`, `ig`, `lbg`, `hbg`, `bow`, `prowler` (por ejemplo `gs-attack.png`,
  `bow-fire.png`). En Android, **Agregar imágenes** toma una carpeta entera de una vez; en PC, varios archivos. Los
  nombres son los mismos en los ports de MHGU, MHXX, MH4U y MH3U, así un juego se puede compartir (exporta un perfil para
  compartirlo con sus imágenes)
- **Una imagen en cada botón:** las pestañas del pad del menú (L y R) y SELECT también llevan una, y el editor las mueve
  y les cambia el tamaño por separado. **Letras**, en la ventana **Imagen**, dibuja las letras de un botón (A+X) sobre tu
  imagen
- **Nombres de perfiles:** la página de un perfil, **Nombre**: un nombre tuyo (Arco, Lanza, Emulador...), que se ve en
  las listas
- **Botón de correr solo** (engranaje, **Controles**, **Botones en la pantalla**, apagado por defecto): un toque arranca
  una carrera que sigue sola; otro toque, la palanca, el arma o un menú la terminan
- **ZR abre el chat en los pueblos:** la ZR táctil en un pueblo abre el chat con el teclado, para escribir una línea en
  el acto; en una misión es la patada
- **Confirmar y Volver en menús** (engranaje, **Controles**, **Botones en la pantalla**, activado por defecto): con un
  menú del juego abierto y la pantalla táctil oculta, dos placas, **Volver (B)** y **Confirmar (A)**, donde la pantalla
  no tiene esos botones
- **Rueda de objetos** (1.2; engranaje, **Controles**, **Botones en la pantalla**, **Rueda de objetos**, apagada por
  defecto): la bolsa como un anillo de 8 lugares, cada objeto siempre en la misma dirección, con los íconos, nombres y
  cantidades del juego. Se abre con su botón (mantener y deslizar hasta un objeto, o tocar y tocar un objeto), con una
  pulsación larga en la barra de objetos, con una tecla en PC (G, con el ratón) o con un botón del mando que elijas
  (con la palanca derecha). **Usar el objeto elegido en la rueda** (apagado por defecto) lo usa en el acto
- **Rueda de objetos: dónde se abre y su tamaño** (1.2.1; **Personalizar controles y HUD**, o **Tamaño de la rueda** y
  su posición horizontal y vertical en **Controles**, **Botones en la pantalla**): arrastra la vista previa del anillo
  adonde quieras que se abra y cambia su tamaño (50–120 %); **Restablecer** la vuelve al centro y al 100 %. Mientras no
  lo muevas, el botón de la rueda queda junto a la barra de objetos.
- **Perfiles de controles de otro port** (1.2; la página de un perfil, **Importar de otro juego**): un perfil del port
  de MHGU, MHXX, MH4U o MH3U que esté en este equipo (`Documents/<juego>/profiles`, la carpeta de khorne-ports, o un
  .zip que hizo su **Exportar**) pasa a este, y se listan los controles que este juego no tiene. Cada port deja una
  copia de sus perfiles en `Documents/<juego>/profiles` para los otros
- **La carrera trabada sigue** (1.2) después de abrir y cerrar un menú: la carrera trabada de la palanca y el botón de
  correr solo la retoman al cerrarse el menú; con el menú abierto, la palanca mueve su cursor
- **Botones de Artes de caza con anillo** (1.2): un anillo alrededor de cada botón se llena con el medidor del Arte;
  hasta que se llena el botón está atenuado y no hace nada, y en verde el Arte está lista. **Artes de Caza con mando**
  (engranaje, **Controles**, apagado por defecto) los deja, con sus anillos, en la pantalla principal mientras un mando
  oculta los controles táctiles

### Mandos y teclado

- Un mando oculta los controles táctiles. **START+SELECT** abre las opciones
- La palanca derecha gira la cámara, y su clic fija al monstruo
- Botones por su lugar o por sus letras, la velocidad de la cámara, la zona muerta, y **Mapear un mando** para uno que el
  juego no lee bien
- **Un teclado y un ratón en el teléfono:** las teclas mantenidas caminan y giran la cámara, y un ratón capturado la gira

### Ayudas de caza (todas opcionales)

- **Las barras de vida de los monstruos**, con los nombres del juego en el idioma de tu versión
- **Números de daño**, con los colores de **Por golpe** (los puntos débiles en naranja, los de tu Felyne en blanco),
  también en los monstruos pequeños
- **Los monstruos siempre en el mapa**, como con una bola de pintura
- **El arco y las ballestas apuntan al monstruo** que tiene delante el cazador
- **Árbol de armas: mostrar lo que sigue** (engranaje, **Gráficos y audio**, **Pantalla y HUD**, **Ayudas de caza**,
  apagado por defecto): el árbol de armas nombra cada mejora de la línea, con sus datos y materiales, en vez de un "?"
  después del paso siguiente

### Comodidades (todas opcionales)

- **Recolectar todo** lo que tiene un punto de una vez, o **mantener A** para recolectar una y otra vez
- **Moverse corta el flex**, y **B corta el afilado**
- **Comer y beber más rápido**
- **La caja de suministros sin espera,** y **saltar escenas con A**
- **La pantalla de recompensas sin tiempo límite**, **enviar todo a la caja** (también las recompensas de tu Felyne), y
  **ZL+ZR termina la espera** al final de una misión
- **El árbol de armas de la herrería:** mientras la lista de Forjar o Mejorar de la herrería muestra un arma, un botón (o
  la palanca derecha) abre su árbol con los íconos del juego: el ataque, el elemento o el estado, el filo, la afinidad,
  las ranuras, la rareza y lo que hace falta para forjarla o mejorarla

### Y más

- **Partidas:** importar desde Azahar, Citra, Checkpoint, JKSM o cualquier carpeta, exportar, una **Carpeta de partidas**
  propia (para una app de sincronización), y una copia en `save_backups` de cada partida que un cambio reemplaza
- **Tu cazador entre XX y el port del MHGU:** **Partida del port del GU** y **Partida para el port del GU** pasan una
  partida de un juego al otro, en los dos sentidos
- **Misiones de evento:** en XX y Generations viven dentro de la partida. **Importar misiones de evento (DLC)** las trae
  de otra partida tuya
- **Mods y trucos:** mods en el orden de carga que elijas, con sus choques a la vista, y trucos en el formato de Azahar
- **El idioma de Generations:** inglés, español, francés, alemán o italiano (engranaje, **Sistema**, **Idioma del juego**)
- **Multijugador:** hubs en internet sin abrir puertos, salas en tu red y las de Azahar, teléfonos y PC juntos, el chat, y
  las opciones en línea del port del MHGU (vida de los monstruos según la cantidad de cazadores, monstruos pequeños
  sincronizados, misiones de aldea en el hub). Mira [Jugar con otros](#jugar-con-otros)
- **Jugar con jugadores de MHGU:** la XX 1.4 se junta con el port del MHGU en los mismos hubs, en la misma Wi-Fi sin
  servidor o por internet. Mira [Jugar con el port del MHGU](#jugar-con-el-port-del-mhgu)
- **Capturas**, **Verificar archivos del juego**, una pantalla de error con **Compartir registro**, el juego espera
  mientras las opciones están abiertas (jugando solo) y mientras la app no está a la vista, un acceso directo en la
  pantalla de inicio, y un aviso cuando sale una versión nueva
- **El código del juego creado en el teléfono**, sin PC
- **khorne-ports** (1.2; engranaje, **Sistema**, **Tu partida**, **Carpeta de partidas**, **Usar khorne-ports
  (sincronizar)**; Android y PC): una carpeta para las partidas de todos los ports, `khorne-ports/MHXX`, para que una
  app de sincronización la lleve entre tus PC y teléfonos. Antes se copia y se comprueba tu partida, con un respaldo;
  si la carpeta ya tiene otra partida, se muestran las dos y eliges; si otro port ya la usa, el inicio lo ofrece.
  **Sincronizar entre dispositivos** lo explica paso a paso
- **La actualización desde la app** (1.2, solo la app oficial y la versión de PC oficial): mira
  [Actualizar a una versión nueva](#actualizar-a-una-versión-nueva)

Lo que todavía no está: las figuras amiibo.

## ¿Qué tan bien anda?

Medido en los teléfonos durante el desarrollo, un minuto en cada escena, con la imagen 3D a la resolución de la consola
en una pantalla de 720 líneas (33 %), pantalla ancha, y el límite de FPS en el refresco más alto de la pantalla. El número
entre paréntesis es el 1 % más lento de los cuadros.

| Aparato | GPU | RAM | Límite | XX 1.4, una misión | XX 1.4, Bherna | Generations, una misión |
|---|---|---|---|---|---|---|
| Galaxy S25 Ultra | Adreno 830 | 12 GB | 120 | 115,3 (56,8) | 117,2 (58,1) | 118,2 (59,4) |
| Anbernic RG406V | Mali-G57 | 8 GB | 60 | 58,9 (41,2) | 60 (57,7) | 59,8 (45,2) |
| moto g06 power | Mali-G52 MC2 | 4 GB | 120 | 59,3 (28,7) | 59,9 (45,6) | 60,0 (49,3) |

La misión es Tackling the Tetsucabra, en la Frontera Jurásica, girando la cámara. El Galaxy corrió con batería, con el
perfil de batería de Game Booster.

XX y Generations dibujan la escena una sola vez por cuadro, con el 3D estereoscópico de la consola apagado, como el MH4U y
el MH3U (el juego la dibujaba dos veces, una por ojo, aunque no hubiera 3D para ver). En el moto g06 una misión pasó de
45 a 60 FPS en pantalla, y el juego en sí anda a unos 69 ahí, más que los 63 del MH4U en el mismo teléfono; Bherna
también anda a unos 60. **Si tu teléfono se calienta o no llega a 60, baja el límite de FPS** (30 es el de la consola), o
prueba el Modo gama baja.

## Qué necesitas

- **Un aparato Android:** Android 9 o más nuevo, de 64 bits, con Vulkan. Probado en GPU Mali y Adreno. Un teléfono con
  Android de 32 bits (muchos teléfonos Android Go) no puede instalar la app.
- **Unos 4 GB libres** en el aparato: XX ocupa unos 2,4 GB, y la app necesita unos 1,4 GB más mientras crea el código del
  juego.
- **Conexión a internet** la primera vez que la app crea el código del juego (sus herramientas, unos 100 MB), y
  **tiempo**: alrededor de una hora en un teléfono con 8 GB de memoria, más de dos horas en uno con 4 GB. Una vez por
  versión.
- **Tu propia copia del juego, descifrada:**
  - **Monster Hunter XX** de Japón (título 0004000000197100) como archivo `.3ds` o `.cci`, y su **actualización 1.4**
    como archivo `.cia`, descifrada, con la traducción ya aplicada: la traducción al inglés de la comunidad o el parche en
    español de la comunidad. Los dos archivos van en la misma carpeta.
  - O **Monster Hunter Generations** de EE. UU. (título 0004000000187000) como archivo `.3ds` o `.cci`. No necesita
    actualización.

Este proyecto no explica cómo volcar un juego de tu consola, y no da archivos del juego, parches, keys ni enlaces a ellos.

## Instalación

Lo haces una vez por versión (y el tercer paso otra vez cuando una versión nueva de la app lo pida).

### Paso 1: Pon tu juego en una carpeta

Pon tu juego en una carpeta propia del teléfono o de su tarjeta SD, por ejemplo `MHXX`, en cualquier lugar menos dentro
de `Android/data`. Para XX, pon la actualización 1.4 con tu traducción al lado del juego. Cualquier nombre de archivo
sirve. Un juego por carpeta: Generations va en otra carpeta. Una vez que el juego abre, engranaje, **Sistema**, **Tu
partida**, **Verificar archivos del juego** lee el juego entero y te dice qué falta, qué está cortado o qué cambió.

Si también juegas al MH4U, al MHGU o al MH3U, cada app crea y lee su propio código del juego.

### Paso 2: Instala la app

1. En tu aparato, descarga el APK desde [Releases](../../releases/latest) y ábrelo. Android puede pedirte permitir la
   instalación de apps desde el navegador.
2. Abre **MHXX**, toca **Dar permiso y elegir carpeta** y activa el acceso a los archivos cuando Android lo pida. El juego
   solo lee esa carpeta: ahí no se copia ni se cambia nada.
3. Busca tu carpeta. Aparece con un ✓ y la versión que encontró, por ejemplo *Monster Hunter XX 1.4 (español)*. Toca
   **Usar esta carpeta**.

MHXX es una app propia (`com.mhxx.native`): se instala junto a nuestros otros ports, con sus propias partidas y ajustes,
que se guardan en `Android/data/com.mhxx.native/files`. Para elegir otra carpeta después: engranaje, **Sistema**, **Tu
partida**, **Carpeta del juego**.

### Paso 3: Crea el código del juego

La app no trae código del juego, así que creas el tuyo a partir de tu copia, una vez por versión. No se envía nada a
ningún lado.

La app dice que falta la librería: toca **Crear en este teléfono** y después **Crear**. Más tarde también está en el
engranaje, **Sistema**, **Código del juego**, **Crear el código del juego**.

- La primera vez descarga sus herramientas, unos 100 MB: Python de python.org y Zig, un compilador de C, de PyPI. Los dos
  son software libre, se comprueban antes de usarlos, y nunca se descarga nada del juego.
- Necesita unos 1,4 GB libres mientras trabaja. Al terminar quedan solo las herramientas, y **Borrar las herramientas**
  también las quita. En un teléfono con 4 GB de memoria (RAM), cierra las otras apps antes.
- Tardó 33 minutos en un Galaxy S25 Ultra, 57 minutos en una Anbernic RG406V (8 GB) y 2 horas 11 minutos en un moto g06
  power (4 GB). Sigue con la pantalla apagada o en otra app, con su avance en una notificación. Si se corta, **Seguir**
  continúa desde donde quedó.
- El teléfono se calienta: tenlo cargando, y fuera de la funda si puedes.

Cuando dice que el código del juego está listo, hay dos archivos nuevos en tu carpeta, por ejemplo
`libmhxx_xx_jpn_v140.so` y `libmhxx_xx_jpn_v140.id` para XX 1.4, y **Jugar** abre el juego. **Estos archivos se hacen con
tu juego: guárdalos para ti y no los compartas.**

Quien desarrolla puede crear la misma librería en una PC con el código de este repositorio: mira [Armar la app](#armar-la-app).

**Carpeta visible** (en la pantalla de creación): `Documents/MHXX`, o una carpeta que elijas, guarda las descargas del creador
(`tools`: Python y Zig no se vuelven a bajar después de **Borrar las herramientas**, de reinstalar, o en otro teléfono
con una copia de la carpeta), copias de los registros (`logs`) y las copias de tu partida (`backups`), en una carpeta
que abre cualquier administrador de archivos (Android/data no se puede abrir en la mayoría de los teléfonos). Necesita
acceso a todos los archivos (Android 11 o más nuevo) o el permiso de almacenamiento (Android 10 o más viejo); sin él todo
queda en la carpeta de la app, como antes. El **Límite de calor** también está en esta pantalla.

**Copias de tu partida:** en el primer arranque después de instalar o actualizar, y una vez por día mientras tu partida
está en la carpeta propia de la app (desinstalar la borra), la app la copia a `backups` de la carpeta visible (sin
acceso a ella, a `save_backups` de la app). Se guardan las últimas 5 de cada tipo.

## Actualizar a una versión nueva

Desde la 1.2 la app oficial se actualiza sola: cuando sale una versión nueva, la muestra al arrancar con su tamaño y **Ver
cambios**, y **Actualizar** la descarga de Releases de esta página, la comprueba y la instala (engranaje, **Sistema**,
**Buscar ahora** mira en el momento). Android te pide confirmar la instalación, y la primera vez que permitas a la app
instalar apps ("Permitir de esta fuente", o "Confiar en esta fuente" en algunos teléfonos). Si Play Protect pregunta por
la app, toca **Más detalles** y después **Instalar sin analizar** (o **Instalar de todos modos**, según el teléfono), o
**Analizar app** si lo prefieres; si frenó la instalación, **Reintentar** en la pantalla de la app vuelve a preguntar sin
descargar nada. Antes de instalar se guarda una copia de tu partida en la carpeta de copias. A mano:

Descarga el APK nuevo desde [Releases](../../releases/latest) y ábrelo: se instala encima de la app que tienes. Tus
partidas, ajustes, diseño y carpeta del juego quedan. Si después la app dice que la librería es de otra versión, créala
de nuevo (engranaje, **Sistema**, **Código del juego**, **Crear el código del juego**). Las notas de cada versión dicen si
la librería sigue sirviendo.

## Opciones

Toca el engranaje en la pantalla para abrir las opciones. Una pulsación larga abre el editor del diseño. Las opciones
tienen seis secciones, en la columna de la izquierda: **Controles**, **Gráficos y audio**, **Juego**, **Multijugador**,
**Mods y trucos** y **Sistema**, con **Créditos y licencias** debajo. Una fila con flecha abre una página con el resto
(**Pantalla y HUD**, **Comodidades**, **Tu partida**...). El **?** a la derecha de una fila dice qué hace. Cambia lo que
quieras y toca **Guardar**. Algunas opciones avisan que necesitan reiniciar, y **Guardar y reiniciar** lo hace por ti.
Solo aparece lo que tiene tu versión.

- **Resolución 3D:** 100% es la de tu teléfono. Más baja es más liviana para el teléfono.
- **Límite de FPS:** de 15 a 240. 30 es el de la consola, calienta menos el teléfono y ahorra batería.
- **Modo gama baja:** **No**, **Sí**, **Tostadora** o **Ladrillo**. Apaga los filtros de pantalla, el resplandor también.
  Después igual puedes cambiar cada una de sus opciones.
- **Mipmaps** (activado como viene): las texturas lejanas se dibujan con las copias más pequeñas que el juego trae de
  ellas, como las dibuja la consola, así el suelo, las paredes y el pasto lejanos no titilan al mover la cámara. Apagado:
  cada textura a su tamaño completo, como antes.
- **Modo de pantalla única**, **Tamaño del HUD**, **Contorno del texto**, las **Ayudas de caza** y el contador de FPS están
  en **Gráficos y audio**, **Pantalla y HUD**. Las comodidades y **Terminar la espera (mantener)** están en **Juego**.

## Importar tu partida

1. Copia tu partida al aparato, por ejemplo en `Download`: desde Azahar o Citra, la carpeta que abre **Open Save Data
   Location** (clic derecho en el juego), o la carpeta de usuario entera del emulador, la que tiene `sdmc` adentro; o una
   copia de Checkpoint o JKSM.
2. En la app: engranaje, **Sistema**, **Tu partida**, **Importar partida**, **Elegir carpeta**, y elígela.

La partida que reemplaza queda en `save_backups`. **Exportar partida** escribe la tuya con la forma de los emuladores.

XX 1.4 en inglés, XX 1.4 en español y XX 1.0 leen la misma partida. Una partida de Generations es de otro juego: no puede
ir a XX ni al port del MHGU.

**Partida del port del GU** trae a tus cazadores del port del MHGU (su **Exportar partida**) a XX. **Partida para el port
del GU** hace una copia de tu partida de XX que acepta el **Importar partida** del port del MHGU. Tu partida de XX no
cambia. Lo que tiene uno solo de los dos juegos (las misiones de evento descargadas, por ejemplo) queda afuera.

**Carpeta de partidas** (engranaje, **Sistema**, **Tu partida**) guarda tu partida en una carpeta que elijas, donde una
app de sincronización puede mantenerla igual a una de la nube. Juega en un aparato a la vez, y guarda antes de cambiar.

## Mods y trucos

Engranaje, **Mods y trucos**. Los mods van en la carpeta `mods` de tu carpeta del juego (cada uno con una carpeta
`romfs`, una `exefs` o las dos, o con la forma de los emuladores, con la carpeta del título del juego), en el orden de
carga que elijas. Los mods que cambian los mismos archivos se muestran. Un mod con carpeta `exefs` cambia el código del
juego, así que tu librería de código tiene que crearse con él. Los trucos van en el formato de Azahar (**Agregar
trucos**), para tu versión. Los packs de texturas HD hechos para Azahar van en la carpeta `textures` de tu carpeta del
juego.

## Jugar con otros

El juego local del juego (su Hub: en XX desde **Conectar** en una aldea, en Generations desde el **Hub** del Mapa del
mundo) va por internet a través de un hub o de una sala de red. Todos necesitan el mismo juego y la misma versión: XX 1.4
en inglés con XX 1.4 en inglés, XX 1.4 en español con XX 1.4 en español, XX 1.0 con XX 1.0, Generations con Generations.

1. Engranaje, **Multijugador**: elige un **Apodo**.
2. **Hubs** (sin dirección que escribir ni puerto que abrir): un jugador toca **Crear un hub**, los demás **Entrar a un
   hub** y lo tocan. Un servidor de hubs los lista y lleva a los jugadores, y todos usan el mismo. La app trae
   `meoli.viewdns.net`, un servidor de la comunidad que mantiene Klark231 (no este proyecto); **Entrar a un hub**,
   **Servidor de hubs** elige otro (**Otro...**: un nombre o IP, y `:puerto` si no es 39510) o ninguno. El servidor de la
   comunidad del MHGU solo lista los hubs del MHGU. Teléfonos y PC juegan en los mismos hubs.
3. **Salas** (también las de Azahar): un jugador toca **Crear una sala**. En la misma Wi-Fi los demás la encuentran con
   **Buscar en esta Wi-Fi**. Por internet, ese jugador abre el puerto de la sala en su router, y los demás escriben su
   dirección en **Dirección de la sala** y tocan **Entrar a la sala**.
4. En el juego: en XX, **Conectar** de una aldea en la pantalla táctil; en Generations, el **Hub** del Mapa del mundo y
   después **Multiplayer**. En el juego local, un jugador elige **Create Hub** y los demás **Search Hubs** y ese hub. El
   parche en español los llama **Conectar**, **Crear** y **Buscar sala de reun.**
5. Misiones: el anfitrión toma una en el mostrador (la chica de la Academia). Los demás se unen en el **tablón de
   misiones**, unos pasos a su izquierda, siguen hasta la Puerta de partida, más a la izquierda pasando la caja de
   objetos, y eligen **Ready to Depart** ahí. El anfitrión sale en la puerta (**Depart on Quest**) y todos llegan juntos.
   El fin de la misión y sus recompensas les llegan a todos.

El chat de la sala está en la misma página, y sus mensajes aparecen sobre el juego unos segundos. El chat del propio
juego también anda. **Esperar al jugador que se traba** mantiene juntos los juegos de los demás cuando un teléfono se
traba un momento. La primera vez que juegas en línea un aviso dice a qué servidor se conecta la app: como cualquier
servidor de internet, ve tu dirección IP.

### Opciones en línea

Como en el port del MHGU:

- **Vida de los monstruos** (engranaje, **Juego**): la vida de los monstruos grandes en las misiones del hub, según la
  cantidad de cazadores, de 1 a 4. Al unirte a un hub se usan los valores del anfitrión.
- **Sincronizar monstruos pequeños** (engranaje, **Multijugador**, **En el hub**, activado por defecto): los monstruos
  pequeños son los mismos para todos los jugadores. Es experimental: pueden dejar de atacar.
- **Misiones de aldea en el hub** (engranaje, **Multijugador**, **En el hub**, activado por defecto): en el mostrador de
  misiones del hub, **L** o **R** al elegir una misión muestra las misiones de aldea que tu partida tiene desbloqueadas,
  para jugarlas con otros. La vida de sus monstruos tiene su propia fila en **Vida de los monstruos** (x2,00 como viene).

Jugado durante el desarrollo: una misión entera de a dos en cada versión, del hub a las recompensas y de vuelta, en dos
teléfonos y en un teléfono con una PC; dos PC en un hub; la vida de los monstruos según los cazadores, los monstruos
pequeños sincronizados y las misiones de aldea en el hub (publicada, unirse en el tablón, jugada y de vuelta al hub), en
dos teléfonos y en dos PC.

### Jugar con el port del MHGU

Los jugadores de la XX 1.4 (en inglés o en español) pueden jugar con los del
[port del MHGU](https://github.com/khorne-hub/gu-native) (Monster Hunter Generations Ultimate 1.4.0, su versión 1.0.2.6 o
más nueva, teléfonos y PC) en los mismos hubs:

1. Engranaje, **Multijugador**, **Jugar con jugadores de MHGU** activado, y vuelve a iniciar el juego. Los jugadores de
   MHGU activan **Jugar con jugadores de MHXX** en su **Multijugador** y también vuelven a iniciar. Viene apagado.
2. En la misma Wi-Fi los hubs se encuentran sin servidor de hubs. Por internet todos necesitan el mismo servidor de hubs,
   y tiene que alojar hubs de juego cruzado: el que trae la app, `meoli.viewdns.net`, los aloja, y la app del MHGU
   también lo usa para el juego cruzado mientras su **Servidor de hubs** quede como viene. Con un servidor que no los
   aloja (el servidor de la comunidad del MHGU, por ejemplo), una nota bajo **Jugar con jugadores de MHGU** lo dice:
   elige uno que sí (**Otro...**, el mismo en los dos juegos). Con **Servidor de hubs** en **Ninguno: sin servidor de
   hubs**, los hubs quedan en la misma Wi-Fi.
3. En el juego, como en el paso 4 de arriba: uno elige **Crear** y los demás **Buscar sala de reun.** (en inglés,
   **Create Hub** y **Search Hubs**) y ese hub. El anfitrión puede estar en cualquiera de los dos juegos.
4. Misiones como en el paso 5 de arriba: el anfitrión publica una, los demás se unen en el tablón de misiones y eligen
   **Ready to Depart**, y el anfitrión sale.

Mientras está activado, esos hubs van por el enlace de juego cruzado: quienes lo tienen apagado (y las salas) no los ven,
ni tú los suyos; apágalo para volver a jugar con ellos. **Vida de los monstruos**, **Sincronizar monstruos pequeños** y
**Misiones de aldea en el hub** quedan apagados (en gris en el menú), porque el juego de los jugadores de MHGU no los
tiene en esos hubs. La XX 1.0 y Generations no juegan con MHGU.

Jugado durante el desarrollo: MHGU y MHXX juntos en PC, por un servidor de hubs y en la misma red sin servidor (hubs,
misiones enteras con tallado y recompensas, grupos de 3 y 4, jugadores que se van o cuyo juego se traba), y en teléfonos
(un teléfono con MHGU en el hub de MHXX de una PC, por servidor y por la misma Wi-Fi; un teléfono con MHXX en el hub de
una PC).

- **Invitar desde el chat:** las opciones del chat (su engranaje) tienen **Invitar a esta sala**, y tus amigos entran
  con un toque (**Entrar a esta sala** sale solo en las líneas de este juego). La ventana del chat cambia de tamaño desde
  cualquiera de las dos esquinas de abajo, cada una del tamaño de un pulgar
- **Una pregunta por los mods antes de jugar en línea** (engranaje, **Multijugador**, **Avisar de los mods**, activado
  por defecto): una vez por sesión, antes de entrar o crear una sala o un hub, nombra los mods y trucos que tienes
  activos, porque los demás cazadores ven lo que cambian: **Apagar los trucos y seguir**, **Seguir con ellos** o
  **Cancelar**; con **Jugar con jugadores de MHGU** sale antes de consultar el servidor de hubs. Nunca te impide jugar en línea
- **Salas públicas y hubs** (1.2): todas las salas y hubs de este juego, no solo 40, con **Buscar** (parte del nombre
  de una sala o de su anfitrión), **Mostrar** (con lugar libre, sin contraseña) y páginas de 10 (**<** y **>**, o
  izquierda y derecha en un mando). Las salas públicas vienen de un lobby de la comunidad, `http://88.198.47.46:5000`,
  que mantienen jugadores (no este proyecto): solo aparecen las de este juego, de la versión que juegas
- **Chat con jugadores del MHGU** (1.2): en un hub cruzado, con **Chat de la sala** activado, la pestaña **Sala** habla
  con todos los del hub, también los del MHGU (su pestaña **Hub**). El anfitrión pasa las líneas: con un anfitrión en
  la 1.1 o anterior no llegan

## Si algo falla

| Problema | Qué hacer |
|---|---|
| La app dice que la carpeta no tiene el juego, o que tiene otro | La carpeta necesita XX de Japón con su actualización 1.4, o Generations de EE. UU., descifrado |
| XX abre en japonés | La carpeta no tiene una actualización 1.4 con traducción: pon la actualización con tu traducción al lado del juego |
| "No se instaló la app" | Hay una copia firmada con otra clave: exporta tu partida, desinstala esa copia, instala el APK oficial e importa la partida |
| La librería es de otra versión | Créala de nuevo: engranaje, **Sistema**, **Código del juego**, **Crear el código del juego** |
| El juego se cierra al empezar después de cambiar los mods | Un mod con carpeta `exefs` necesita la librería de código creada con él. En la pantalla de error, **Volver a los mods del último inicio** deja los mods como estaban |
| El juego se cierra con un error | La pantalla de error tiene **Compartir registro**: adjunta el registro a un [issue](../../issues) con el modelo de tu teléfono, o pregunta en el [Discord](https://discord.gg/sk5xEjEMwF). No adjuntes archivos del juego |
| Anda lento o el teléfono se calienta | Un **Límite de FPS** o una **Resolución 3D** más bajos, el **Modo gama baja**, o los filtros, los efectos y el pasto apagados |

## PC (Windows)

La misma carpeta del juego se juega en una PC con Windows: `MHXX.exe` corre las mismas versiones de forma nativa, con el
mismo runtime, opciones y funciones que la app, y lo que suma una PC: teclado y ratón, una ventana de cualquier tamaño,
muchos FPS y Discord.

La descarga, `MHXX-PC-<versión>.zip`, trae solo el programa. El código del juego de tu versión (`mhxx_<versión>.dll` y
`mhxx_<versión>.id`) se crea una vez con tu propia copia, en el mismo programa
([Paso 3 en PC](#paso-3-en-pc-crear-el-código-del-juego)). No hace falta nada más: ni Python ni un compilador propios.

### Qué hace en PC

Todo lo que tiene la app (arriba), con lo propio de la PC:

- **Teclado y ratón:** WASD mueve, el ratón gira la cámara, el clic izquierdo es X y F es A. Cada tecla se puede cambiar,
  hasta tres por botón, botones del ratón incluidos. **F2** muestra tus controles sobre el juego. Mira
  [Controles en PC](#controles-en-pc)
- **Las Artes de Caza en Z, X y C,** cada botón muestra cuándo está cargada. La patada está en **T** (ZR) y la cámara de
  objetivo en **Tab** (ZL). Un toque de **Alt** (o un clic de la palanca derecha) fija al monstruo
- **La barra de objetos** en la rueda del ratón, y los atajos de objetos de la pantalla táctil en **1** a **4**
- **Después de una misión:** mantén **Tab** y **T** (ZL y ZR) para terminar la espera
- **Escribe con tu teclado:** el nombre de tu cazador y los otros textos del juego abren el panel de teclado del
  programa. Escribe el texto, y Enter confirma
- **La pantalla táctil al lado del juego** (la opción de la PC por defecto), debajo, en una esquina o en una ventana
  propia, con el ratón como tu dedo; o el modo de pantalla única, como en la app. **M** muestra la pantalla táctil para
  lo que todavía necesita un dedo
- **Cualquier ventana:** pantalla completa sin bordes a la resolución de tu pantalla por defecto, una ventana de cualquier
  tamaño, o pantalla completa exclusiva. **F11** o **Alt+Enter** cambia. La imagen toma la forma de la ventana al instante
- **FPS:** límites hasta 240, o **Sin límite**, con **VSync** activado o no. El juego mantiene su velocidad normal con
  cualquier cantidad de FPS. **Mostrar FPS y datos de la PC** muestra los FPS, y con **Completo** el uso de la GPU y de la
  CPU
- **Las opciones de imagen de la app,** con un **Filtro de escalado** para la imagen escalada (Suave, Píxeles nítidos,
  Vecino más cercano o FSR 1), **Salida HDR** en una pantalla con el HDR de Windows activado, y **GPU** en una PC con dos
  placas de video
- **Un mando:** conéctalo y juega. START y SELECT juntos abren las opciones. Los menús pueden mostrar los botones de tu
  mando (**Íconos de los botones**)
- **Discord:** con la app de Discord abierta en la misma PC, tu perfil muestra qué estás haciendo: los menús, el pueblo
  (el Centro de cazadores, Bherna, Kokoto, Pokke, Yukumo) o el mapa de la misión. **F1**, **Multijugador**, **Discord** lo
  apaga
- **Partidas, mods, trucos, misiones de evento, hubs y chat** como en la app, desde el mismo menú **F1**, y también
  **Partida del port del GU** y **Partida para el port del GU**. Una PC y un teléfono juegan juntos en un hub
- Si el juego se cierra por un error, una ventana dice qué pasó y abre la carpeta del registro. El juego se detiene
  mientras su ventana está minimizada (**F1**, **Sistema**, **Pausar en segundo plano**)
- **Las opciones de la 1.1 también en PC:** SGSR 1 en el **Filtro de escalado**, la resolución 3D hasta 200 % (bajo tu
  responsabilidad: más GPU, una PC más caliente), la **Viñeta**, el **Tamaño del contador de FPS**, **Árbol de armas:
  mostrar lo que sigue**, la pregunta por los mods, **Invitar a esta sala**, y los juegos de imágenes de botones por
  nombre (varios archivos de una vez). El límite de calor, las copias de la partida y la carpeta visible son de Android
- **La 1.2 también en PC:** la **Rueda de objetos** (G y el ratón), **Importar de otro juego** para los perfiles de
  controles, **Usar khorne-ports (sincronizar)** en **Carpeta de partidas** (Mi unidad de Google Drive para PC,
  OneDrive, Dropbox o una carpeta que elijas), la búsqueda y las páginas de las salas públicas y los hubs, y la
  actualización desde el juego (**F1**, **Sistema**, **Buscar ahora**): mira [la actualización en PC](#actualizar-o-desinstalar-la-versión-de-pc)

### Qué necesitas en PC

- **Windows 10 u 11,** de 64 bits.
- **Una placa de video con Vulkan,** con su driver al día.
- **8 GB de RAM** recomendados.
- **Espacio libre:** unos 2 GB más que tu juego mientras se crea el código del juego (quedan unos 300 MB, las
  herramientas, que se pueden borrar después), unos 270 MB por el código del juego de cada versión, y unos 200 MB para el
  programa y sus cachés.
- **Conexión a internet** la primera vez que se crea el código del juego: sus herramientas pesan unos 90 MB.
- **Tu propia copia del juego, descifrada,** los mismos archivos que para la app: XX de Japón (`.3ds` o `.cci`) con su
  actualización 1.4 con tu traducción (`.cia`) al lado, o Generations de EE. UU. (`.3ds` o `.cci`).

### Instalación en PC

Esto se hace una vez por cada versión.

#### Paso 1 en PC: pon tu juego en una carpeta

Tu juego en una carpeta propia, por ejemplo `C:\MHXX`, con la actualización 1.4 del XX al lado. Un juego por carpeta:
Generations va en otra carpeta. Si también juegas MH4U o MH3U en esta PC, sus carpetas y programas quedan aparte: cada
programa crea y lee su propio código del juego.

#### Paso 2 en PC: instálalo

No hay instalador: el programa es una carpeta.

1. Descomprime todo `MHXX-PC-<versión>.zip` en una carpeta tuya, como `C:\Juegos` (desde dentro del zip `MHXX.exe` no
   arranca). No en Archivos de programa: el programa guarda sus ajustes, cachés, registro y las herramientas que crean el
   código del juego en su propia carpeta, y Windows no lo deja escribir ahí.
2. Abre `MHXX.exe`. Windows puede decir que no conoce el programa, porque no está firmado: **Más información**,
   **Ejecutar de todas formas**.
3. La primera vez, una pantalla pide tu carpeta del juego: **Elegir carpeta**, y elígela. El programa la revisa, dice qué
   versión encontró, y dice exactamente qué falta si algo está mal. Recuerda la carpeta.

#### Paso 3 en PC: crear el código del juego

El programa no trae código del juego, así que crea el tuyo con tu propia copia, una vez por versión, en tu PC. No se
envía nada a ningún lado.

Cuando tu carpeta tiene el juego pero no el código del juego de su versión, la pantalla dice que falta
`mhxx_<versión>.dll`: toca **Crear el código del juego en esta PC** y después **Crear**.

- La primera vez descarga sus herramientas, unos 90 MB: Python de python.org y Zig, un compilador de C, de PyPI, o de
  ziglang.org cuando PyPI no responde. Los dos son software libre, se comprueban con su SHA-256 antes de usarlos, y nunca
  se descarga nada del juego.
- Necesita unos 2 GB libres en el disco donde está `MHXX.exe` mientras trabaja. Al terminar quedan solo las herramientas
  (unos 300 MB, en la carpeta `builder` junto a `MHXX.exe`), y **Borrar las herramientas** también las quita.
- Tarda de unos 15 a 60 minutos, según la PC. Usa todos los núcleos del procesador menos uno, con prioridad baja, así
  puedes usar la PC mientras tanto.
- **Cancelar** lo detiene, igual que cerrar la ventana o reiniciar la PC: lo que hizo se guarda, y **Seguir** continúa
  desde ahí. **Empezar de cero** olvida un armado a medias y empieza desde el principio.

Cuando dice que el código del juego está listo, tu carpeta tiene dos archivos nuevos, por ejemplo `mhxx_xx_jpn_v140.dll`
y `mhxx_xx_jpn_v140.id` para XX 1.4, y **Jugar** abre el juego. **Estos archivos se hacen con tu juego: guárdalos para ti
y no los compartas.**

El zip trae una carpeta con los archivos del programa y nada del juego: `MHXX.exe` y `SDL3.dll`; `zigcc.exe` y
`builder_tools.zip`, lo que usa el creador; `code_library_id.txt`, el id del código del juego que necesita esta versión
del programa para cada versión del juego (el `.id` de tu carpeta tiene que decir lo mismo); `licenses`; y `README.txt`,
una guía corta.

### Controles en PC

- **Teclado y ratón** (las mismas teclas que el MHGU para PC): WASD mueve, Ctrl izquierdo camina, I, J, K, L giran la
  cámara. Clic izquierdo o R es X; F o el clic derecho es A (el clic derecho solo con el arma afuera, en un menú o una
  charla); Espacio es B; E o el botón del medio es Y (enfundar, usar un objeto); Q es L, Shift izquierdo es R (correr,
  cubrirse, apuntar); Tab y T son ZL y ZR (la cámara de objetivo y la patada); Enter es START, Retroceso SELECT, y las
  flechas son la cruceta. Z, X y C son las Artes de Caza. M (o Ctrl derecho) muestra u oculta la pantalla táctil. Un
  toque de Alt fija al monstruo (Alt+Tab no). La rueda del ratón pasa la barra de objetos. Haz clic en la ventana para
  girar la cámara con el ratón; Esc suelta el ratón.
- **Las teclas propias del programa:** **F1** las opciones, **F2** la lista de los controles, **F11** o **Alt+Enter**
  pantalla completa o ventana, **1** a **4** los atajos de objetos de la pantalla táctil en una misión, **G** los gestos
  en el pueblo. En los menús y las charlas del juego, **W A S D** son la cruceta.
- **Cada tecla se puede cambiar,** hasta tres por botón, botones del ratón incluidos: **F1**, **Controles**, **Teclado y
  ratón**, **Asignación de teclas**. Ahí también se invierten los ejes del ratón.
- **La pantalla táctil:** un clic sobre ella es un toque.
- **El menú de opciones (F1)** funciona con el ratón, el teclado (las flechas, Enter, Esc, Tab y Re Pág/Av Pág cambian de
  sección, Ctrl+S guarda) o un mando.
- **Mando:** conéctalo y juega. START y SELECT juntos abren las opciones. Si el juego no lee bien el tuyo: **Controles**,
  **Mando**, **Mapear un mando**.

### Partidas en PC

Tus partidas están en `%APPDATA%\MHXX` (escríbelo en la barra de direcciones del Explorador de archivos): las de XX y las
de Generations juntas, aparte de las del MH4U para PC y el MH3U para PC, así una versión nueva descomprimida en otro lado
las encuentra. **F1**, **Sistema**, **Tu partida**: **Importar partida**, **Exportar partida**, **Carpeta de partidas**,
**Partida del port del GU** y **Partida para el port del GU** (nada se sobrescribe sin preguntar: la partida que no sigue
queda en `%APPDATA%\MHXX\save_backups`).

### Dónde se guarda cada cosa en PC

| Qué | Dónde |
|---|---|
| Los ajustes, la carpeta elegida, el registro | Junto a `MHXX.exe`: `mh4u-app.ini`, `game_folder.txt`, `log.txt` (las sesiones anteriores: `log_prev.txt`, `log_prev2.txt`) |
| Los archivos chicos del juego, los ajustes del juego, trucos, mods | Junto a `MHXX.exe`: `game`, `user` (`mh4u.ini`, `cheats`, `load/mods`) |
| La caché de shaders | `%LOCALAPPDATA%\MHXX\cache` |
| Las herramientas que crean el código del juego, y su registro | Junto a `MHXX.exe`: `builder`, `builder_log.txt` |
| Tus partidas | `%APPDATA%\MHXX` (o la carpeta que elegiste en **Carpeta de partidas**) |
| Copias de las partidas que reemplazó un cambio | `%APPDATA%\MHXX\save_backups` |
| Tu juego, el código del juego, mods y packs HD | Tu carpeta del juego: `mhxx_<versión>.dll` y `.id`, `mods`, `textures` |

### Actualizar o desinstalar la versión de PC

Desde la 1.2 la versión de PC también se actualiza sola: la tarjeta de la versión nueva al arrancar, o **F1**, **Sistema**,
**Buscar ahora**. **Actualizar** descarga su zip de Releases de esta página y comprueba su SHA-256; después el juego se
cierra, `MHXX-updater.exe` pone los archivos nuevos (nunca tus partidas, ajustes, mods ni el código del juego; si algo
falla, deja todo como estaba) y el juego se vuelve a abrir. A mano:

**Actualizar:** descomprime la versión nueva en una carpeta nueva y abre su `MHXX.exe`. Tus partidas están en
`%APPDATA%\MHXX` y se encuentran solas. Si dice que el código del juego es de otra versión, toca **Crear el código del
juego en esta PC**.

**Desinstalar:** borra la carpeta del programa, la que tiene `MHXX.exe`. Tus partidas quedan en `%APPDATA%\MHXX`, y la
caché de shaders en `%LOCALAPPDATA%\MHXX`: bórralas también solo si quieres que no estén (guarda antes una copia de las
partidas). No se instala nada más.

### Si algo falla en PC

| Problema | Qué hacer |
|---|---|
| "No se encontró SDL3.dll" | Descomprime primero el zip entero en una carpeta: `MHXX.exe` no arranca desde dentro del zip |
| La carpeta tiene otro juego | Este programa corre XX de Japón (con su actualización 1.4) y Generations de EE. UU., un juego por carpeta |
| La librería de código del juego no está en la carpeta | La descarga no la trae: toca **Crear el código del juego en esta PC** en esa pantalla |
| La librería de código es de otra versión | Se hizo para otra versión del programa: toca **Crear el código del juego en esta PC**, y se hace de nuevo |
| Se cierra al empezar, o la ventana queda negra | Actualiza el driver de tu placa de video |
| El ratón no gira la cámara | Haz clic en la ventana primero. Esc suelta el ratón |
| Nadie puede entrar al hub que creas | El Firewall de Windows pregunta la primera vez si MHXX puede usar la red: permítelo |

Si el juego se cierra por un error, una ventana lo dice. **Abrir la carpeta del registro** abre la carpeta con `log.txt`.
Adjúntalo a un [issue](../../issues) con el procesador y la placa de video de tu PC, o pregunta en el
[Discord](https://discord.gg/sk5xEjEMwF). No adjuntes archivos del juego.

## Armar la app

Para quien desarrolla; los jugadores solo necesitan el APK o el zip de PC de Releases. En Windows (Git Bash), Linux o
macOS, con el SDK de Android (plataforma 35) y el NDK 27.0.12077973, CMake 3.25 o más nuevo, Ninja, Python 3.10 o más
nuevo y un JDK 17:

```
sh scripts/build_sdl3.sh    # SDL 3.4.18 desde su release, una vez
sh scripts/build_apk.sh     # libmain.so, las librerías de los hooks, los lanzadores y las herramientas del creador del teléfono, y Gradle
```

`scripts/android_env.sh` dice dónde se busca cada herramienta. Firma con tu propia clave en `android/keystore.properties` y
`android/mhxx.keystore`; sin ellas sale un APK de depuración. `app_native/` es la app (SDL3 y Dear ImGui), `android/` su
lado de Android, `app_native/pc/` el de la PC, y `mhxn/` el runtime y el recompilador (mira [mhxn/README.md](mhxn/README.md)).

La versión de PC, en Git Bash en Windows, con [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) 20241217 para
x86_64 con la UCRT, CMake 3.25 o más nuevo, Ninja y Python 3.10 o más nuevo:

```
LLVM_MINGW=C:/llvm-mingw-20241217-ucrt-x86_64 bash scripts/build_pc.sh            # build/pc/MHXX, como lo descomprime un jugador
LLVM_MINGW=C:/llvm-mingw-20241217-ucrt-x86_64 PACK=1 bash scripts/build_pc.sh     # y el zip de la release con su .sha256
```

La primera vez arma SDL 3.4.18 para Windows desde su release.

La librería del código del juego para la app también se puede crear en una computadora, con tu propia copia (Python 3.10
o más nuevo; en Windows `--fetch-compiler` descarga llvm-mingw, en los demás se usa clang o el compilador de C de Zig).
Para XX 1.4, dale la actualización y el juego:

```
python mhxn/tools/build_game.py --dump <tu actualización 1.4 .cia> --romfs <tu XX .3ds> --native --android --fetch-compiler --out build/game
```

Para Generations, solo `--dump <tu Generations .cci>`. Escribe `libmh4u_code_native.so` y su `.id` en
`build/game/recomp/android/`. Copia los dos a tu carpeta del juego en el teléfono con el nombre propio de la versión, por
ejemplo `libmhxx_xx_jpn_v140.so` y `libmhxx_xx_jpn_v140.id`. Los nombres: `xx_jpn_v140` (XX 1.4 en inglés),
`xx_jpn_v140_es` (XX 1.4 en español), `xx_jpn_v100` (XX 1.0) y `gen_usa_v100` (Generations). Para el parche en español
agrega `--game-version xx_jpn_v140_es`.

## Aviso legal

Este proyecto no está afiliado, respaldado ni patrocinado por la Gran C ni la Gran N. Monster Hunter es una marca de la
Gran C.

Este repositorio y sus versiones no contienen código del juego, datos del juego, ROMs, parches ni keys. Úsalo solo con una
copia del juego que te pertenezca. Los pedidos de archivos del juego, parches, keys o librerías de código ya hechas
(`libmhxx_*.so`, `mhxx_*.dll`) se cierran.

Titulares de derechos: abran un issue para ponerse en contacto.

## Créditos

- El recompilador del juego y el runtime nativo vienen de [MH4UltimateDC](https://github.com/CompaLarios18/MH4UltimateDC),
  de CompaLarios18 y sus colaboradores.
- Partes del runtime derivan de [Azahar](https://github.com/azahar-emu/azahar) y Citra.
- MHXX + Generations para Android y PC está hecho a partir de [MH3U para Android y PC](https://github.com/khorne-hub/3u-native),
  [MH4U para Android y PC](https://github.com/khorne-hub/4u-native) y
  [MHGU para Android y PC](https://github.com/khorne-hub/gu-native), del mismo autor.
- Aportaron al desarrollo:
  - tabarong
  - Klark231
- Traducción comunitaria al inglés del XX: dasding, Crosshex.
- Servidor de hubs predeterminado: meoli.viewdns.net, de Klark231.
- Incluye la disposición de pantalla única de Heavenfall, de popzol y BlitzWOLF (GPL-3.0).
- El creador de la app, que crea el código del juego en el teléfono, la primera vez descarga Python
  ([python.org](https://www.python.org), licencia PSF) y [Zig](https://ziglang.org) (MIT; con LLVM, Apache 2.0 con
  excepciones de LLVM); sus licencias también están en **Licencias** de la app.
- Las librerías que usa este proyecto, con sus licencias, están en [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). Sus
  licencias también están en la app: engranaje, **Créditos y licencias**, **Licencias**.

## Descargas oficiales

MHXX + Generations para Android y PC es gratis. Las únicas descargas oficiales son los enlaces que da khorne-hub,
empezando por las [Releases](https://github.com/khorne-hub/xx-native/releases) de este repositorio. Si lo conseguiste en
otro lado, pagaste por él o tu copia trae publicidad, no es la oficial. En la app, el botón de GitHub arriba en el menú de
opciones, junto a **Guardar**, abre esta página en tu navegador, y el botón de Discord a su lado el
[Discord](https://discord.gg/sk5xEjEMwF) de la comunidad.

Todos los APK oficiales están firmados con la misma clave, la propia del MHXX. La huella SHA-256 de su certificado es:

```
DC:B9:07:AD:8E:52:21:1A:86:96:61:37:13:E4:08:AD:7E:9B:99:A2:48:1B:B8:42:4E:9E:6C:E7:36:E6:B3:6C
```

Para revisar un APK: `apksigner verify --print-certs MHXX-<versión>.apk` (build-tools del SDK de Android). Una copia
firmada con otra clave no se puede instalar encima de la app oficial, y la app lo avisa una vez al arrancar.

La versión de PC es el zip `MHXX-PC-<versión>.zip`, con su SHA-256 al lado en `MHXX-PC-<versión>.zip.sha256`. Para
revisar el tuyo, en un Símbolo del sistema: `certutil -hashfile MHXX-PC-<versión>.zip SHA256`, y compáralo con ese
archivo.

La app también te avisa cuando sale una versión nueva. Como mucho una vez al día le pregunta a GitHub por la última
versión de este repositorio (no se envía nada más, ni siquiera el modelo del teléfono), y en el próximo inicio te avisa.
Nunca descarga ni instala nada sin ti. Engranaje, **Sistema**, **Buscar actualizaciones** lo apaga. Desde la 1.2 la app
oficial, y solo ella (firmada con esta clave), se actualiza sola: el APK sale solo de Releases de este repositorio, y antes
de instalarlo comprueba su SHA-256 con el de la versión, su certificado (la huella de arriba), que sea esta misma app y que
sea más nueva. Una copia firmada con otra clave sigue con el aviso que abre la página de la versión. La versión de PC
oficial hace lo mismo con el SHA-256 de su zip, y `MHXX-updater.exe` pone los archivos nuevos.

## Licencia

MHXX + Generations para Android y PC es software libre bajo la [Licencia Pública General de GNU, versión 3](LICENSE) o (a
tu elección) cualquier versión posterior, como el runtime de MH4UltimateDC sobre el que se construye. Las partes de
terceros mantienen sus propias licencias.

El código de khorne-hub lleva [términos adicionales](ADDITIONAL-TERMS), que la sección 7 de la GPL permite. Quien comparta
la app, cambiada o no, tiene que:

- mantener los créditos del autor: los que la app muestra al abrirse, su página **Créditos y licencias**, y las secciones
  **Créditos** y **Licencia** de este archivo;
- marcar una versión cambiada como cambiada, y no presentarla como la oficial;
- dar, junto con la app, su licencia y su código fuente completo, como pide la GPL.
