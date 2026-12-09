// MHXX for PC: the games this program runs, in one place. The PC program around it (pc/*.cpp) is the MH4U port's and the
// MH3U port's, the same files in the three ports; what belongs to these games is here: the program's name (MHXX.exe, its
// windows, its folders in %APPDATA% and %LOCALAPPDATA%, which must not be MH4U for PC's or MH3U for PC's), the games'
// program ids, their versions and each one's code library (game_versions.h: XX 1.4 with the English or the Spanish
// patch, XX 1.0, Generations 1.0, as the Android app runs them), the saves' places and which of the ports' features these
// games have (game_features.h).
#pragma once

#include <string>

#include "../game_versions.h"  // (the four versions, each with its own code library: mhxn config/versions.json)

// The program's name: MHXX.exe, its windows' titles, %APPDATA%\MHXX (the saves) and %LOCALAPPDATA%\MHXX (the pipeline cache)
#define PC_GAME "MHXX"
// The games' whole name (Discord's text, the guides)
#define PC_GAME_TITLE "Monster Hunter XX / Generations"
// The code library each player makes from their own game, one per version (mhxn tools/build_game.py --pc --game-version
// KEY, PC_LIBRARY there): mhxx_<key>.dll and its id file beside it, mhxx_<key>.id (pc_game_library). In the texts that
// don't know the version yet:
#define PC_GAME_LIBRARY "mhxx_<version>.dll"
#define PC_GAME_LIBRARY_ID "mhxx_<version>.id"
// The project's repository on GitHub, its guide and its releases (the update notice asks its latest release): this app's,
// the same as Android's (settings_panel.cpp OFFICIAL_PAGE, Notices.java REPO). Until its first release the notice finds
// none and says nothing
#define PC_GAME_REPO "xx-native"

// The games' program ids' low words (the high word is 00040000 for a game, 0004000E for an update): Monster Hunter XX
// (Japan, 0004000000197100: the game v1.0, or with its update v1.4) and Monster Hunter Generations (USA,
// 0004000000187000). Neither needs an update: XX without one runs as 1.0 (game_versions.h, Game.java's NEEDS_UPDATE).
constexpr unsigned long long kPcGameTitles[] = {0x00197100ull, 0x00187000ull};
constexpr const char* kPcGameProgram = "0004000000197100";        // (XX: the one the texts name first)
constexpr const char* kPcGameUpdateProgram = "0004000E00197100";  // (XX's update, 1.4)
constexpr bool kPcGameHasUpdate = false;
// The games' saves, as the console keeps them: the game's extra data extdata/00000000/<ext>/user/system (and
// system_backup, the game's own second copy), the three hunters inside system; a system file of another size isn't that
// game's (Game.java's Profile). JKSM and Checkpoint name a title's backups by its id ("0x01971 ...") or its name.
struct PcSaveGame {
    const char* title;   // the program id's low word as the save places name it (lower case)
    const char* ext;     // its extra data's folder
    const char* jksm;    // a backup tool's folder for it starts with this
    const char* name;    // "Monster Hunter XX"
    const char* short_name;  // "MHXX"
    unsigned long long system_size;
};
constexpr PcSaveGame kPcSaveGames[] = {
    {"00197100", "00001971", "0x01971", "Monster Hunter XX", "MHXX", 4726152},
    {"00187000", "00001870", "0x01870", "Monster Hunter Generations", "MHGen", 4000815},
};
// The MHGU port's save (its system file, 5159100 bytes): Settings, System, Your game, Save from the GU port converts it
constexpr unsigned long long kPcGuSaveSize = 5159100;
// The RomFS's top folders (XX's: arc/, table/, sound/, the modules...; Generations' also loc/ and one per language): a
// mod's loose game folders are found by them
constexpr const char* kPcGameRomfsTop[] = {"arc",  "table", "sound", "movie", "system", "loc", "eng",
                                           "fre",  "ger",   "ita",   "spa",   "modules_MasterRelease",
                                           "modules_MasterRelease_US"};

// The ports' features that read or call the game (mhxn port/src: widescreen and the HUD at the edges, one screen, quick
// items, the hunting aids, the weapon tree, gathering, Discord's places), as these games have them. The four versions
// have the same ones so far (game_features.h: the frame rate, the widescreen, the single screen, the HUD at the edges and
// the kick and target buttons in all of them); one a version lacks would be its game_features() row.
constexpr bool kPcGameWidescreen = true;     // the top screen drawn wider than 400x240 (the PC's HUD anchor needs it):
                                             // mhxn port/src/mhxx_wide.inc
constexpr bool kPcGamePresence = true;       // where the hunter is (Discord's details: mhxn port/src/xx_game.cpp,
                                             // Presence::Info game 5 XX, 6 Generations)
constexpr bool kPcGameTouchActions = true;   // the touch screen's actions as MH4U's: the town's SELECT list (XX: Gestures,
                                             // Connect, Friends, World Map; Generations: Guild Cards...: town.cpp), the
                                             // quest's item shortcuts panel (keys 1 to 4: xx_game.cpp's items_rect) and
                                             // the item bar's turn (the touch panel's own step: mhxx_items.inc)
constexpr bool kPcGameWeaponTree = true;     // the Smithy's weapon tree (F2's row): point 18 of the parity plan
                                             // (mhxn port/src/weapon_tree_xx.inc)
constexpr bool kPcGamePadActions = true;     // the port's target camera button (ZL: xx_buttons.cpp) and the right stick's
                                             // click locking on (F2 says them so)
constexpr bool kPcGameKick = true;           // the port's kick button (ZR: the touch screen's Kick, xx_buttons.cpp)
constexpr bool kPcGameTownActions = true;    // (the town's actions: with kPcGameTouchActions)
constexpr bool kPcGameItemShortcuts = true;  // (the item shortcuts' keys: with kPcGameTouchActions)
constexpr bool kPcGameItemPouchKey = false;  // (MH3U's Item Pouch panel's key: these games use the item shortcuts')
constexpr bool kPcGameItemBar = true;        // (the item bar's keys, the wheel: with kPcGameTouchActions)

// A program id's low word is one of these games'
constexpr bool pc_game_title(unsigned long long low) {
    for (unsigned long long t : kPcGameTitles)
        if (t == low) return true;
    return false;
}

// (pc_game.cpp) A version's code library in the game folder, mhxx_<key>.dll (PC_GAME_LIBRARY without one), and its id
// file's name
std::string pc_game_library(const GameVersion* version);
std::string pc_game_library_id(const GameVersion* version);
// The id this program wants for a version's library (pc.cmake's MHXX_PC_CODE_IDS: build_game.py --print-id --pc
// --game-version KEY for each version, scripts/build_pc.sh); "" for none of them
const char* pc_game_wanted_id(const GameVersion* version);
// The version whose library this is, by its name (mhxx_<key>.dll), else null
const GameVersion* pc_game_library_version(const std::string& file_name);
// What a game folder's file is, by the title in it (an NCSD's partition 0, a CIA's content 0, as the Android app's
// Dump.describe): "game" (one of these games), "update" (XX's update), "other" (another game; *program says which) or ""
// (not a game)
std::string pc_game_describe(const std::string& path, unsigned long long* program = nullptr);
// The version a folder's game and update run (Game.versionOf): Generations as 1.0, XX as 1.4 with its update (the update's
// stored code tells the English patch's from the Spanish one's, Dump.updateVersion) and as 1.0 without; null when the
// game is none of these
const GameVersion* pc_game_version_of(const std::string& base, const std::string& update);
// The game's small files into `folder` (the home's game/) from the game, and its update for XX 1.4: "" or what went wrong.
// version.txt beside them names the version (content.cpp's content_version_of reads it)
std::string pc_game_prepare(const std::string& base, const std::string& update, const std::string& folder);
// (fix1208) Why a game that runs without an update (XX 1.0, Generations 1.0: `version`) can't run as that version, in the
// player's language, or "": its code is another edition's, its read-only data elsewhere (game_version_ro_address; a
// translation or a code mod never moves it). The Android app's Dump.editionProblem
std::string pc_game_edition_problem(const std::string& base, const GameVersion* version, bool es);
