# mhxn: the runtime and the game's recompiler

This folder comes from the `native` branch of [MH4UltimateDC](https://github.com/CompaLarios18/MH4UltimateDC), by
CompaLarios18 and its contributors, under the GPL-3.0-or-later ([LICENSE](LICENSE)), through MH4U for Android and PC
([4u-native](https://github.com/khorne-hub/4u-native)) and MH3U for Android and PC
([3u-native](https://github.com/khorne-hub/3u-native)). MHXX + Generations for Android and PC builds on it, with its own
changes for Monster Hunter XX and Monster Hunter Generations (their function tables, hook points, port code and the
loader of the games' code modules), under the same licence.

| Path | What |
|---|---|
| `tools/` | The recompiler (`recompile.py`, `recomp/`), `cro.py` (the games' code modules, each recompiled in a fixed slot), `function_table.py` and `build_game.py`, which turns the player's own copy of the game into the game's code library, one per version. `tools/android/phone_build.py` is the app's on-phone builder; `tools/pc_build.py` the PC program's |
| `config/` | The tables the recompiler and the runtime read, one folder per game (`xx` for XX 1.4, `xx10` for XX 1.0, `gen` for Generations): the game's functions, hook points, tunables and the port's addresses (`port_map.txt`), and `versions.json`, the versions it knows. They hold addresses, not game code |
| `native/` | The runtime: the console's kernel and services (with a native loader for the games' code modules), the sound (DSP), the PICA200 GPU on Vulkan, mods, cheats and network rooms. `native/THIRD_PARTY.md` lists every vendored library and every file derived from Azahar, with its licence |
| `port/src/` | The game's hooks (frame rate, widescreen, single-screen mode, HUD, controls, hunting aids, comforts, the Hunter Arts, online options: `xx_*.cpp` and `mhxx_*.inc`) and the code host the recompiled code runs on |
| `port/app/` | Shared app sources (settings, input, rooms) and Dear ImGui |

Left out of this copy: the upstream's research and process documents, its CI, the Python tools' tests, its servers, the
patch of its Azahar-based PC version, the games' class names and vtables (recovered from their code; the build doesn't
read them), and MH4U's PC scripts for the Android library (they ask for MH4U's update). They are in the upstream
repository.

The code libraries `build_game.py` makes are built from the player's own copy of the game: they are never part of this
repository or of the app, and they must not be shared.
