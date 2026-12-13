# Changelog

[Español más abajo](#español)

## 1.2.1

Install over 1.2, or let the app do it: from 1.2 the official app and the official PC version update themselves
(gear, **System**, **Check now**). **No need to build the game code again:** the code library is the same as
1.0.2.6's to 1.2's, for each of the four versions. From 1.1 or older, install it by hand as always.

From the app: if Play Protect asks, tap **More details**, then **Install without scanning** (or **Install
anyway**, depending on the phone), or **Scan app** if you prefer; if it stopped the install, **Try again** on the
app's screen asks again without downloading anything.

### New

- **Item wheel:** choose where it opens and how big it is. In **Customize controls and HUD**, drag the ring's preview
  wherever you want it and resize it (50–120 %), or set **Wheel size** and its horizontal and vertical position in
  **Controls** › **Buttons on the screen** (handy with a controller or keyboard). **Reset** puts it back in the middle
  at 100 %. Its button still moves and resizes like any other control. Until you move it, the button now sits by the
  item bar, always whole on the screen.

### Fixed

- **Single-screen mode, the World Map:** with a destination tapped with the pointer, the screen blinked before the
  game's question: for a moment neither screen was shown, and the game's menu came in at another size. Now the touch
  screen comes over the main one at once, whole (xx-native #21).
- **Lock-on with the bow out:** walking no longer pulls the hunter straight at the monster; the stick walks where it
  points again.

## 1.2

Install over 1.1. **No need to build the game code again.**

1.2 brings the item wheel, the update from inside the app, khorne-ports for your saves, the public rooms' search and the
fixes for what you reported in #mh-bug-reports after 1.1. The code library is the same as 1.0.2.6's to 1.1's. On a
phone, install it over the app you have: your save, your settings, your control profiles and your library stay as they
are. On PC, unzip `MHXX-PC-1.2.zip` over your MHXX folder: the game code you built still works, for each of the four
versions, and your saves stay in `%APPDATA%\MHXX`. This one still goes in by hand; from 1.2 on, the official app and the
official PC version can update themselves.


### New: controls

- **Item wheel** (gear, **Controls**, **Buttons on the screen**, **Item wheel**, off as it comes): the pouch as a ring
  of 8 slots, each item always in the same direction, with the game's own icons, names and counts. Open it with its
  button (held and slid to an item, or tapped and an item tapped), a long press on the item bar, a key on PC (G, with
  the mouse) or a controller button you choose (with the right stick). **Use the item picked on the wheel** (off as it
  comes) uses it at once.
- **Hunter Arts buttons, round with a ring:** a ring round each button fills with the art's gauge; until it is full the
  button is faded and does nothing, and when the art is ready the ring turns green and a tap uses it. With a controller
  (**Hunter Arts with a controller**, off as it comes), the buttons and their rings stay on the main screen while the touch controls
  hide, so you see when an art is full.
- **Control profiles from another port** (gear, **Controls**, **Control profiles**, a profile, **Import from another
  game**): a profile of the MHGU, MH4U or MH3U port found on this device (`Documents/<game>/profiles`, the khorne-ports
  folder, or a .zip their **Export** made) comes into this one; the controls this game hasn't are listed. Each port
  keeps a copy of its profiles in `Documents/<game>/profiles` for the others.
- **The locked run goes on** after a menu you open and close (touch controls): the stick's sprint lock and the auto-run
  button take the run up again as the menu closes. While the menu is open, the stick moves its cursor.
- **Camera speed** (gear, **Controls**): its help says how far a drag turns, about 90° for a drag the screen's height at
  1.00x, the same in the four ports, up to 5.00x.

### New: the update, your saves, online

- **Update from the app** (only the official app, Android and PC): when a new version is out, the app shows it at the
  start with its size and **See changes**; **Update** downloads it from this project's Releases, checks its SHA-256 and
  that it is signed with the official key, copies your save to the backups and installs it (gear, **System**, **Check
  now** looks at once). Android asks you to confirm, and the first time to let the app install apps. If Play Protect
  asks, tap **More details**, then **Install without scanning** (or **Install anyway**, depending on the phone), or
  **Scan app** if you prefer; if it stopped the install, **Try again** on the app's screen asks again without
  downloading anything. On PC (**F1**, **System**, **Check now**) the zip is checked, the game closes,
  `MHXX-updater.exe` puts the new files in (never your saves, settings, mods or game code; if anything fails, everything
  is put back) and the game opens again. A copy signed with another key keeps the notice that opens the release page.
- **khorne-ports** (gear, **System**, **Your game**, **Save folder**, **Use khorne-ports (sync)**; Android and PC): one
  folder for the saves of every port, `khorne-ports/MHXX`, for a sync app to carry between your PCs and phones. Your
  save is copied and checked first, with a backup. If the folder already has another save, both are shown and you
  choose. When another port already uses khorne-ports, the start offers it. **Sync between devices** explains the rest.
- **Public rooms and hubs** (gear, **Multiplayer**, **Join a room** / **Join a hub**): every room of this game, not
  only 40, with **Search** (part of a room's name or of its host's), **Show** (with a free place, without a password)
  and pages of 10. Only this game's rooms are listed.
- **Chat with MHGU players** in a crossplay hub: with **Room chat** on, the **Room** tab's lines go both ways (both on
  1.2; a host on 1.1 or older doesn't pass them on).
- **Heat limit: No limit** (gear, **Graphics & Audio**, and the builder's screen), besides Normal and High (fan), with
  its warning in red: the device can get very hot and use much more battery. At your own risk.

### Fixed

- **A combined A+X+R button while running** did X and A first and R a moment later: now all three together, as with R
  held.
- **The game closed at every start after a cheat was turned on** (one made for another version of the game): the error
  screen says a cheat was on and offers **Turn off the cheats and open again**.
- **Garbled textures in the town after a quest** (colour noise on the ground and the walls, a magenta sky): a picture
  the game drew at the quest's end could be written back over the town's textures, loaded in the same
  place. To be confirmed by the players who saw it.
- **Confirm and Back plates:** a quick tap is no longer lost. In single-screen mode they also show where the touch
  screen comes over the game for a menu (character select, the title), and at the quest counter's card, never over the
  talk box.
- **Single-screen mode, the Palico Scout's Scouting Conditions:** the touch screen came over the Felynes you choose
  among; now both screens are shown whole there. To be confirmed by the players.
- **Crossplay with MHGU, the names** (a hub's or a player's): a letter with an accent, ñ, ¡ or ¿ came out as '?' (XX's
  font has none of them: now the nearest plain letter), and Japanese came out as '?' too (now whole).
- **Chat lines in Japanese** showed boxes: the system's Japanese font is added when a line needs it.

## 1.1

Install over 1.0.2.7. **No need to build the game code again.**

1.1 brings the suggestions chosen from #mh-suggestions and the fixes for what you reported in #mh-bug-reports after
1.0.2.7. The code library is the same as 1.0.2.6's and 1.0.2.7's. On a phone, install it over the app you have: your
save, your settings, your control profiles and your library stay as they are. On PC, unzip `MHXX-PC-1.1.zip` over your
MHXX folder: the game code you built still works, for each of the four versions, and your saves stay in
`%APPDATA%\MHXX`.

### New: controls

- **A picture on every button:** the menu pad's tabs (L and R) and SELECT take a picture too, and the editor moves and
  sizes the tabs and SELECT one by one.
- **Picture sets, by name and by weapon:** a picture named after a button goes on that button by itself when you add it:
  `<button>.png`, such as `attack.png`, `dodge.png`, `guard.png`, `sheathe.png`, `stick.png`, `stick_knob.png`,
  `menupad.png`, `ml.png` or `combo1.png` (the editor's **Picture** window shows each button's name). With a weapon in
  front, `<weapon>-<button>.png`, it shows only with that weapon in hand: `gs`, `ls`, `sns`, `db`, `hammer`, `hh`,
  `lance`, `gl`, `sa`, `cb`, `ig`, `lbg`, `hbg`, `bow`, `prowler` (for example `gs-attack.png`, `bow-fire.png`). On Android the
  pictures screen adds a whole folder at once; on PC you pick several files. The names are the same in the MHGU, MHXX,
  MHXX and MH3U ports, so a set can be shared; export a profile to share it with its pictures.
- **Letters over a picture:** each button's **Letters** (in the **Picture** window) draws its letters, such as "A+X",
  over your picture.
- **Named control profiles:** a profile's page has **Name**, and the name shows in the lists (Bow, Lance, Emulator...).
- **Auto-run button** (gear, **Controls**, **Buttons on the screen**, off as it comes): a tap starts a run that keeps
  going by itself; another tap, the stick, the weapon or a menu ends it.
- **ZR opens the chat in towns:** the touch ZR in a town opens the chat with the keyboard up, to write a line at once.
  In a quest it is still the kick.
- **The menu pad at the controls' opacity:** in single-screen mode the menu pad and its tabs were drawn a third as
  strong over the game's menus, hard to see.
- **Confirm and Back in menus** (gear, **Controls**, **Buttons on the screen**, on as it comes): with a menu of the
  game's open and the touch screen hidden, two plates, **Back (B)** and **Confirm (A)**. They don't show where the
  screen already has those buttons.

### New: graphics

- **SGSR 1** in the **Upscale filter** (gear, **Graphics & Audio**): Snapdragon Game Super Resolution 1 scales the top
  screen up in a single pass, lighter than FSR 1, on any GPU. **SGSR 1 sharpness** sets how sharp its edges are (80 %
  as it comes). On a phone the filter also has **Sharp pixels**, as on PC.
- **3D resolution above the screen's:** 125, 150 and 200 % (supersampling), shown in red with a note: more GPU and
  memory; it can lower the FPS, heat the phone or close the game, at your own risk.
- **Vignette** (gear, **Graphics & Audio**, **Colour**, off as it comes): the top screen's corners darker, 0 to 100.
  Never over the touch screen or the app's menu.
- **Heat limit** (Android; gear, **Graphics & Audio**, and on the builder's screen, the same setting): **Normal**, as it
  comes, for phones, or **High (fan)**, with a warning, only for devices with a fan such as gaming handhelds. With High
  the game keeps its threads off the power-saving cores and raises the clocks sooner, and the phone build goes one heat
  step further and pauses with the battery at 52 °C instead of 47 °C. On a phone without a fan it can get too hot and
  drain the battery faster.
- **FPS counter size:** Small, Medium (as it comes) or Large, as in the MHGU port.

### New: hunting aids, online, your files

- **Weapon tree: show what's ahead** (gear, **Graphics & Audio**, **Screen and HUD**, **Hunting aids**, off as it
  comes): the weapon tree names every upgrade of the line, with its stats and materials, instead of a "?" after the
  next step.
- **Invite from the chat:** the chat's options (its gear) have **Invite to this room**, and your friends join with one
  tap. **Join this room** shows only on lines of this game, and the chat names the games the same way in the four ports.
- **A question about mods before going online** (gear, **Multiplayer**, **Warn about mods**, on as it comes): once a
  session, before you join or host a room or a hub, it names the mods and cheats you have on (the other hunters see
  what they change): **Turn off the cheats and go on**, **Go on with them** or **Cancel**. With **Play with MHGU
  players**, the same question comes before the hub server is asked. It never stops you from playing online.
- **The chat window** is sized from either bottom corner, each one a thumb's size.
- **Your save backed up** (Android): at the first start after an install or an update, and once a day while your save
  is in the app's own folder (an uninstall deletes that one), a copy of it goes to `Documents/MHXX/backups` (without
  access to that folder, to the app's `save_backups`). The last 5 of each kind are kept.
- **Visible folder** (Android; on the builder's screen): `Documents/MHXX`, or a folder you choose, keeps the builder's
  downloads (`tools`: Python and Zig are not downloaded again after **Delete the tools**, a reinstall, or on another
  phone with a copy of the folder), copies of the logs (`logs`) and your save's backups (`backups`). Android/data can't
  be opened on most phones; this folder opens with any file manager. It needs access to all files (Android 11 and
  newer) or the storage permission (Android 10 and older); without it everything stays in the app's folder, as before.

### Fixed

- **The phone's keyboard closed the game on Android 10 and 11** (the chat, a local hub's name, the character's name):
  the first key called something Android only has from 12 on. To be confirmed on those phones.
- **Map a controller:** while it was being mapped, the controller's A worked as Back and its B chose Skip. The menu no
  longer reads the controller you are mapping.
- **30 FPS felt choppy on Android 12 and newer:** the app asked the screen for 30 Hz, and some phones then went between
  30 and 60 Hz now and then. It never asks for less than 60 Hz now, as the display mode the app picks.
- **Adreno 610 slower since 1.0.2.7 (30 → 20 FPS):** the Adreno fix's 3x floor applies only with its V@05xx drivers,
  where the GPU got lost; with a newer driver (V@0615) the 3D resolution is the one you choose. The log says the driver.
- **Single-screen mode, the touch screen over the game in a notice** (the Felyne farm, Moga Woods): after 1.0.2.7 it no
  longer flickered, but it stayed over the game. A menu of the game's that comes and goes is now a notice, and the touch
  screen is not brought over the game for it; a menu that stays for a second is shown.
- **Touch, the stick's run in Valor style:** in the Valor Sheathe the run pressed R and set off an attack. The run no
  longer presses R in a move of the weapon's own.
- **A bowgun's scope view in a wide picture** (R tapped): its ring was drawn left of the middle. It is in the middle
  now, also with the HUD at the edges, at 80 % and with another field of view; the quick aim (R held) stays where the
  game puts it.
- **Field of view and the marks over the world:** with a field of view other than 1.0 (or the wide picture past its
  rows), the talk bubbles over the people and the names over the hunters and Palicoes came out away from them, toward
  the edges. They now move with the 3D, also when the field of view changes while you stand still, and the banner with a
  place's name stays in its corner.
- **Prowler (Generations), the support moves' bar:** it followed the gauges, so it stayed in the middle when you moved
  the item bar and went toward the top left at 80 %. It goes with the item bar now: in its corner at 80 %, at the bottom
  middle with the touch HUD, and hidden with it.
- **The builder's screen and the notices:** a button's label is no longer cut off; the button grows with it.

## 1.0.2.7

1.0.2.7 fixes what you reported in #mh-bug-reports after 1.0.2.6. **No need to build the game code again:** the code
library is the same as 1.0.2.6's. On a phone, install it over the app you have: your save, your settings, your control
profiles and your library stay as they are. On PC, unzip `MHXX-PC-1.0.2.7.zip` over your MHXX folder: the game code you
built for 1.0.2.6 still works, for each of the four versions, and your saves stay in `%APPDATA%\MHXX`.


### Fixed

- **Online, a crash when changing areas with Sync small monsters on:** the sync left its marks on the small monsters of
  the area you were leaving, and the game could close while it unloaded them. Now only the small monsters of your own
  area are synced, only while another hunter is there, and each one gets its own state back as soon as you leave.
  Sync small monsters stays on as it comes.
- **Jaggi and Maccao that didn't attack, even alone:** the sync wrote on the small monsters with no one else in the
  quest, and some of them (in the Jurassic Frontier, for one) lost the state that lets them attack. With no other hunter
  it writes nothing now.
- **Single-screen mode with the touch screen hidden felt choppy:** in a quest the app sometimes took a picture of the top
  screen for one of the hidden touch screen's and left it out, so about 1 frame in 4 repeated the one before. Those
  pictures are drawn now: at 30 FPS the long stutters (over 50 ms) are 2 to 4 times fewer, as smooth as with the touch
  screen shown.
- **The FPS counter tells the pictures you see:** when fewer of them reach the screen than the game makes, it shows both,
  for example "30 FPS (21 shown)".
- **Adreno 618 and Adreno 610 on their system driver (Vulkan 1.1):** the 618 drew coloured bars and blocks over the 3D
  picture at a low 3D resolution (an MH4U report), and the 610s closed with a lost GPU, nearly always at 1x or 2x. Both now get
  the Adreno fix's 3x floor, as the 619 does. It costs some speed on the 610: if your phone shows no bars and doesn't
  close, you can turn it off (gear, **Graphics & Audio**, **Advanced**, **Adreno fix**: Off). A driver of your own
  (Turnip) isn't affected.
- **PowerVR GM9446, a black screen with sound:** its shared picture buffers came back empty, so the screens now reach
  the display as pixels read back. To be confirmed by players with that GPU.
- **Huawei Maleoon 910, a crash while building graphics:** its compiler closed the game with several graphics built at
  once; they are built one at a time now, as on PowerVR.
- **A menu that flickered or showed an old picture:** a menu that changes only a few bytes of what it draws (the weapon
  stats, for one) could slip past the check that tells changed graphics apart. Small pieces are now compared whole.
- **Hubs over mobile data:** the hub server's name is looked up with a time limit (the last address that worked is used
  if the lookup doesn't answer), every address is tried, a failed try comes again after 5, 10 and 20 seconds and then
  every 30, and the log says why it failed.
- **Play with MHGU players, a player who goes silent:** the link counts as gone after 30 seconds (it was a minute), and
  the server's name is looked up within 4 seconds.
- **Build on this phone and the heat:** a hot phone now builds slower (fewer workers at once) instead of pausing for good.
  It only pauses with the battery at 47 °C, for up to 5 minutes, and **Go on anyway** goes on at once. If Android stops
  the app during the build, the build starts again by itself (up to 3 times), and when you open the app again.
- **What you type stays out of the log:** while you type, the log no longer records the keys, and never letters, numbers
  or symbols.
- **System bars hidden again after a notification,** on phones where they stayed on screen: when the game gets the focus
  back, or within 3 seconds (not in a window or in split screen).
- **Controllers:** one that calls itself "Consumer Control" but has sticks and ABXY counts as a controller, and a
  controller in keyboard mode is told with a notice.
- **A controller removed while playing no longer closes the game.**
- **Touch, a slide from R to X:** the wait after R is now long enough (700 ms) for the Insect Glaive's kinsect, and only
  with the Insect Glaive: with any other weapon a slide from R presses the next button at once.
- **Touch, the item bar's arrows** each bring the item on their own side (they were swapped).
- **Touch, R while running:** a control that presses R while the stick's run holds it reaches the game as a new press.
- **Single-screen mode, a touch screen that blinked:** a game menu that comes and goes quickly no longer makes the touch
  screen blink in and out.
- **Widescreen:** the speech bubbles and icons over the townsfolk, the Felynes' names, the map on the loading screen and
  the mount and grab gauges are where the game puts them (at 20:9 the bubbles and names were off to the right, and the
  loading screen's map moved with the HUD's map).
- **Touch:** a Hunter Art's button with your own picture keeps the Art's ring, and in the touch arrangement the party's
  name plates go where you move them, the corner too.
- **XX without its update, from another edition:** a copy whose code is another edition's than the 1.0 the app knows is
  told when you pick the folder and before a build, with what to do (add the 1.4 update), instead of a game that doesn't
  start.
- **Move the HUD:** the monster health bars are dragged from where they are drawn.
- **Game files:** an encrypted or cut-short copy of the game is told before a build, with what to do, and a library made
  for another game, version or update says so.
- **PC:** on Proton or Wine (Steam Deck, Linux) the game code builder runs from a folder of its own and says clearly when
  it can't run; where the system has no vertical-blank wait, the pacing follows the monitor's refresh rate; and a window
  that stays black for a minute switches to showing the picture another way.
- **Gather everything in one press:** with your pouch full of one of the point's items it stopped at the first roll; now
  it goes on with the rest.
- **Frame generation, a smear beside a moving hunter:** where the hunter or a monster moves one way and the ground
  another, each pixel of the made picture now takes the motion that fits it, so the ground no longer drags along with
  them. On the same pictures, about a fifth fewer badly made spots.
- **Adreno 650 and others on a Vulkan 1.1 system driver, rectangles in the bloom:** every pass now covers its whole
  picture. To be confirmed by players with that GPU.
- **Bowgun aim on a wide screen:** the crosshair (R held) came out right of the middle, about an eighth of the screen on
  a 20:9 phone; now it is in the middle, where the shots go.
- **Back on the system's GPU driver after one of your own,** the error screen came until
  `user/cache/pipelines/driver-*.bin` was deleted by hand: the pipelines the driver saves are now kept for the driver
  that made them, and another driver's file is deleted by itself. The first start after this update makes them again
  once.
- **Game files screen after an update:** the line about a code library of another version now says why (each version
  brings its own game code) and points to **Build on this phone**.
- **Logs:** MHXX's own name in the system log (it said MH3U), and fewer repeated lines (the local network's "Not
  connected yet" a few times, the missing addresses on one line), and a minute with no picture while the game is busy says where the game was.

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

## 1.2.1

Se instala encima de la 1.2, o la instala la app: desde la 1.2 la app oficial y la versión de PC oficial se
actualizan solas (engranaje, **Sistema**, **Buscar ahora**). **No hace falta volver a crear el código del juego:** la
librería de código es la misma de la 1.0.2.6 a la 1.2, para cada una de las cuatro versiones. Desde la 1.1 o una
anterior, se instala a mano como siempre.

Desde la app: si Play Protect pregunta, toca **Más detalles** y después **Instalar sin analizar** (o **Instalar
de todos modos**, según el teléfono), o **Analizar app** si lo prefieres; si frenó la instalación, **Reintentar** en
la pantalla de la app vuelve a preguntar sin descargar nada.

### Nuevo

- **Rueda de objetos:** elige dónde se abre y qué tamaño tiene. En **Personalizar controles y HUD**, arrastra la vista
  previa del anillo adonde quieras y cambia su tamaño (50–120 %), o ajusta **Tamaño de la rueda** y su posición
  horizontal y vertical en **Controles** › **Botones en la pantalla** (cómodo con mando o teclado). **Restablecer** la
  vuelve al centro y al 100 %. Su botón se sigue moviendo y agrandando como cualquier control. Mientras no lo muevas, el
  botón ahora queda junto a la barra de objetos, siempre entero en la pantalla.

### Arreglado

- **Pantalla única, el Mapa del mundo:** al tocar un destino con el puntero, la pantalla parpadeaba antes de la
  pregunta del juego: por un momento no se veía ninguna de las dos pantallas, y el menú del juego entraba con otro
  tamaño. Ahora la pantalla táctil aparece sobre la principal de una, entera (xx-native #21).
- **Fijado con el arco afuera:** caminar ya no lleva al cazador derecho al monstruo; el stick vuelve a caminar hacia
  donde apunta.

## 1.2

Se instala encima de la 1.1. **No hace falta volver a crear el código del juego.**

La 1.2 trae la rueda de objetos, la actualización desde la app, khorne-ports para tus partidas, la búsqueda en las salas
públicas y los arreglos de lo que reportaron en #mh-bug-reports después de la 1.1. La librería de código es la misma de
la 1.0.2.6 a la 1.1. En el teléfono, instálala encima de la app que tienes: tu partida, tus ajustes, tus perfiles de
controles y tu librería quedan como están. En PC, descomprime `MHXX-PC-1.2.zip` encima de tu carpeta del MHXX: el código
del juego que creaste sigue sirviendo, para cada una de las cuatro versiones, y tus partidas quedan en `%APPDATA%\MHXX`.
Esta todavía se instala a mano; desde la 1.2, la app oficial y la versión de PC oficial se pueden actualizar solas.


### Nuevo: controles

- **Rueda de objetos** (engranaje, **Controles**, **Botones en la pantalla**, **Rueda de objetos**, viene apagada): la
  bolsa como un anillo de 8 lugares, cada objeto siempre en la misma dirección, con los íconos, nombres y cantidades del
  juego. Se abre con su botón (mantener y deslizar hasta un objeto, o tocar y tocar un objeto), con una pulsación larga
  en la barra de objetos, con una tecla en PC (G, con el ratón) o con un botón del mando que elijas (con la palanca
  derecha). **Usar el objeto elegido en la rueda** (viene apagado) lo usa en el acto.
- **Botones de Artes de caza, redondos y con anillo:** un anillo alrededor de cada botón se llena con el medidor del Arte;
  hasta que se llena el botón está atenuado y no hace nada, y cuando el Arte está lista el anillo se pone verde y un
  toque la usa. Con mando (**Artes de Caza con mando**, viene apagado), los botones y sus anillos quedan en la pantalla principal
  aunque se oculten los controles táctiles, así ves cuándo un Arte está llena.
- **Perfiles de controles de otro port** (engranaje, **Controles**, **Perfiles de controles**, un perfil, **Importar de
  otro juego**): un perfil del port de MHGU, MH4U o MH3U que esté en este equipo (`Documents/<juego>/profiles`, la
  carpeta de khorne-ports, o un .zip que hizo su **Exportar**) pasa a este; se listan los controles que este juego no
  tiene. Cada port deja una copia de sus perfiles en `Documents/<juego>/profiles` para los otros.
- **La carrera trabada sigue** después de abrir y cerrar un menú (controles táctiles): la carrera trabada de la palanca y
  el botón de correr solo la retoman al cerrarse el menú. Con el menú abierto, la palanca mueve su cursor.
- **Velocidad de la cámara** (engranaje, **Controles**): su ayuda dice cuánto gira un arrastre, unos 90° por un arrastre
  del alto de la pantalla con 1,00x, igual en los cuatro ports, hasta 5,00x.

### Nuevo: la actualización, tus partidas, en línea

- **Actualizar desde la app** (solo la app oficial, Android y PC): cuando sale una versión nueva, la app la muestra al
  arrancar con su tamaño y **Ver cambios**; **Actualizar** la descarga de Releases de este proyecto, comprueba su
  SHA-256 y que esté firmada con la clave oficial, copia tu partida a las copias de respaldo y la instala (engranaje,
  **Sistema**, **Buscar ahora** busca en el acto). Android te pide confirmar, y la primera vez que dejes a la app
  instalar apps. Si Play Protect pregunta, toca **Más detalles** y después **Instalar sin analizar** (o **Instalar de
  todos modos**, según el teléfono), o **Analizar app** si lo prefieres; si frenó la instalación, **Reintentar** en la
  pantalla de la app vuelve a preguntar sin descargar nada. En PC (**F1**, **Sistema**, **Buscar ahora**) se comprueba el
  zip, el juego se cierra, `MHXX-updater.exe` pone los archivos nuevos (nunca tus partidas, ajustes, mods ni el código
  del juego; si algo falla, todo vuelve como estaba) y el juego se abre otra vez. Una copia firmada con otra clave sigue
  con el aviso que abre la página de la versión.
- **khorne-ports** (engranaje, **Sistema**, **Tu partida**, **Carpeta de partidas**, **Usar khorne-ports
  (sincronizar)**; Android y PC): una carpeta para las partidas de todos los ports, `khorne-ports/MHXX`, para que una app
  de sincronización la lleve entre tus PC y teléfonos. Antes se copia y se comprueba tu partida, con un respaldo. Si la
  carpeta ya tiene otra partida, se muestran las dos y eliges. Si otro port ya usa khorne-ports, el inicio lo ofrece.
  **Sincronizar entre dispositivos** explica el resto.
- **Salas públicas y hubs** (engranaje, **Multijugador**, **Entrar a una sala** / **Entrar a un hub**): todas las salas
  de este juego, no solo 40, con **Buscar** (parte del nombre de una sala o de su anfitrión), **Mostrar** (con lugar
  libre, sin contraseña) y páginas de 10. Solo aparecen las salas de este juego.
- **Chat con jugadores del MHGU** en un hub cruzado: con **Chat de la sala** activado, las líneas de la pestaña **Sala**
  van y vienen (los dos en la 1.2; un anfitrión en la 1.1 o anterior no las pasa).
- **Límite de calor: Sin límite** (engranaje, **Gráficos y audio**, y la pantalla de creación), además de Normal y Alto
  (ventilador), con su aviso en rojo: el equipo puede calentarse mucho y gastar mucha más batería. Bajo tu riesgo.

### Arreglado

- **Un botón combinado A+X+R corriendo** hacía primero X y A y un momento después R: ahora los tres juntos, como con R
  mantenido.
- **El juego se cerraba en cada arranque después de prender un truco** (uno hecho para otra versión del juego): la
  pantalla de error dice que había un truco encendido y ofrece **Apagar los trucos y volver a abrir**.
- **Texturas rotas en el pueblo al volver de una misión** (ruido de colores en el piso y las paredes, cielo magenta): una
  imagen que el juego dibujó al terminar la misión podía volver a escribirse encima de las texturas
  del pueblo, cargadas en el mismo lugar. A confirmar por quienes lo vieron.
- **Placas Confirmar y Volver:** un toque rápido ya no se pierde. Con pantalla única también salen donde la pantalla
  táctil se trae sobre el juego para un menú (la selección de personaje, el título), y en la tarjeta del mostrador de
  misiones, nunca sobre la caja de charla.
- **Pantalla única, las Condiciones de búsqueda del Explorador Felyne:** la pantalla táctil tapaba a los Felyne entre los
  que eliges; ahora ahí se ven las dos pantallas enteras. A confirmar por los jugadores.
- **Juego cruzado con MHGU, los nombres** (de un hub o de un jugador): una letra con tilde, ñ, ¡ o ¿ salía como '?' (la
  fuente del XX no las tiene: ahora la letra simple más parecida), y el japonés también salía como '?' (ahora entero).
- **Las líneas del chat en japonés** salían como cuadros: se suma la fuente japonesa del sistema cuando una línea la
  necesita.

## 1.1

Se instala encima de la 1.0.2.7. **No hace falta volver a crear el código del juego.**

La 1.1 trae las sugerencias elegidas de #mh-suggestions y los arreglos de lo que reportaron en #mh-bug-reports después de
la 1.0.2.7. La librería de código es la misma de la 1.0.2.6 y la 1.0.2.7. En el teléfono, instálala encima de la app que
tienes: tu partida, tus ajustes, tus perfiles de controles y tu librería quedan como están. En PC, descomprime
`MHXX-PC-1.1.zip` encima de tu carpeta del MHXX: el código del juego que creaste sigue sirviendo,
para cada una de las cuatro versiones, y tus partidas quedan en `%APPDATA%\MHXX`.

### Nuevo: controles

- **Una imagen en cada botón:** las pestañas del pad del menú (L y R) y SELECT también llevan imagen, y el editor mueve
  y cambia el tamaño de las pestañas y de SELECT por separado.
- **Juegos de imágenes, por nombre y por arma:** una imagen con el nombre de un botón va sola a ese botón al agregarla:
  `<botón>.png`, como `attack.png`, `dodge.png`, `guard.png`, `sheathe.png`, `stick.png`, `stick_knob.png`,
  `menupad.png`, `ml.png` o `combo1.png` (la ventana **Imagen** del editor dice el nombre de cada botón). Con un arma
  adelante, `<arma>-<botón>.png`, se ve solo con esa arma en la mano: `gs`, `ls`, `sns`, `db`, `hammer`, `hh`, `lance`,
  `gl`, `sa`, `cb`, `ig`, `lbg`, `hbg`, `bow`, `prowler` (por ejemplo `gs-attack.png`, `bow-fire.png`). En Android la pantalla de
  imágenes agrega una carpeta entera de una vez; en PC eliges varios archivos. Los nombres son los mismos en los ports
  de MHGU, MHXX, MHXX y MH3U, así un juego se puede compartir; exporta un perfil para compartirlo con sus imágenes.
- **Letras sobre una imagen:** **Letras** de cada botón (en la ventana **Imagen**) dibuja sus letras, como "A+X", sobre
  tu imagen.
- **Perfiles de controles con nombre:** la página de un perfil tiene **Nombre**, y el nombre se ve en las listas (Arco,
  Lanza, Emulador...).
- **Botón de correr solo** (engranaje, **Controles**, **Botones en la pantalla**, viene apagado): un toque arranca una
  carrera que sigue sola; otro toque, la palanca, el arma o un menú la terminan.
- **ZR abre el chat en los pueblos:** la ZR táctil en un pueblo abre el chat con el teclado, para escribir una línea en
  el acto. En una misión sigue siendo la patada.
- **El pad del menú con la opacidad de los controles:** en el modo de pantalla única, el pad del menú y sus pestañas se
  dibujaban con un tercio de la fuerza sobre los menús del juego, y costaba verlos.
- **Confirmar y Volver en menús** (engranaje, **Controles**, **Botones en la pantalla**, viene activado): con un menú
  del juego abierto y la pantalla táctil oculta, dos placas, **Volver (B)** y **Confirmar (A)**. No salen donde la
  pantalla ya tiene esos botones.

### Nuevo: gráficos

- **SGSR 1** en el **Filtro de escalado** (engranaje, **Gráficos y audio**): Snapdragon Game Super Resolution 1 agranda
  la pantalla de arriba en una sola pasada, más liviano que FSR 1, en cualquier GPU. **Nitidez de SGSR 1** elige qué
  tan nítidos quedan los bordes (80 % de fábrica). En el teléfono el filtro también tiene **Píxeles nítidos**, como en
  PC.
- **Resolución 3D por encima de la pantalla:** 125, 150 y 200 % (supersampling), en rojo y con un aviso: más GPU y
  memoria; puede bajar los FPS, calentar el teléfono o cerrar el juego, bajo tu responsabilidad.
- **Viñeta** (engranaje, **Gráficos y audio**, **Color**, viene apagada): las esquinas de la pantalla de arriba más
  oscuras, de 0 a 100. Nunca sobre la pantalla táctil ni el menú de la app.
- **Límite de calor** (Android; engranaje, **Gráficos y audio**, y en la pantalla de creación, el mismo ajuste):
  **Normal**, como viene, para teléfonos, o **Alto (ventilador)**, con un aviso, solo para equipos con ventilador como
  las consolas portátiles. Con Alto el juego no manda sus hilos a los núcleos de ahorro y sube los relojes antes, y la
  creación en el teléfono aguanta un escalón de calor más y pausa con la batería a 52 °C en vez de 47 °C. En un
  teléfono sin ventilador puede calentarse demasiado y gastar la batería más rápido.
- **Tamaño del contador de FPS:** Chico, Mediano (como viene) o Grande, como en el port de MHGU.

### Nuevo: ayudas de caza, en línea, tus archivos

- **Árbol de armas: mostrar lo que sigue** (engranaje, **Gráficos y audio**, **Pantalla y HUD**, **Ayudas de caza**,
  viene apagado): el árbol de armas nombra cada mejora de la línea, con sus datos y materiales, en vez de un "?"
  después del paso siguiente.
- **Invitar desde el chat:** las opciones del chat (su engranaje) tienen **Invitar a esta sala**, y tus amigos entran
  con un toque. **Entrar a esta sala** sale solo en las líneas de este juego, y el chat nombra los juegos igual en
  los cuatro ports.
- **Una pregunta por los mods antes de jugar en línea** (engranaje, **Multijugador**, **Avisar de los mods**, viene
  activado): una vez por sesión, antes de entrar o crear una sala o un hub, nombra los mods y trucos que tienes activos
  (los demás cazadores ven lo que cambian): **Apagar los trucos y seguir**, **Seguir con ellos** o **Cancelar**. Con
  **Jugar con jugadores de MHGU**, la misma pregunta sale antes de consultar el servidor de hubs. Nunca te impide jugar
  en línea.
- **La ventana del chat** cambia de tamaño desde cualquiera de las dos esquinas de abajo, cada una del tamaño de un
  pulgar.
- **Copia de tu partida** (Android): en el primer arranque después de instalar o actualizar, y una vez por día mientras
  tu partida está en la carpeta propia de la app (desinstalar la borra), una copia va a `Documents/MHXX/backups` (sin
  acceso a esa carpeta, a `save_backups` de la app). Se guardan las últimas 5 de cada tipo.
- **Carpeta visible** (Android; en la pantalla de creación): `Documents/MHXX`, o una carpeta que elijas, guarda las
  descargas del creador (`tools`: Python y Zig no se vuelven a bajar después de **Borrar las herramientas**, de
  reinstalar, o en otro teléfono con una copia de la carpeta), copias de los registros (`logs`) y las copias de tu
  partida (`backups`). Android/data no se puede abrir en la mayoría de los teléfonos; esta carpeta se abre con
  cualquier administrador de archivos. Necesita acceso a todos los archivos (Android 11 o más nuevo) o el permiso de
  almacenamiento (Android 10 o más viejo); sin él todo queda en la carpeta de la app, como antes.

### Arreglado

- **El teclado del teléfono cerraba el juego en Android 10 y 11** (el chat, el nombre de un hub local, el nombre del
  personaje): la primera tecla llamaba a algo que Android tiene recién desde la 12. A confirmar en esos teléfonos.
- **Mapear un mando:** mientras se mapeaba, la A del mando hacía de Volver y la B elegía Omitir. El menú ya no lee el
  mando que estás mapeando.
- **30 FPS se sentía entrecortado en Android 12 o más nuevo:** la app le pedía 30 Hz a la pantalla, y algunos teléfonos
  pasaban de 30 a 60 Hz cada tanto. Ahora nunca pide menos de 60 Hz, como el modo de pantalla que elige la app.
- **Adreno 610 más lenta desde la 1.0.2.7 (30 → 20 FPS):** el piso de 3x de la Corrección de Adreno se aplica solo con
  sus drivers V@05xx, donde se perdía la GPU; con un driver más nuevo (V@0615) la resolución 3D es la que eliges. El
  registro dice el driver.
- **Pantalla única, la pantalla táctil sobre el juego en un aviso** (el rancho Felyne, el Bosque Moga): desde la 1.0.2.7
  ya no parpadeaba, pero quedaba encima del juego. Un menú del juego que viene y se va ahora es un aviso, y la pantalla
  táctil no se trae sobre el juego por él; un menú que se queda un segundo se muestra.
- **Táctil, la carrera de la palanca en el estilo Valor:** en la Vaina Valor la carrera apretaba R y salía un ataque. La
  carrera ya no aprieta R en un movimiento propio del arma.
- **La mira telescópica de la ballesta en una imagen ancha** (R tocado): su anillo se dibujaba a la izquierda del medio.
  Ahora va al medio, también con el HUD en los bordes, al 80 % y con otro campo de visión; la mira rápida (R mantenido)
  queda donde la pone el juego.
- **Campo de visión y las marcas sobre el mundo:** con un campo de visión distinto de 1.0 (o la imagen ancha más allá de
  sus filas), los globos de diálogo sobre la gente y los nombres sobre los cazadores y Felynes salían lejos de ellos,
  hacia los bordes. Ahora se mueven con el 3D, también si el campo de visión cambia mientras estás quieto, y el cartel
  con el nombre de un lugar queda en su esquina.
- **Felyne (Generations), la barra de apoyos:** seguía a los medidores, así que quedaba en el medio al mover la barra de
  objetos y se iba arriba a la izquierda al 80 %. Ahora va con la barra de objetos: en su esquina al 80 %, abajo al medio
  con el HUD táctil, y oculta con ella.
- **La pantalla de creación y los avisos:** el texto de un botón ya no se corta; el botón crece con él.

## 1.0.2.7

La 1.0.2.7 arregla lo que reportaron en #mh-bug-reports después de la 1.0.2.6. **No hace falta volver a crear el código
del juego:** la librería de código es la misma de la 1.0.2.6. En el teléfono, instálala encima de la app que tienes: tu
partida, tus ajustes, tus perfiles de controles y tu librería quedan como están. En PC, descomprime
`MHXX-PC-1.0.2.7.zip` encima de tu carpeta del MHXX: el código del juego que creaste para la 1.0.2.6 sigue sirviendo,
para cada una de las cuatro versiones, y tus partidas quedan en `%APPDATA%\MHXX`.


### Arreglado

- **En línea, un cierre al cambiar de zona con Sincronizar monstruos chicos activado:** la sincronización dejaba sus
  marcas en los monstruos chicos de la zona de la que salías, y el juego podía cerrarse al descargarlos. Ahora solo se
  sincronizan los monstruos chicos de tu propia zona, solo mientras hay otro cazador ahí, y cada uno recupera su estado
  apenas sales. Sincronizar monstruos chicos sigue activado como viene.
- **Jaggi y Maccao que no atacaban, aun jugando solo:** la sincronización escribía en los monstruos chicos sin nadie más
  en la misión, y algunos (en la Jurassic Frontier, por ejemplo) perdían el estado que los deja atacar. Sin otro cazador
  ya no escribe nada.
- **Pantalla única con la táctil oculta se sentía trabada:** en una misión, la app a veces tomaba una imagen de la
  pantalla de arriba por una de la táctil oculta y la dejaba afuera, así que más o menos 1 cuadro de cada 4 repetía el
  anterior. Ahora esas imágenes se dibujan: a 30 FPS los tirones largos (de más de 50 ms) son de 2 a 4 veces menos, tan
  parejo como con la táctil a la vista.
- **El contador de FPS dice las imágenes que ves:** cuando llegan a la pantalla menos de las que hace el juego, muestra
  las dos cosas, por ejemplo "30 FPS (21 mostrados)".
- **Adreno 618 y Adreno 610 con el driver del sistema (Vulkan 1.1):** el 618 dibujaba barras y bloques de colores sobre
  la imagen 3D con una resolución 3D baja (un reporte del MH4U), y los 610 se cerraban por GPU perdida, casi siempre a 1x o 2x. Ahora
  los dos tienen el piso de 3x de la Corrección de Adreno, como el 619. En el 610 cuesta algo de velocidad: si tu
  teléfono no muestra barras y no se cierra, puedes apagarla (engranaje, **Gráficos y audio**, **Avanzado**,
  **Corrección de Adreno**: No). Un driver propio (Turnip) no cambia.
- **PowerVR GM9446, pantalla negra con sonido:** sus búferes de imagen compartidos llegaban vacíos, así que ahora las
  pantallas llegan a la pantalla del teléfono como píxeles leídos. A confirmar por quienes tienen esa GPU.
- **Huawei Maleoon 910, un cierre mientras se arman los gráficos:** su compilador cerraba el juego al armar varios
  gráficos a la vez; ahora se arman de a uno, como en PowerVR.
- **Un menú que titilaba o mostraba una imagen vieja:** un menú que cambia pocos bytes de lo que dibuja (las
  estadísticas del arma, por ejemplo) podía pasar sin que se notara el cambio. Ahora las piezas chicas se comparan
  enteras.
- **Hubs con datos móviles:** el nombre del servidor de hubs se busca con tiempo límite (si no responde, se usa la última
  dirección que anduvo), se prueban todas las direcciones, un intento fallido se repite a los 5, 10 y 20 segundos y
  después cada 30, y el registro dice por qué falló.
- **Jugar con jugadores de MHGU, un jugador que queda en silencio:** el enlace se da por ido a los 30 segundos (antes, un
  minuto), y el nombre del servidor se busca en 4 segundos como mucho.
- **Crear en este teléfono y el calor:** un teléfono caliente ahora crea más despacio (menos trabajos a la vez) en vez de
  pausar para siempre. Solo pausa con la batería a 47 °C, hasta 5 minutos, y **Seguir igual** sigue en el acto. Si
  Android detiene la app durante la creación, vuelve a empezar sola (hasta 3 veces), y al abrir la app de nuevo.
- **Lo que escribes no va al registro:** mientras escribes, el registro ya no anota las teclas, y nunca letras, números ni
  signos.
- **Las barras del sistema se vuelven a ocultar después de una notificación,** en los teléfonos donde quedaban a la vista:
  cuando el juego recupera el foco, o en 3 segundos como mucho (no en ventana ni en pantalla dividida).
- **Mandos:** uno que se llama "Consumer Control" pero tiene sticks y ABXY cuenta como mando, y un mando en modo teclado
  se avisa.
- **Quitar un mando mientras juegas ya no cierra el juego.**
- **Táctil, deslizar de R a X:** la espera después de R ahora alcanza (700 ms) para el kinsecto de la Glaive insecto, y
  solo con la Glaive insecto: con cualquier otra arma, deslizar desde R aprieta el botón siguiente en el acto.
- **Táctil, las flechas de la barra de objetos** traen cada una el objeto de su lado (estaban al revés).
- **Táctil, R mientras corres:** un control que aprieta R mientras la carrera del stick lo mantiene llega al juego como
  una pulsación nueva.
- **Pantalla única, una táctil que parpadeaba:** un menú del juego que aparece y desaparece rápido ya no hace parpadear
  la táctil.
- **Pantalla ancha:** los globos e íconos sobre la gente del pueblo, los nombres de los Felyne, el mapa de la pantalla de
  carga y las barras de montura y de agarre quedan donde los pone el juego (a 20:9 los globos y los nombres quedaban
  corridos a la derecha, y el mapa de la pantalla de carga se movía con el del HUD).
- **Táctil:** el botón de un Arte de caza con tu propia imagen mantiene el anillo del Arte, y en la disposición táctil las
  placas del grupo van donde las mueves, también a la esquina.
- **XX sin actualización, de otra edición:** una copia cuyo código es de otra edición distinta de la 1.0 que conoce la app
  se avisa al elegir la carpeta y antes de crear, con qué hacer (agregar la actualización 1.4), en vez de un juego que no
  arranca.
- **Mover el HUD:** las barras de vida de los monstruos se arrastran desde donde se dibujan.
- **Archivos del juego:** una copia cifrada o cortada se avisa antes de crear, con qué hacer, y una librería hecha para
  otro juego, versión o actualización lo dice.
- **PC:** en Proton o Wine (Steam Deck, Linux) el creador del código del juego corre desde una carpeta propia y dice
  claro cuando no puede correr; donde el sistema no tiene la espera del refresco vertical, el ritmo sigue la frecuencia
  del monitor; y una ventana que queda negra un minuto pasa a mostrar la imagen de otra forma.
- **Recolectar todo de un toque:** con el bolso lleno de uno de los objetos del punto se cortaba en la primera tirada;
  ahora sigue con los demás.
- **Generación de cuadros, una mancha al lado del cazador en movimiento:** donde el cazador o un monstruo se mueve para
  un lado y el suelo para otro, cada píxel de la imagen hecha ahora toma el movimiento que le corresponde, así el suelo
  ya no se arrastra con ellos. Con las mismas imágenes, alrededor de una quinta parte menos de zonas mal hechas.
- **Adreno 650 y otras con un driver del sistema con Vulkan 1.1, rectángulos en el resplandor (bloom):** ahora cada
  pasada cubre su imagen entera. A confirmar por quienes tienen esa GPU.
- **La mira de las ballestas en pantalla ancha:** la mira (con R) salía corrida a la derecha del medio, cerca de un
  octavo de la pantalla en un teléfono 20:9; ahora está en el medio, donde van los disparos.
- **De vuelta al driver de GPU del sistema después de uno propio** salía la pantalla de error hasta borrar a mano
  `user/cache/pipelines/driver-*.bin`: ahora las pipelines que guarda el driver quedan para el driver que las hizo, y el
  archivo de otro driver se borra solo. El primer arranque después de actualizar las vuelve a hacer una vez.
- **Pantalla de archivos del juego después de actualizar:** el aviso de una librería de código de otra versión ahora
  dice por qué (cada versión trae su propio código del juego) y te lleva a **Crear en este teléfono**.
- **Registros:** el nombre propio del MHXX en el registro del sistema (decía MH3U), y menos líneas repetidas (el "Not
  connected yet" de la red local unas pocas veces, las direcciones que faltan en una sola línea), y un minuto sin imagen con el juego ocupado dice dónde estaba el juego.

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
