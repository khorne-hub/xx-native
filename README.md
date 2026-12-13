# MHXX + Generations for Android and PC

Play your own copy of Monster Hunter XX or Monster Hunter Generations on Android, natively and with touch controls made
for phones, and on a Windows PC with keyboard, mouse or a controller ([PC (Windows)](#pc-windows)).
It is not an emulator: the game's code is recompiled ahead of time into native code for your device, and runs on a
runtime of its own that does the console's work, with its graphics drawn through Vulkan.

**This project includes no game code, game files, ROMs, patches or keys. You need your own copy of the game.**

MHXX + Generations for Android and PC is the fourth port of the series, made the same way as
[MH4U for Android and PC](https://github.com/khorne-hub/4u-native),
[MHGU for Android and PC](https://github.com/khorne-hub/gu-native) and
[MH3U for Android and PC](https://github.com/khorne-hub/3u-native): the same app, settings, controls, multiplayer and
comforts, on these two games. One app plays both, each version with its own game code:

| Version | What you need |
|---|---|
| **Monster Hunter XX 1.4 in English** | XX for Japan, and its 1.4 update with the community's English translation |
| **Monster Hunter XX 1.4 in Spanish** | XX for Japan, and its 1.4 update with the community's Spanish patch |
| **Monster Hunter Generations 1.0** | Generations for the USA, the game alone |

XX was only sold in Japanese, so play it with a translation: the English one or the Spanish one, on the 1.4 update.
Without the update the app still starts XX 1.0, in Japanese.

[Lee esta guía en español](README.es.md)

Talk with other players and ask for help in the community's [Discord](https://discord.gg/sk5xEjEMwF).

## What it does

### Display and performance

- **60 fps and more:** the **Frame rate limit** goes from 15 to 240. The game keeps its speed; only more or fewer frames
  are drawn
- **Your phone's own resolution** for the 3D picture by default. Lower it under the gear, **Graphics & Audio**,
  **3D resolution**, down to the console's own
- **Widescreen that matches your screen**, from ultra-wide phones to 4:3 handhelds, or a shape you choose (4:3 to
  21:9). The 2D parts are never stretched, the **field of view** can be changed, and the loading screens fill the screen
- **The HUD at the screen's edges**, with **HUD size** from 60 to 100 %
- **Low-end mode** for weak phones, with **Toaster** and **Brick** as its other choices
- Switches of their own for the game's **screen filters**, its particle **effects** and its **grass**. They turn off at
  once
- **Frame generation**, **FSR 1**, **Colour**, the **PS1 filter**, **HD texture packs** and **your own GPU driver**, at
  your own risk
- **Single-screen mode:** the touch screen's menus come over the main screen when the game opens one, and never during
  play: the title menu, the save's choice, the quest counters, the shops, the Smithy, the item boxes, the Hunter Arts
  and the styles, the Palico menus, Generations' Bistro, the yes / no questions. Work them with the buttons, the menu
  pad or a slide. The touch screen's button brings it back for what still needs a finger
- **The app in crimson and gold**, the colours of XX's logo
- An optional FPS counter, with the phone's temperature
- The touch screen can also go beside the game, under it, or in a corner (moved, resized, see-through or hidden)
- **SGSR 1** (gear, **Graphics & Audio**, **Upscale filter**): Snapdragon Game Super Resolution 1 scales the top screen up
  in a single pass, lighter than FSR 1, on any GPU, with its own **SGSR 1 sharpness** (80 % by default). On a phone the
  filter also has **Sharp pixels**
- **3D resolution above the screen's:** **3D resolution** also has 125, 150 and 200 % (shown in red): the picture is
  drawn larger and scaled down, sharper, but it takes more GPU and memory and can lower the FPS, heat the phone or close
  the game. At your own risk
- **Vignette** (gear, **Graphics & Audio**, **Colour**, off by default): the top screen's corners darker, 0 to 100, never
  the touch screen or this menu
- **Heat limit** (gear, **Graphics & Audio**, and on the builder's screen, the same setting): **Normal**, for phones, or
  **High (fan)**, only for devices with a fan such as gaming handhelds: the game keeps its threads off the power-saving
  cores and raises the clocks sooner, and the phone build goes one heat step further and pauses with the battery at
  52 °C instead of 47 °C. On a phone without a fan it can get too hot and drain the battery faster: at your own risk
- **FPS counter size:** Small, Medium (by default) or Large
- **Heat limit: No limit** (1.2; gear, **Graphics & Audio**, and on the builder's screen), besides **Normal** and **High
  (fan)**, with its warning in red: the device can get very hot and use much more battery. At your own risk

### Touch controls

- A stick, the camera by dragging, a pill of attacks, and buttons to roll, guard, sheathe, target, lock on and centre the
  camera
- **The controls follow the game:** the hunt, the menus, the talks, and bows and bowguns with a layout of their own
  (a large shot button, reload, aim, coatings and ammo)
- **The Hunter Arts as buttons:** each one shows when it is charging, ready or in use
- **The Prowler's support moves as buttons,** with the gauge's real charge and the move's name
- **The kick on ZR and the target camera on ZL**
- **The item bar without the D-pad:** a tap uses the item, a slide turns the bar, and its arrows follow it. The game's
  own item shortcuts are on the main screen
- **The menu pad:** a D-pad with L and R under your thumb in the game's menus, also in the windows that ask how many
- **The insect glaive and the charge blade:** R+X, R+A and R+B for the glaive, and the charge blade's phials in the HUD
- **Lock on:** the camera keeps turning to the monster (the Target Cam's, or the nearest large one). Bows and bowguns
  turn to it as they aim
- **The camera:** dragging, the right stick, a mouse or the **gyroscope** turn the game's own camera in a hunt
- **The map as a piece of the HUD,** and a **Map** button that shows or hides it
- **Customize controls and HUD:** move and resize every button and every part of the HUD (the clock, health and stamina,
  the sharpness, the hunter's name, the map, the item bar), and hide the ones you don't want. **Move the HUD for touch**
  moves the HUD out of the touch controls' way
- **10 control profiles**, combined buttons, buttons that stay pressed (**Hold**) and your own pictures on the buttons
- **The town's actions** (Gestures, Connect, Friends, the World Map) without the touch screen
- **The phone's keyboard** for your hunter's name and the game's other text boxes: what you type goes into the game's
  own box
- **Picture sets, by name and by weapon:** a picture named after a button goes on that button by itself when you add it:
  `<button>.png`, such as `attack.png`, `dodge.png`, `guard.png`, `sheathe.png`, `stick.png`, `stick_knob.png`,
  `menupad.png`, `ml.png` or `combo1.png` (the editor's **Picture** window shows each button's name). With a weapon in
  front, `<weapon>-<button>.png`, it shows only with that weapon in hand: `gs`, `ls`, `sns`, `db`, `hammer`, `hh`, `lance`, `gl`, `sa`, `cb`, `ig`, `lbg`, `hbg`, `bow`, `prowler` (for example `gs-attack.png`,
  `bow-fire.png`). On Android, **Add pictures** takes a whole folder at once; on PC, several files. The names are the
  same in the MHGU, MHXX, MH4U and MH3U ports, so a set can be shared (export a profile to share it with its pictures)
- **A picture on every button:** the menu pad's tabs (L and R) and SELECT take one too, and the editor moves and sizes
  them one by one. **Letters**, in the **Picture** window, draws a button's letters (A+X) over your picture
- **Profile names:** a profile's page, **Name**: a name of yours (Bow, Lance, Emulator...), shown in the lists
- **Auto-run button** (gear, **Controls**, **Buttons on the screen**, off by default): a tap starts a run that keeps going
  by itself; another tap, the stick, the weapon or a menu ends it
- **ZR opens the chat in towns:** the touch ZR in a town opens the chat with the keyboard up, to write a line at once;
  in a quest it is the kick
- **Confirm and Back in menus** (gear, **Controls**, **Buttons on the screen**, on by default): with a menu of the game's
  open and the touch screen hidden, two plates, **Back (B)** and **Confirm (A)**, where the screen has no such
  buttons
- **Item wheel** (1.2; gear, **Controls**, **Buttons on the screen**, **Item wheel**, off by default): the pouch as a
  ring of 8 slots, each item always in the same direction, with the game's own icons, names and counts. Its button
  (held and slid to an item, or tapped and an item tapped), a long press on the item bar, a key on PC (G, with the
  mouse) or a controller button you choose (with the right stick) opens it. **Use the item picked on the wheel** (off
  by default) uses it at once
- **Item wheel: where it opens and its size** (1.2.1; **Customize controls and HUD**, or **Wheel size** and its
  horizontal and vertical position in **Controls**, **Buttons on the screen**): drag the ring's preview where it should
  open and resize it (50–120 %); **Reset** puts it back in the middle at 100 %. Until you move it, the wheel's button
  sits by the item bar.
- **Control profiles from another port** (1.2; a profile's page, **Import from another game**): a profile of the MHGU,
  MHXX, MH4U or MH3U port on this device (`Documents/<game>/profiles`, the khorne-ports folder, or a .zip their
  **Export** made) comes into this one, and the controls this game hasn't are listed. Each port keeps a copy of its
  profiles in `Documents/<game>/profiles` for the others
- **The locked run goes on** (1.2) after a menu you open and close: the stick's sprint lock and the auto-run button
  take the run up again as the menu closes; while the menu is open, the stick moves its cursor
- **Hunter Arts buttons with a ring** (1.2): a ring round each button fills with the art's gauge; until it is full the
  button is faded and does nothing, and green the art is ready. **Hunter Arts with a controller** (gear, **Controls**,
  off by default) keeps them and their rings on the main screen while a controller hides the touch controls

### Controllers and keyboard

- A controller hides the touch controls. **START+SELECT** opens the settings
- The right stick turns the camera, and its click locks on
- Buttons by their place or by their letters, the camera's speed, the dead zone, and **Map a controller** for one the game
  doesn't read well
- **A keyboard and a mouse on the phone:** held keys walk and turn the camera, and a captured mouse turns it

### Hunting aids (all optional)

- **The monsters' health bars**, with the game's names in your version's language
- **Damage numbers**, with **By hit**'s colours (weak points orange, your Palico's white), on small monsters too
- **The monsters always on the map**, as with a paintball
- **The bow and the bowguns aim at the monster** the hunter faces
- **Weapon tree: show what's ahead** (gear, **Graphics & Audio**, **Screen and HUD**, **Hunting aids**, off by default):
  the weapon tree names every upgrade of the line, with its stats and materials, instead of a "?" after the next step

### Comforts (all optional)

- **Gather everything** a point has in one press, or **hold A** to gather again and again
- **Move to cancel the flex**, and **B cancels the sharpening**
- **Faster eating and drinking**
- **The supply box without the wait,** and **skip scenes with A**
- **The rewards screen with no time limit**, **send all to the box** (also your Palico's rewards), and **ZL+ZR ends the
  wait** after a quest
- **The Smithy's weapon tree:** while the Smithy's Forge or Upgrade list shows a weapon, a button (or the right stick)
  opens its tree with the game's icons: each weapon's attack, element or status, sharpness, affinity, slots, rarity and
  what forging or upgrading it takes

### And more

- **Saves:** import from Azahar, Citra, Checkpoint, JKSM or any folder, export, a **Save folder** of your own (for a sync
  app), and a copy in `save_backups` of every save a change replaces
- **Your hunter between XX and the MHGU port:** **Save from the GU port** and **Save for the GU port** move a save from
  one game to the other, both ways
- **Event quests:** in XX and Generations they live inside a save. **Import event quests (DLC)** brings them from another
  save of your own
- **Mods and cheats:** mods in the load order you choose, with their conflicts shown, and cheats in Azahar's format
- **Generations' language:** English, Spanish, French, German or Italian (gear, **System**, **Game language**)
- **Multiplayer:** hubs on the internet with no ports to open, rooms on your network and Azahar's, phones and PCs
  together, the chat, and the MHGU port's online options (monster health by the number of hunters, small monsters
  synced, Village quests in the Hub). See [Playing together](#playing-together)
- **Play with MHGU players:** XX 1.4 meets the MHGU port in the same hubs, on the same Wi-Fi with no server or over the
  internet. See [Playing with the MHGU port](#playing-with-the-mhgu-port)
- **Screenshots**, **Verify game files**, an error screen with **Share log**, the game waits while the settings are open
  (playing alone) and while the app is out of sight, a home screen shortcut, and a notice when a new version is out
- **The game's code built on the phone**, with no PC
- **khorne-ports** (1.2; gear, **System**, **Your game**, **Save folder**, **Use khorne-ports (sync)**; Android and
  PC): one folder for the saves of every port, `khorne-ports/MHXX`, for a sync app to carry between your PCs and phones.
  Your save is copied and checked first, with a backup; if the folder already has another save, both are shown and you
  choose; when another port already uses it, the start offers it. **Sync between devices** explains it step by step
- **The update from the app** (1.2, only the official app and the official PC version): see
  [Update to a new version](#update-to-a-new-version)

What isn't there yet: amiibo figures.

## How well does it run?

Measured on the phones during development, one minute in each scene, with the 3D picture at the console's resolution on
a 720-line screen (33 %), widescreen, and the frame rate limit at the screen's highest refresh rate. The number in
brackets is the slowest 1 % of the frames.

| Device | GPU | RAM | Limit | XX 1.4, a quest | XX 1.4, Bherna | Generations, a quest |
|---|---|---|---|---|---|---|
| Galaxy S25 Ultra | Adreno 830 | 12 GB | 120 | 115.3 (56.8) | 117.2 (58.1) | 118.2 (59.4) |
| Anbernic RG406V | Mali-G57 | 8 GB | 60 | 58.9 (41.2) | 60 (57.7) | 59.8 (45.2) |
| moto g06 power | Mali-G52 MC2 | 4 GB | 120 | 59.3 (28.7) | 59.9 (45.6) | 60.0 (49.3) |

The quest is Tackling the Tetsucabra, in the Jurassic Frontier, turning the camera. The Galaxy ran on battery, with Game
Booster's battery profile.

XX and Generations draw each frame's scene once, with the console's stereoscopic 3D off, as MH4U and MH3U do (the game
drew it twice, once for each eye, even with no 3D to see). On the moto g06 a quest went from 45 to 60 frames a second on
the screen, and the game itself runs at about 69 there, more than MH4U's 63 on the same phone; Bherna is at about 60 too.
**If your phone runs hot or below 60, lower the frame rate limit** (30 is the console's), or try Low-end mode.

## What you need

- **An Android device:** Android 9 or newer, 64-bit, with Vulkan. Tested on Mali and Adreno GPUs. A phone with a 32-bit
  Android (many Android Go phones) can't install the app.
- **About 4 GB free** on the device: XX takes about 2.4 GB, and the app needs about 1.4 GB more while it builds the
  game's code.
- **An internet connection** the first time the app builds the game's code (its tools, about 100 MB), and **time**:
  about an hour on a phone with 8 GB of memory, over two hours on one with 4 GB. Once for each version.
- **Your own copy of the game, decrypted:**
  - **Monster Hunter XX** for Japan (title 0004000000197100) as a `.3ds` or `.cci` file, and its **1.4 update** as a
    `.cia` file, decrypted, with the translation already applied to it: the community's English translation or the
    community's Spanish patch. Both files go in the same folder.
  - Or **Monster Hunter Generations** for the USA (title 0004000000187000) as a `.3ds` or `.cci` file. It needs no
    update.

This project does not explain how to dump a game from your console, and does not provide game files, patches, keys or
links to them.

## Setup

You do this once for each version (and the third step again when a new version of the app asks for it).

### Step 1: Put your game in a folder

Put your game in a folder of its own on the phone or its SD card, for example `MHXX`, anywhere except inside
`Android/data`. For XX, put the 1.4 update with your translation beside the game. Any file names work. One game per
folder: Generations goes in another folder. Once the game opens, gear, **System**, **Your game**, **Verify game files**
reads the game whole and tells you what is missing, cut short or changed.

If you also play MH4U, MHGU or MH3U, each app makes and reads its own game code.

### Step 2: Install the app

1. On your device, download the APK from [Releases](../../releases/latest) and open it. Android may ask you to allow
   installing apps from your browser.
2. Open **MHXX**, tap **Give permission and choose folder**, and turn on file access when Android asks. The game only reads
   that folder: nothing is copied or changed there.
3. Find your folder. It shows a ✓ and the version it found, for example *Monster Hunter XX 1.4 (español)*. Tap **Use
   this folder**.

MHXX is an app of its own (`com.mhxx.native`): it installs beside our other ports, with its own saves and settings, kept
in `Android/data/com.mhxx.native/files`. To choose another folder later: gear, **System**, **Your game**, **Game folder**.

### Step 3: Build the game's code

The app has no game code in it, so you build yours from your own copy, once for each version. Nothing is sent anywhere.

The app says the library is missing: tap **Build on this phone**, then **Build**. Later it is also in the gear,
**System**, **Game code**, **Build the game code**.

- The first time it downloads its tools, about 100 MB: Python from python.org and Zig, a C compiler, from PyPI. Both are
  free software, checked before they are used, and nothing of the game is ever downloaded.
- It needs about 1.4 GB free while it works. When it ends, only the tools stay, and **Delete the tools** removes them
  too. On a phone with 4 GB of memory (RAM), close the other apps first.
- It took 33 minutes on a Galaxy S25 Ultra, 57 minutes on an Anbernic RG406V (8 GB) and 2 hours 11 minutes on a moto g06
  power (4 GB). It goes on with the screen off or in another app, with its progress in a notification. If it is cut,
  **Go on** goes on from where it stopped.
- The phone gets warm: keep it charging, out of its case if you can.

When it says the game code is ready, two files are in your folder, for example `libmhxx_xx_jpn_v140.so` and
`libmhxx_xx_jpn_v140.id` for XX 1.4, and **Play** starts the game. **These files are made from your game: keep them for
yourself and don't share them.**

Developers can build the same library on a PC from this repository's source: see [Building the app](#building-the-app).

**Visible folder** (on the builder's screen): `Documents/MHXX`, or a folder you choose, keeps the builder's downloads (`tools`:
Python and Zig are not downloaded again after **Delete the tools**, a reinstall, or on another phone with a copy of the
folder), copies of the logs (`logs`) and your save's backups (`backups`), in a folder any file manager opens
(Android/data can't be opened on most phones). It needs access to all files (Android 11 and newer) or the storage
permission (Android 10 and older); without it everything stays in the app's folder, as before. **Heat limit** is on this
screen too.

**Your save's backups:** at the first start after an install or an update, and once a day while your save is in the
app's own folder (an uninstall deletes that one), the app copies it to `backups` in the visible folder (without access
to it, to the app's `save_backups`). The last 5 of each kind are kept.

## Update to a new version

From 1.2 the official app updates itself: when a new version is out, it shows it at the start with its size and
**See changes**, and **Update** downloads it from this page's Releases, checks it and installs it (gear, **System**,
**Check now** looks at once). Android asks you to confirm the install, and the first time to let the app install apps
("Allow from this source", or "Trust this source" on some phones). If Play Protect asks about the app, tap **More
details**, then **Install without scanning** (or **Install anyway**, depending on the phone), or **Scan app** if you
prefer; if it stopped the install, **Try again** on the app's screen asks again without downloading anything. Before
installing, your save is copied to the backups folder. By hand:

Download the new APK from [Releases](../../releases/latest) and open it: it installs over the app you have. Your saves,
settings, layout and game folder stay. If the app then says the library is from another version, build it again (gear,
**System**, **Game code**, **Build the game code**). Each version's notes say whether the library stays valid.

## Settings

Tap the gear on the screen to open the settings. A long press on it opens the layout editor. The settings have six
sections, in the column at the left: **Controls**, **Graphics & Audio**, **Gameplay**, **Multiplayer**, **Mods & Cheats**
and **System**, with **Credits & Licenses** under them. A row with an arrow opens a page with the rest (**Screen and HUD**,
**Comforts**, **Your game**...). The **?** at a row's right says what it does. Change what you like and tap **Save**. A
few options say they need a restart, which **Save and restart** does for you. Only what your version has is shown.

- **3D resolution:** 100% is your phone's own. Lower is lighter on the phone.
- **Frame rate limit:** 15 to 240. 30 is the console's, heats the phone less and saves battery.
- **Low-end mode:** **Off**, **On**, **Toaster** or **Brick**. It turns the screen filters off, the bloom too. You can
  still change each of its options afterwards.
- **Mipmaps** (on as it comes): far textures drawn from the smaller copies of them the game keeps, as the console draws
  them, so far ground, walls and grass don't shimmer when the camera moves. Off: every texture at its full size, as
  before.
- **Single-screen mode**, **HUD size**, **Text outline**, the **Hunting aids** and the **FPS counter** are in **Graphics &
  Audio**, **Screen and HUD**. The comforts and **End the wait (held)** are in **Gameplay**.

## Import your save

1. Copy your save to the device, for example into `Download`: from Azahar or Citra, the folder **Open Save Data Location**
   opens (right-click the game), or the emulator's whole user folder, the one with `sdmc` in it; or a Checkpoint or JKSM
   backup.
2. In the app: gear, **System**, **Your game**, **Import save**, **Choose a folder**, and pick it.

The save it replaces is kept in `save_backups`. **Export save** writes yours in the emulators' own layout.

XX 1.4 in English, XX 1.4 in Spanish and XX 1.0 read the same save. A Generations save is another game's: it can't go to
XX or to the MHGU port.

**Save from the GU port** brings your hunters from the MHGU port (its **Export save**) to XX. **Save for the GU port**
makes a copy of your XX save that the MHGU port's **Import save** takes. Your XX save doesn't change. What only one of
the two games has (downloaded event quests, for one) is left out.

**Save folder** (gear, **System**, **Your game**) keeps your save in a folder of your choice, where a sync app can keep it
the same as one in the cloud. Play on one device at a time, and save before you switch.

## Mods and cheats

Gear, **Mods & Cheats**. Mods go in your game folder's `mods` (each with a `romfs` folder, an `exefs` folder or both, or the
emulators' layout with the game's title folder), in the load order you choose. Mods that change the same files are shown.
A mod with an `exefs` folder changes the game's code, so your code library has to be made with it. Cheats are in Azahar's
format (**Add cheats**), for your version. HD texture packs made for Azahar go in your game folder's `textures`.

## Playing together

The game's local play (its Hub: in XX from a village's **Connect**, in Generations from the World Map's **Hub**) goes over
the internet through a hub or a network room. Everyone needs the same game and version: XX 1.4 in English with XX 1.4 in
English, XX 1.4 in Spanish with XX 1.4 in Spanish, XX 1.0 with XX 1.0, Generations with Generations.

1. Gear, **Multiplayer**: choose a **Nickname**.
2. **Hubs** (no address to type, no port to open): one player taps **Create a hub**, the others **Join a hub** and tap it.
   A hub server lists them and carries the players, and everyone uses the same one. The app comes with
   `meoli.viewdns.net`, a community server run by Klark231 (not by this project); **Join a hub**, **Hub server** picks
   another (**Custom...**: a name or IP, and `:port` if it isn't 39510) or none. MHGU's community server only lists
   MHGU's hubs. Phones and PCs play in the same hubs.
3. **Rooms** (also Azahar's): one player taps **Host a room**. On the same Wi-Fi the others find it with **Search this
   Wi-Fi**. Over the internet, that player forwards the room's port on their router, and the others type its address in
   **Room address** and tap **Join the room**.
4. In the game: in XX, a village's **Connect** on the touch screen; in Generations, the World Map's **Hub**, then
   **Multiplayer**. Under Local Play, one player picks **Create Hub** and the others **Search Hubs** and that hub. The
   Spanish patch calls them **Conectar**, **Crear** and **Buscar sala de reun.**
5. Quests: the host takes one at the counter (the Wycademy Gal). The others join it at the **Quest Board**, a few steps to
   her left, then go on to the Departure Gate, further left past the Item Box, and pick **Ready to Depart** there. The
   host departs at the gate (**Depart on Quest**) and everyone arrives together. The quest's end and its rewards come to
   everyone.

The room's chat is on the same page, and its messages show over the game for a few seconds. The game's own chat works
too. **Wait for a player who stalls** keeps the others' games together when one phone stalls for a moment. The first time
you play online a notice says which server the app connects to: like any server on the internet, it sees your IP address.

### Online options

As in the MHGU port:

- **Monster health** (gear, **Gameplay**): the large monsters' health in Hub quests, by the number of hunters, from 1 to
  4. When you join a hub, the host's values are used.
- **Sync small monsters** (gear, **Multiplayer**, **In the hub**, on by default): small monsters are the same for every
  player. It is experimental: they may stop attacking.
- **Village quests in Hub** (gear, **Multiplayer**, **In the hub**, on by default): at the Hub's quest counter, **L** or
  **R** while you choose a quest shows the Village quests your save has unlocked, to play them with others. Their
  monsters' health has a row of its own in **Monster health** (x2.00 as it comes).

Played during development: a whole quest of two in each version, from the hub to the rewards and back, on two phones and
on a phone with a PC; two PCs in one hub; the monsters' health by hunter count, the small monsters synced and Village
quests in the Hub (posted, joined at the Quest Board, played and back to the Hub), on two phones and on two PCs.

### Playing with the MHGU port

XX 1.4 players (in English or in Spanish) can play with players of the
[MHGU port](https://github.com/khorne-hub/gu-native) (Monster Hunter Generations Ultimate 1.4.0, its version 1.0.2.6 or
newer, phones and PCs) in the same hubs:

1. Gear, **Multiplayer**, **Play with MHGU players** on, then start the game again. The MHGU players turn on **Play with
   MHXX players** in their **Multiplayer** and start again too. It comes off.
2. On the same Wi-Fi the hubs meet with no hub server. Over the internet everyone needs the same hub server, and it must
   host crossplay hubs: the one the app comes with, `meoli.viewdns.net`, hosts them, and the MHGU app uses it for
   crossplay too while its **Hub server** is left as it comes. A server that doesn't host them (MHGU's community server,
   for one) makes a note under **Play with MHGU players** say so: choose one that does (**Custom...**, the same on both
   games). With **Hub server** on **Off: no hub server**, the hubs stay on the same Wi-Fi.
3. In the game, as in step 4 above: one player picks **Create Hub**, the others **Search Hubs** and that hub. The host can
   be on either game.
4. Quests as in step 5 above: the host posts one, the others join it at the Quest Board and pick **Ready to Depart**, and
   the host departs.

While it is on, those hubs go through the crossplay link: players who have it off (and the rooms) don't see them, and you
don't see theirs; turn it off to play with them again. **Monster health**, **Sync small monsters** and **Village quests in
Hub** are off (greyed in the menu), as the MHGU players' game has none of them in those hubs. XX 1.0 and Generations don't
play with MHGU.

Played during development: MHGU and MHXX together on PCs, through a hub server and on the same network with no server
(hubs, whole quests with carving and rewards, groups of 3 and 4, players who leave or whose game stops), and on phones (an
MHGU phone in a PC's MHXX hub, through a server and on the same Wi-Fi; an MHXX phone in a PC's hub).

- **Invite from the chat:** the chat's options (its gear) have **Invite to this room**, and your friends join with one
  tap (**Join this room** shows only on lines of this game). The chat window is sized from either bottom corner, each
  one a thumb's size
- **A question about mods before going online** (gear, **Multiplayer**, **Warn about mods**, on by default): once a
  session, before you join or host a room or a hub, it names the mods and cheats you have on, since the other hunters
  see what they change: **Turn off the cheats and go on**, **Go on with them** or **Cancel**; with **Play with MHGU players** it comes before the hub server is asked. It never stops you
  from playing online
- **Public rooms and hubs** (1.2): every room and hub of this game, not only 40, with **Search** (part of a room's name
  or of its host's), **Show** (with a free place, without a password) and pages of 10 (**<** and **>**, or left and
  right on a controller). The public rooms come from a community lobby, `http://88.198.47.46:5000`, run by players
  (not by this project): only this game's are listed, of the version you play
- **Chat with MHGU players** (1.2): in a crossplay hub, with **Room chat** on, the **Room** tab talks to everyone in
  the hub, the MHGU players too (their **Hub** tab). The host passes the lines on: with a host on 1.1 or older they
  don't get through

## If something goes wrong

| Problem | What to do |
|---|---|
| The app says the folder has no game, or another game | The folder needs XX for Japan with its 1.4 update, or Generations for the USA, decrypted |
| XX starts in Japanese | The folder has no 1.4 update with a translation: put the update with your translation beside the game |
| "App not installed" | A copy signed with another key is installed: export your save, uninstall that copy, install the official APK and import the save |
| The library is from another version | Build it again: gear, **System**, **Game code**, **Build the game code** |
| The game closes at start after a change of mods | A mod with an `exefs` folder needs the code library made with it. On the error screen, **Back to the mods of the last start** puts the mods back as they were |
| The game closes with an error | The error screen has **Share log**: attach the log to an [issue](../../issues) with your phone's model, or ask in the [Discord](https://discord.gg/sk5xEjEMwF). Don't attach game files |
| It runs slowly or the phone gets hot | A lower **Frame rate limit** or **3D resolution**, **Low-end mode**, or the filters, effects and grass off |

## PC (Windows)

The same game folder plays on a Windows PC: `MHXX.exe` runs the same versions natively, with the same runtime, settings
and features as the app, and what a PC adds: keyboard and mouse, any window size, high frame rates and Discord.

The download, `MHXX-PC-<version>.zip`, has the program only. The game code of your version (`mhxx_<version>.dll` and
`mhxx_<version>.id`) is made once from your own copy, by the program itself ([PC step 3](#pc-step-3-build-the-game-code)).
Nothing else is needed: no Python or compiler of your own.

### What it does on PC

Everything the app has (above), with the PC's own:

- **Keyboard and mouse:** WASD moves, the mouse turns the camera, left click is X and F is A. Every key can be changed, up
  to three per button, mouse buttons included. **F2** lists your controls over the game. See [PC controls](#pc-controls)
- **The Hunter Arts on Z, X and C,** each one's button showing when it is charged. The kick is on **T** (ZR) and the
  target camera on **Tab** (ZL). A tap on **Alt** (or a click of the right stick) locks onto the monster
- **The item bar** on the mouse wheel, and the touch screen's item shortcuts on **1** to **4**
- **After a quest:** hold **Tab** and **T** (ZL and ZR) to end the wait
- **Type with your keyboard:** your hunter's name and the game's other texts open the program's keyboard panel. Type the
  text, and Enter confirms
- **The touch screen beside the game** (the PC's default), under it, in a corner or in a window of its own, with the mouse
  as your finger; or single-screen mode, as in the app. **M** shows the touch screen for what still needs a finger
- **Any window:** a borderless full screen at your screen's resolution by default, a window of any size, or exclusive full
  screen. **F11** or **Alt+Enter** switches. The picture takes the window's shape at once
- **Frame rate:** limits up to 240, or **No limit**, with **VSync** on or off. The game keeps its normal speed at any frame
  rate. **Show FPS and PC stats** shows the frame rate, and with **Full** the GPU's and the CPU's use
- **The picture options of the app,** with an **Upscale filter** for the scaled picture (Smooth, Sharp pixels, Nearest or
  FSR 1), **HDR output** on a screen with Windows' HDR on, and **GPU** on a PC with two graphics cards
- **A controller:** connect it and play. START and SELECT together open the settings. The menus can show your controller's
  buttons (**Button icons**)
- **Discord:** with the Discord app open on the same PC, your profile shows what you are doing: the menus, the town (the
  Hunters Hub, Bherna, Kokoto, Pokke, Yukumo) or the quest's map. **F1**, **Multiplayer**, **Discord** turns it off
- **Saves, mods, cheats, event quests, hubs and chat** as in the app, from the same **F1** menu, and so do **Save from the
  GU port** and **Save for the GU port**. A PC and a phone play together in one hub
- If the game closes because of an error, a window says what happened and opens the log's folder. The game stops while
  its window is minimized (**F1**, **System**, **Pause in the background**)
- **1.1's options on PC too:** SGSR 1 in the **Upscale filter**, the 3D resolution up to 200 % (at your own risk: more
  GPU, a hotter PC), the **Vignette**, the **FPS counter size**, **Weapon tree: show what's ahead**, the question about
  mods, **Invite to this room**, and button picture sets by name (several files at once). The heat limit, the save's
  backups and the visible folder are Android's
- **1.2 on PC too:** the **Item wheel** (G and the mouse), **Import from another game** for control profiles,
  **Use khorne-ports (sync)** in **Save folder** (Google Drive for desktop's My Drive, OneDrive, Dropbox or a folder you
  choose), the public rooms' and hubs' search and pages, and the update from the game (**F1**, **System**, **Check
  now**): see [the PC's update](#update-or-uninstall-the-pc-version)

### What you need on PC

- **Windows 10 or 11,** 64-bit.
- **A graphics card with Vulkan,** with its driver up to date.
- **8 GB of RAM** recommended.
- **Free space:** about 2 GB more than your game while the game code is made (about 300 MB stays, the tools, which can
  be deleted afterwards), about 270 MB for each version's game code, and about 200 MB for the program and its caches.
- **An internet connection** the first time the game code is made: its tools take about 90 MB.
- **Your own copy of the game, decrypted,** the same files as for the app: XX for Japan (`.3ds` or `.cci`) with its 1.4
  update with your translation (`.cia`) beside it, or Generations for the USA (`.3ds` or `.cci`).

### PC setup

You do this once for each version.

#### PC step 1: Put your game in a folder

Your game in a folder of its own, for example `C:\MHXX`, with XX's 1.4 update beside it. One game per folder: Generations
goes in another folder. If you also play MH4U or MH3U on this PC, their folders and programs stay apart: each program
makes and reads its own game code.

#### PC step 2: Install it

There is no installer: the program is a folder.

1. Unzip all of `MHXX-PC-<version>.zip` into a folder of your own, such as `C:\Games` (from inside the zip `MHXX.exe`
   doesn't start). Not into Program Files: the program keeps its settings, caches, log and the tools that make the game
   code in its own folder, and Windows doesn't let it write there.
2. Open `MHXX.exe`. Windows may say it doesn't know the program, because it isn't signed: **More info**, **Run anyway**.
3. The first time, a screen asks for your game folder: **Choose folder**, and pick it. The program checks it, says which
   version it found, and says exactly what is missing if something is wrong. It remembers the folder.

#### PC step 3: Build the game code

The program has no game code in it, so it makes yours from your own copy, once for each version, on your PC. Nothing is
sent anywhere.

When your folder has the game but not the game code of its version, the screen says that `mhxx_<version>.dll` is
missing: press **Build the game code on this PC**, then **Build**.

- The first time it downloads its tools, about 90 MB: Python from python.org and Zig, a C compiler, from PyPI, or from
  ziglang.org when PyPI can't be reached. Both are free software, checked against their SHA-256 before they are used, and
  nothing of the game is ever downloaded.
- It needs about 2 GB free on the disk where `MHXX.exe` is while it works. When it ends only the tools stay (about
  300 MB, in the `builder` folder beside `MHXX.exe`), and **Delete the tools** removes them too.
- It takes about 15 to 60 minutes, depending on the PC. It uses all the processor's cores but one, at low priority, so
  you can use the PC meanwhile.
- **Cancel** stops it, and so does closing the window or restarting the PC: what it did is kept, and **Go on** continues
  from there. **Start over** forgets a build half done and starts from the beginning.

When it says the game code is ready, your folder has two new files, for example `mhxx_xx_jpn_v140.dll` and
`mhxx_xx_jpn_v140.id` for XX 1.4, and **Play** starts the game. **These files are made from your game: keep them for
yourself and don't share them.**

The zip holds one folder with the program's files and nothing of the game: `MHXX.exe` and `SDL3.dll`; `zigcc.exe` and
`builder_tools.zip`, what the builder uses; `code_library_id.txt`, the id of the game code this version of the program
needs for each version of the game (your folder's `.id` must say the same); `licenses`; and `README.txt`, a short guide.

### PC controls

- **Keyboard and mouse** (the same keys as MHGU for PC): WASD moves, left Ctrl walks, I, J, K, L turn the camera. Left
  click or R is X; F or the right click is A (the right click only with the weapon out, in a menu or a talk); Space is B;
  E or the middle button is Y (sheathe, use an item); Q is L, left Shift is R (run, guard, aim); Tab and T are ZL and ZR
  (the target camera and the kick); Enter is START, Backspace SELECT, and the arrows are the D-pad. Z, X and C are the
  Hunter Arts. M (or right Ctrl) shows or hides the touch screen. A tap on Alt locks onto the monster (Alt+Tab doesn't).
  The mouse wheel steps the item bar. Click the window to turn the camera with the mouse; Esc lets the mouse go.
- **The program's own keys:** **F1** the settings, **F2** the list of the controls, **F11** or **Alt+Enter** full screen
  or a window, **1** to **4** the item shortcuts of a quest's touch screen, **G** the town's Gestures. In the game's menus
  and talks, **W A S D** are the D-pad.
- **Every key can be changed,** up to three per button, mouse buttons included: **F1**, **Controls**, **Keyboard and
  mouse**, **Keybinds**. The mouse's axes can be inverted there too.
- **The touch screen:** a click on it is a tap.
- **The settings menu (F1)** works with the mouse, the keyboard (the arrows, Enter, Esc, Tab and Page Up/Down change the
  section, Ctrl+S saves) or a controller.
- **Controller:** connect it and play. START and SELECT together open the settings. If the game doesn't read yours well:
  **Controls**, **Controller**, **Map a controller**.

### PC saves

Your saves are in `%APPDATA%\MHXX` (type it in File Explorer's address bar): XX's and Generations' side by side, apart
from MH4U for PC's and MH3U for PC's, so a new version unzipped elsewhere finds them. **F1**, **System**, **Your game**:
**Import save**, **Export save**, **Save folder**, **Save from the GU port** and **Save for the GU port** (nothing is
overwritten without asking: the save that doesn't go on is kept in `%APPDATA%\MHXX\save_backups`).

### Where things are kept on PC

| What | Where |
|---|---|
| Settings, the folder you chose, the log | Beside `MHXX.exe`: `mh4u-app.ini`, `game_folder.txt`, `log.txt` (the sessions before: `log_prev.txt`, `log_prev2.txt`) |
| The game's small files, the game's own settings, cheats, mods | Beside `MHXX.exe`: `game`, `user` (`mh4u.ini`, `cheats`, `load/mods`) |
| The shader cache | `%LOCALAPPDATA%\MHXX\cache` |
| The tools that make the game code, and their log | Beside `MHXX.exe`: `builder`, `builder_log.txt` |
| Your saves | `%APPDATA%\MHXX` (or the folder you chose in **Save folder**) |
| Copies of the saves a change replaced | `%APPDATA%\MHXX\save_backups` |
| Your game, the game code, mods and HD packs | Your game folder: `mhxx_<version>.dll` and `.id`, `mods`, `textures` |

### Update or uninstall the PC version

From 1.2 the PC version updates itself too: the new version's card at the start, or **F1**, **System**, **Check now**.
**Update** downloads its zip from this page's Releases and checks its SHA-256; then the game closes, `MHXX-updater.exe`
puts the new files in (never your saves, settings, mods or game code; if anything fails, everything is put back) and
the game opens again. By hand:

**Update:** unzip the new version into a new folder and open its `MHXX.exe`. Your saves are in `%APPDATA%\MHXX` and are
found by themselves. If it says the game code is from another version, press **Build the game code on this PC**.

**Uninstall:** delete the program's folder, the one with `MHXX.exe`. Your saves stay in `%APPDATA%\MHXX`, and the shader
cache in `%LOCALAPPDATA%\MHXX`: delete those too only if you want them gone (keep a copy of the saves first). Nothing else
is installed.

### If something goes wrong on PC

| Problem | What to do |
|---|---|
| "SDL3.dll was not found" | Unzip the whole zip into a folder first: `MHXX.exe` doesn't start from inside the zip |
| The folder has another game | This program runs XX for Japan (with its 1.4 update) and Generations for the USA, one game per folder |
| The game's code library isn't in the folder | The download doesn't include it: press **Build the game code on this PC** on that screen |
| The code library is for another version | It was made for another version of the program: press **Build the game code on this PC**, and it is made again |
| It closes at the start, or the window stays black | Update your graphics card's driver |
| The mouse doesn't turn the camera | Click the window first. Esc lets the mouse go |
| Nobody can join the hub you host | Windows Firewall asks the first time whether MHXX may use the network: allow it |

If the game closes because of an error, a window says so. **Open the log folder** opens the folder with `log.txt`. Attach
it to an [issue](../../issues) with your PC's processor and graphics card, or ask in the
[Discord](https://discord.gg/sk5xEjEMwF). Don't attach game files.

## Building the app

For developers; players only need the APK or the PC zip from Releases. On Windows (Git Bash), Linux or macOS, with the
Android SDK (platform 35) and NDK 27.0.12077973, CMake 3.25 or newer, Ninja, Python 3.10 or newer and a JDK 17:

```
sh scripts/build_sdl3.sh    # SDL 3.4.18 from its release, once
sh scripts/build_apk.sh     # libmain.so, the hook libraries, the on-phone builder's launchers and tools, then Gradle
```

`scripts/android_env.sh` says where each tool is looked for. Sign with your own key in `android/keystore.properties` and
`android/mhxx.keystore`; without them you get a debug APK. `app_native/` is the app (SDL3 and Dear ImGui), `android/` its
Android side, `app_native/pc/` the PC's, and `mhxn/` the runtime and the recompiler (see [mhxn/README.md](mhxn/README.md)).

The PC version, in Git Bash on Windows, with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) 20241217 for
x86_64 with the UCRT, CMake 3.25 or newer, Ninja and Python 3.10 or newer:

```
LLVM_MINGW=C:/llvm-mingw-20241217-ucrt-x86_64 bash scripts/build_pc.sh            # build/pc/MHXX, as a player unpacks it
LLVM_MINGW=C:/llvm-mingw-20241217-ucrt-x86_64 PACK=1 bash scripts/build_pc.sh     # and the release's zip with its .sha256
```

It builds SDL 3.4.18 for Windows from its release the first time.

The game's code library for the app can also be made on a computer, from your own copy (Python 3.10 or newer; on Windows
`--fetch-compiler` downloads llvm-mingw, elsewhere clang or Zig's C compiler is used). For XX 1.4, give it the update and
the game:

```
python mhxn/tools/build_game.py --dump <your 1.4 update .cia> --romfs <your XX .3ds> --native --android --fetch-compiler --out build/game
```

For Generations, `--dump <your Generations .cci>` alone. It writes `libmh4u_code_native.so` and its `.id` under
`build/game/recomp/android/`. Copy both into your game folder on the phone with the version's own name, for example
`libmhxx_xx_jpn_v140.so` and `libmhxx_xx_jpn_v140.id`. The names: `xx_jpn_v140` (XX 1.4 in English), `xx_jpn_v140_es`
(XX 1.4 in Spanish), `xx_jpn_v100` (XX 1.0) and `gen_usa_v100` (Generations). For the Spanish patch add
`--game-version xx_jpn_v140_es`.

## Legal

This project is not affiliated with, endorsed by or sponsored by the Great C or the Great N. Monster Hunter is a trademark of
the Great C.

This repository and its releases contain no game code, game data, ROMs, patches or keys. Use it only with a copy of the
game you own. Requests for game files, patches, keys or ready-made code libraries (`libmhxx_*.so`, `mhxx_*.dll`) will be
closed.

Rights holders: please open an issue to get in touch.

## Credits

- The game's recompiler and the native runtime come from [MH4UltimateDC](https://github.com/CompaLarios18/MH4UltimateDC)
  by CompaLarios18 and its contributors.
- Parts of the runtime are derived from [Azahar](https://github.com/azahar-emu/azahar) and Citra.
- MHXX + Generations for Android and PC is made from [MH3U for Android and PC](https://github.com/khorne-hub/3u-native),
  [MH4U for Android and PC](https://github.com/khorne-hub/4u-native) and
  [MHGU for Android and PC](https://github.com/khorne-hub/gu-native), by the same author.
- Contributed to development:
  - tabarong
  - Klark231
- XX community English translation: dasding, Crosshex.
- Default hub server: meoli.viewdns.net, by Klark231.
- Includes Heavenfall's single-screen arrangement, by popzol and BlitzWOLF (GPL-3.0).
- The app's builder, which makes the game's code on the phone, downloads Python ([python.org](https://www.python.org), PSF
  License) and [Zig](https://ziglang.org) (MIT; with LLVM, Apache 2.0 with LLVM exceptions) the first time it runs; their
  licenses are in the app's **Licenses** too.
- The libraries this project uses, with their licenses, are listed in [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). Their
  licenses are also in the app: gear, **Credits & Licenses**, **Licenses**.

## Official downloads

MHXX + Generations for Android and PC is free. The only official downloads are the links khorne-hub gives, starting with
this repository's [Releases](https://github.com/khorne-hub/xx-native/releases). If you got it anywhere else, paid for it,
or your copy came with ads, it is not the official one. In the app, the GitHub button at the top of the settings menu,
beside **Save**, opens this page in your browser, and the Discord button beside it the community's
[Discord](https://discord.gg/sk5xEjEMwF).

Every official APK is signed with the same key, MHXX's own. Its certificate's SHA-256 fingerprint is:

```
DC:B9:07:AD:8E:52:21:1A:86:96:61:37:13:E4:08:AD:7E:9B:99:A2:48:1B:B8:42:4E:9E:6C:E7:36:E6:B3:6C
```

To check an APK: `apksigner verify --print-certs MHXX-<version>.apk` (Android SDK build-tools). A copy signed with another
key can't be installed over the official app, and the app says so once when it starts.

The PC version is the zip `MHXX-PC-<version>.zip`, with its SHA-256 beside it in `MHXX-PC-<version>.zip.sha256`. To check
yours, in a Command Prompt: `certutil -hashfile MHXX-PC-<version>.zip SHA256`, and compare it with that file.

The app also tells you when a new version is out. At most once a day it asks GitHub for this repository's latest release
(nothing else is sent, not even the phone's model), and at the next start it tells you. It never downloads or installs
anything without you. Gear, **System**, **Check for updates** turns it off. From 1.2 the official app, and only it (signed
with this key), updates itself: the APK comes only from this repository's Releases, and before installing it checks the
APK's SHA-256 against the release's, its certificate (the fingerprint above), that it is this same app and that it is
newer. A copy signed with another key keeps the notice that opens the release page. The official PC version does the
same with its zip's SHA-256, and `MHXX-updater.exe` puts the new files in.

## License

MHXX + Generations for Android and PC is free software under the [GNU General Public License, version 3](LICENSE) or (at
your option) any later version, like the MH4UltimateDC runtime it builds on. The third-party parts keep their own
licenses.

The code by khorne-hub carries [additional terms](ADDITIONAL-TERMS), which section 7 of the GPL allows. Whoever shares the
app, changed or not, must:

- keep the author's credits: the ones the app shows when it opens, its **Credits & Licenses** page, and this file's
  **Credits** and **License** sections;
- mark a changed version as changed, and not present it as the official one;
- give, with the app, its license and its complete source code, as the GPL requires.
