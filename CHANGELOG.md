# Changelog

[Español más abajo](#español)

## 1.0.2.6

The first version of MHXX + Generations for Android and PC: Monster Hunter XX and Monster Hunter Generations, recompiled
the way the MH4U, MH3U and MHGU ports are, in one app, with what those ports have. Its number, 1.0.2.6, is the one the
MHGU, MH4U and MH3U ports' versions out the same day have: all our Monster Hunter ports share it. There was no earlier
version.

The release has the APK, `MHXX-1.0.2.6.apk`, and the PC version, `MHXX-PC-1.0.2.6.zip`, each with its SHA-256. Neither has
anything of the game: the app and the program build the game's code from your own copy, once for each version (on the
phone about an hour with 8 GB of memory, over two hours with 4 GB; on a PC 15 to 60 minutes).

### What you need

- Your own copy of Monster Hunter XX for Japan (title 0004000000197100), decrypted, as a `.3ds` or `.cci`, with its 1.4
  update (`.cia`, decrypted) with the community's English translation or the community's Spanish patch applied. Without
  the update, XX starts as 1.0, in Japanese.
- Or your own copy of Monster Hunter Generations for the USA (title 0004000000187000), decrypted, as a `.3ds` or `.cci`.
  It needs no update.
- Android 9 or newer, 64-bit, with Vulkan; or Windows 10 or 11, 64-bit, with a Vulkan graphics card.

### On Android

- **One app, four versions:** XX 1.4 in English, XX 1.4 in Spanish, XX 1.0 and Generations 1.0. The app knows the version
  from the game folder, and each one has its own game code.
- **The game's code built on the phone,** with no PC: **Cancel**, **Go on**, **Start over**.
- **The picture:** 60 fps and more (the limit goes from 15 to 240, the game at its own speed), your phone's own
  resolution, widescreen from 4:3 to 21:9 with the 2D parts unstretched, the field of view, the loading screens at full
  size, the HUD at the screen's edges, **Low-end mode** with **Toaster** and **Brick**, switches for the screen filters,
  the effects and the grass, frame generation, FSR 1, **Colour**, the PS1 filter, HD texture packs and your own GPU
  driver.
- **Mipmaps** (gear, **Graphics & Audio**; on as it comes): far textures are drawn from the smaller copies of them the game
  keeps, with the game's own filters and level of detail, as the console draws them: far ground, walls and grass no
  longer shimmer when the camera moves. Off: every texture at its full size, as before. It applies at once.
- **Low-end mode turns the bloom off too** (the glow round the brightest parts of the picture: XX's and Generations' is
  faint, and it costs 12 small passes a frame). You can turn it on again in **Graphics & Audio**, **Picture and sound**.
- **The scene drawn once a frame:** the console's stereoscopic 3D is off, as in MH4U and MH3U (the game drew the scene
  twice, once for each eye, even with no 3D to see), so XX and Generations run much faster on modest phones: on the moto
  g06 a quest went from 45 to 60 fps on the screen. And **Dither pattern** (gear, **Graphics & Audio**, **Picture and
  sound**) now works in XX and Generations.
- **Single-screen mode:** the touch screen's menus come over the main screen when the game opens one, never during play
  (the title menu, the saves, the quest counters, the shops, the Smithy, the boxes, the Hunter Arts and the styles, the
  Palico menus, Generations' Bistro, the yes / no questions), worked with the buttons, the menu pad or a slide.
- **The app in crimson and gold,** from XX's logo.
- **Touch controls** made for XX and Generations: the controls follow the game (the hunt, the menus, the talks, bows and
  bowguns), the **Hunter Arts** as buttons with their state (charging, ready, in use), the **Prowler's support moves** as
  buttons with the gauge's charge and the move's name, the kick on ZR and the target camera on ZL, the item bar without
  the D-pad and the game's item shortcuts on the main screen, the menu pad, the insect glaive (R+X, R+A, R+B) and the
  charge blade's phials, lock on, the camera by dragging, the right stick, a mouse or the gyroscope, the map as a piece
  of the HUD with its **Map** button, every part of the HUD moved, resized or hidden, **Move the HUD for touch**, 10
  profiles, the town's actions without the touch screen, and the phone's keyboard in the game's text boxes.
- **Controllers and keyboard:** a controller hides the touch controls, START+SELECT opens the settings, the right stick
  turns the camera, **Map a controller**; a keyboard and a mouse on the phone.
- **Hunting aids** (optional): the monsters' health bars with the game's names in your version's language, damage numbers
  with **By hit**'s colours, the monsters on the map, the bow and the bowguns aimed at the monster.
- **Comforts** (optional): gather everything or hold A, move to cancel the flex, B cancels the sharpening, faster eating
  and drinking, the supply box without the wait, skip scenes with A, the rewards with no time limit, **Send all to the
  box** (with your Palico's rewards), ZL+ZR ends the wait, and the Smithy's weapon tree with the game's icons.
- **Saves** from Azahar, Citra, Checkpoint and JKSM, export, a save folder of your own with `save_backups`; **Save from
  the GU port** and **Save for the GU port** move your hunter between XX and the MHGU port, both ways; **Import event
  quests (DLC)** from another save of your own; mods with their load order and conflicts; cheats in Azahar's format.
- **Generations' language:** English, Spanish, French, German or Italian.
- **Multiplayer:** hubs on the internet with no ports to open, rooms on your network and Azahar's, phones and PCs
  together, the chat, whole quests together in each version. Each version plays with its own: XX 1.4 in English, XX 1.4
  in Spanish, XX 1.0 and Generations never meet in one hub.
- **Hubs:** the default hub server is `meoli.viewdns.net`, a community server run by Klark231, which hosts XX's and
  Generations' hubs (and the crossplay ones); **Hub server** picks another or none. A server that doesn't host this
  game's hubs says so, instead of "did not answer".
- **The MHGU port's online options:** **Monster health** by the number of hunters in Hub quests (the host's values count),
  **Sync small monsters** (on, experimental), and **Village quests in Hub** (on): at the Hub's quest counter, L or R shows
  the Village quests your save has unlocked, to play them together, with their own row in **Monster health** (x2.00).
- **Play with MHGU players** (gear, **Multiplayer**; off as it comes): XX 1.4 meets the MHGU port (its 1.0.2.6 or newer) in
  the same hubs, phones and PCs, on the same Wi-Fi with no server or through a hub server that hosts crossplay hubs (the
  default one does). Whole quests together, the host on either game, groups of up to 4. While it is on, Monster health,
  Sync small monsters and Village quests in Hub are off. XX 1.0 and Generations don't play with MHGU.
- Screenshots, Verify game files, the error screen with Share log, the game waits while the settings are open and while
  the app is out of sight, a home screen shortcut, update notices.

### On PC (MHXX for PC)

- `MHXX.exe`, the MH4U and MH3U for PC program on these games: the same four versions, the game code built by the
  program itself from your game, keyboard and mouse (MHGU for PC's keys, the Hunter Arts on Z, X and C), any window, up
  to 240 fps or no limit, VSync, HDR, the touch screen beside the game or single-screen mode, F1 (the app's settings), F2
  (your controls), Discord with the place and the quest's map, controllers, and multiplayer with phones and with MHGU
  players.

### Not in this version yet

- amiibo figures.

---

## Español

## 1.0.2.6

La primera versión de MHXX + Generations para Android y PC: Monster Hunter XX y Monster Hunter Generations, recompilados
como los ports del MH4U, el MH3U y el MHGU, en una sola app, con lo que tienen esos ports. Su número, 1.0.2.6, es el de
las versiones de los ports del MHGU, el MH4U y el MH3U que salen el mismo día: todos nuestros ports de Monster Hunter lo
comparten. No hubo una versión anterior.

La release trae el APK, `MHXX-1.0.2.6.apk`, y la versión de PC, `MHXX-PC-1.0.2.6.zip`, cada uno con su SHA-256. Ninguno trae
nada del juego: la app y el programa crean el código del juego con tu propia copia, una vez por versión (en el teléfono
alrededor de una hora con 8 GB de memoria, más de dos horas con 4 GB; en una PC de 15 a 60 minutos).

### Qué necesitas

- Tu propia copia de Monster Hunter XX de Japón (título 0004000000197100), descifrada, como `.3ds` o `.cci`, con su
  actualización 1.4 (`.cia`, descifrada) con la traducción al inglés de la comunidad o el parche en español de la
  comunidad ya aplicados. Sin la actualización, XX abre como 1.0, en japonés.
- O tu propia copia de Monster Hunter Generations de EE. UU. (título 0004000000187000), descifrada, como `.3ds` o `.cci`.
  No necesita actualización.
- Android 9 o más nuevo, de 64 bits, con Vulkan; o Windows 10 u 11, de 64 bits, con una placa de video con Vulkan.

### En Android

- **Una app, cuatro versiones:** XX 1.4 en inglés, XX 1.4 en español, XX 1.0 y Generations 1.0. La app reconoce la versión
  por la carpeta del juego, y cada una tiene su propio código del juego.
- **El código del juego se crea en el teléfono,** sin PC: **Cancelar**, **Seguir**, **Empezar de cero**.
- **La imagen:** 60 FPS y más (el límite va de 15 a 240, el juego a su propia velocidad), la resolución de tu teléfono,
  pantalla ancha de 4:3 a 21:9 con el 2D sin estirar, el campo de visión, las pantallas de carga a tamaño completo, el HUD
  en los bordes, **Modo gama baja** con **Tostadora** y **Ladrillo**, interruptores para los filtros de pantalla, los
  efectos y el pasto, generación de cuadros, FSR 1, **Color**, el filtro PS1, packs de texturas HD y tu propio driver de
  GPU.
- **Mipmaps** (engranaje, **Gráficos y audio**; activado como viene): las texturas lejanas se dibujan con las copias más
  pequeñas que el juego trae de ellas, con los filtros y el nivel de detalle del propio juego, como las dibuja la
  consola: el suelo, las paredes y el pasto lejanos ya no titilan al mover la cámara. Apagado: cada textura a su tamaño
  completo, como antes. Se aplica al momento.
- **El Modo gama baja también apaga el resplandor** (el brillo alrededor de las partes más claras de la imagen: el de XX y
  Generations es suave, y cuesta 12 pasadas chicas por cuadro). Se puede volver a prender en **Gráficos y audio**,
  **Imagen y sonido**.
- **La escena se dibuja una vez por cuadro:** el 3D estereoscópico de la consola está apagado, como en el MH4U y el MH3U
  (el juego dibujaba la escena dos veces, una por ojo, aunque no hubiera 3D para ver), así que XX y Generations andan
  mucho más rápido en teléfonos modestos: en el moto g06 una misión pasó de 45 a 60 FPS en pantalla. Y el **Patrón de
  tramado** (engranaje, **Gráficos y audio**, **Imagen y sonido**) ahora funciona en XX y Generations.
- **Modo de pantalla única:** los menús de la pantalla táctil aparecen sobre la principal cuando el juego abre uno, nunca
  mientras juegas (el menú del título, las partidas, los mostradores de misiones, las tiendas, la herrería, las cajas,
  las Artes de Caza y los estilos, los menús del Felyne, el bistró de Generations, las preguntas de sí / no), y se manejan
  con los botones, el pad de menú o deslizando.
- **La app en carmesí y dorado,** del logo del XX.
- **Controles táctiles** hechos para XX y Generations: los controles siguen al juego (la cacería, los menús, las charlas,
  arcos y ballestas), las **Artes de Caza** como botones con su estado (cargando, lista, en uso), los **movimientos de
  apoyo del Felyne cazador** como botones con la carga del medidor y el nombre del movimiento, la patada en ZR y la cámara
  de objetivo en ZL, la barra de objetos sin la cruceta y los atajos de objetos del juego en la pantalla principal, el pad
  de menú, la glaive insecto (R+X, R+A, R+B) y los frascos del hacha cargada, fijar al monstruo, la cámara arrastrando,
  con la palanca derecha, un ratón o el giroscopio, el mapa como pieza del HUD con su botón **Mapa**, cada parte del HUD
  movida, de otro tamaño u oculta, **Acomodar el HUD para el táctil**, 10 perfiles, las acciones del pueblo sin la pantalla
  táctil, y el teclado del teléfono en las cajas de texto del juego.
- **Mandos y teclado:** un mando oculta los controles táctiles, START+SELECT abre las opciones, la palanca derecha gira la
  cámara, **Mapear un mando**; teclado y ratón en el teléfono.
- **Ayudas de caza** (opcionales): las barras de vida de los monstruos con los nombres del juego en el idioma de tu
  versión, números de daño con los colores de **Por golpe**, los monstruos en el mapa, el arco y las ballestas apuntados al
  monstruo.
- **Comodidades** (opcionales): recolectar todo o mantener A, moverse corta el flex, B corta el afilado, comer y beber más
  rápido, la caja de suministros sin espera, saltar escenas con A, las recompensas sin tiempo límite, **Enviar todo a la
  caja** (con las recompensas de tu Felyne), ZL+ZR termina la espera, y el árbol de armas de la herrería con los íconos del
  juego.
- **Partidas** desde Azahar, Citra, Checkpoint y JKSM, exportar, una carpeta de partidas propia con `save_backups`;
  **Partida del port del GU** y **Partida para el port del GU** pasan tu cazador entre XX y el port del MHGU, en los dos
  sentidos; **Importar misiones de evento (DLC)** desde otra partida tuya; mods con su orden de carga y sus choques; trucos
  en el formato de Azahar.
- **El idioma de Generations:** inglés, español, francés, alemán o italiano.
- **Multijugador:** hubs en internet sin abrir puertos, salas en tu red y las de Azahar, teléfonos y PC juntos, el chat,
  misiones enteras juntos en cada versión. Cada versión juega con la suya: XX 1.4 en inglés, XX 1.4 en español, XX 1.0 y
  Generations nunca se juntan en un hub.
- **Hubs:** el servidor de hubs predeterminado es `meoli.viewdns.net`, un servidor de la comunidad que mantiene Klark231,
  que aloja los hubs de XX y de Generations (y los de juego cruzado); **Servidor de hubs** elige otro o ninguno. Un
  servidor que no aloja los hubs de este juego lo dice, en vez de "no respondió".
- **Las opciones en línea del port del MHGU:** **Vida de los monstruos** según la cantidad de cazadores en las misiones
  del hub (cuentan los valores del anfitrión), **Sincronizar monstruos pequeños** (activado, experimental) y **Misiones
  de aldea en el hub** (activado): en el mostrador de misiones del hub, L o R muestra las misiones de aldea que tu
  partida tiene desbloqueadas, para jugarlas juntos, con su propia fila en **Vida de los monstruos** (x2,00).
- **Jugar con jugadores de MHGU** (engranaje, **Multijugador**; viene apagado): la XX 1.4 se junta con el port del MHGU
  (su 1.0.2.6 o más nueva) en los mismos hubs, teléfonos y PC, en la misma Wi-Fi sin servidor o por un servidor de hubs que
  aloje hubs de juego cruzado (el predeterminado los aloja). Misiones enteras juntos, el anfitrión en cualquiera de los
  dos juegos, grupos de hasta 4. Mientras está activado, Vida de los monstruos, Sincronizar monstruos pequeños y
  Misiones de aldea en el hub quedan apagados. La XX 1.0 y Generations no juegan con MHGU.
- Capturas, Verificar archivos del juego, la pantalla de error con Compartir registro, el juego espera mientras las
  opciones están abiertas y mientras la app no está a la vista, un acceso directo en la pantalla de inicio, avisos de
  versiones nuevas.

### En PC (MHXX para PC)

- `MHXX.exe`, el programa del MH4U y el MH3U para PC sobre estos juegos: las mismas cuatro versiones, el código del juego
  creado por el propio programa con tu juego, teclado y ratón (las teclas del MHGU para PC, las Artes de Caza en Z, X y
  C), cualquier ventana, hasta 240 FPS o sin límite, VSync, HDR, la pantalla táctil al lado del juego o el modo de
  pantalla única, F1 (las opciones de la app), F2 (tus controles), Discord con el lugar y el mapa de la misión, mandos, y
  multijugador con teléfonos y con jugadores de MHGU.

### Lo que todavía no está en esta versión

- Las figuras amiibo.
