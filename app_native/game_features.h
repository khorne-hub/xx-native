// What of the app's own work over the game's code each game has. The frame rate above the game's 30, the widescreen
// (and wide_render), the HUD at the screen's edges, the kick / target / skip buttons, the single screen and the app's
// own cheats (assets/cheats/comer_rapido.txt) were made over the addresses of the game this app came from (the hooks'
// tunables, the port map, the cheats' codes): Monster Hunter XX and Generations get each one as its own addresses exist
// (the frame rate, the widescreen, the single screen, the HUD at the edges and the kick and target buttons so far, in
// all three versions). For the rest the app
// writes none of them into a new mh4u.ini (first_run.cpp: fps 30, widescreen off, wide_render 0, hud_edges 0, no
// buttons, single_screen off), adds no cheats of its own (content.cpp), and the settings show their rows greyed with
// "Not yet for this game" (settings_panel.cpp). Turn one on below, by the game's version, once its addresses exist (the
// frame rate is on for the three: 60 as the app comes, Low-end mode's caps).
//
// By version, not by program id: XX 1.0 and 1.4 share theirs (0004000000197100) but each has its own code, addresses
// and code library (mhxn config/xx and config/xx10, whose hook points are carried from 1.4's with tools/version_map.py
// tables): a feature is on for a version only once that version's library has what it needs.
#pragma once

#include <string_view>

#include "game_versions.h"  // (the versions: XX 1.4, XX 1.0, Generations 1.0, each its own code library and room id)

struct GameFeatures {
    bool fps = false;            // mh4u.ini fps above 30 (60 as the app comes; Low-end mode's caps)
    bool widescreen = false;     // widescreen (match as the app comes) and wide_render
    bool hud_edges = false;      // hud_edges (on a wide picture)
    bool buttons = false;        // kick, target and skip (ZR / ZL)
    bool skip = false;           // (with buttons) skip: a tap on the touch screen's Skip once a quest is complete, which
                                 // MH4U has; XX and Generations have none (mhxn docs/research/mhxx-buttons.md): their
                                 // end of the wait is skip_end's
    bool single_screen = false;  // single_screen (the touch screen's menus on the top screen)
    bool app_cheats = false;     // the app's own cheats, off, in the game's cheats file
    bool crossplay = false;      // (1.0.2.6) Play with MHGU players ([Network] Crossplay, xplay_app.h): the crossplay hubs'
                                 // hook points (mhxn config/xx/hooks.txt, port/src/xx_xplay.cpp): XX 1.4 only
    bool game_language = false;  // the game's texts in a language of the player's ([Game] Language, --game-language):
                                 // Generations (English, Spanish, French, German, Italian); XX's are its own or a patch's
};

// The games this app runs (Game.java): Monster Hunter XX (Japan) and Monster Hunter Generations (USA)
constexpr unsigned long long kTitleXX = 0x0004000000197100ull;
constexpr unsigned long long kTitleGen = 0x0004000000187000ull;

// `key`: a version's (GameVersion::key, as content_version() gives it); null or another one: none of them
constexpr GameFeatures game_features_of(const char* key) {
    GameFeatures f;
    const std::string_view k = key != nullptr ? key : "";
    if (k == "xx_jpn_v140" || k == "xx_jpn_v140_es") {  // (the Spanish patch's 1.4: 1.4's tables, mhxn config/xx)
        // the frame rate: sMain::updateFrameTiming's hook point and the per-update fixes (mhxn config/xx/hooks.txt,
        // docs/research/mhxx-60fps.md; the patch's own fixed 60 is undone by @sMain::updateFrameTiming.cap); the
        // widescreen: the cameras, the scene and the 2D (docs/research/mhxx-widescreen.md)
        f.fps = true;
        f.widescreen = true;
        f.single_screen = true;  // (the touch screen's menus over the top one: mhxn port/src/mhxx_single.inc)
        // the HUD's parts at the picture's edges, sized, moved and hidden (hud_edges, hud_size, hud_<part>): mhxn
        // port/src/mhxx_hud.inc, on the widescreen's 2D draw (no hook point of its own)
        f.hud_edges = true;
        // the kick (the touch screen's Kick) and the target camera (the cycle of the game's own ZL/ZR Type 4 ZR) on the
        // app's ZR and ZL: mhxn port/src/xx_buttons.cpp, docs/research/mhxx-buttons.md (no hook point)
        f.buttons = true;
        // the hubs with MHGU's players: the P2P-library wrapper's xt: hook points of 1.4 (mhxn config/xx/hooks.txt,
        // port/src/xx_xplay.cpp); MHGU is 1.4's game, so only 1.4 plays with it
        f.crossplay = true;
    } else if (k == "xx_jpn_v100") {
        f.fps = true;  // (as 1.4's: config/xx10/hooks.txt)
        f.widescreen = true;
        f.single_screen = true;
        f.hud_edges = true;  // (as 1.4's: the same GUI files)
        f.buttons = true;  // (as 1.4's, its own addresses: xx_buttons.cpp)
    } else if (k == "gen_usa_v100") {
        f.fps = true;  // (config/gen/hooks.txt)
        f.widescreen = true;
        f.single_screen = true;
        f.hud_edges = true;  // (as XX's: the same GUI files, in its language's folder)
        // (its own addresses in xx_buttons.cpp: seen in a Hub quest with a new game's hunter, the kick the touch
        // screen's own, the hunter's action 0x0032, and ZL+ZR ending both waits after the quest)
        f.buttons = true;
    }
    // (the game's own texts: Generations takes the console's language for a new save, and the runtime's hook points
    // nn::cfg::GetRegionLanguage and sGameControl::readSave give it the one chosen past its region's check and over its
    // save's, mhxn port/src/hooks.cpp; its library needs those hook points)
    f.game_language = k == "gen_usa_v100";
    return f;
}

unsigned long long content_title();  // (content.h: the game of this run, from its game folder)
const GameVersion* content_version();  // (content.h: its version, game_versions.h; null when none of this app's)
// This run's version, XX 1.4's until a game folder says otherwise (the network rooms' game id and name)
inline const GameVersion& game_version() {
    const GameVersion* v = content_version();
    return v != nullptr ? *v : kGameVersions[0];
}
// The game running's version's (content_set_game has run: before the first start's mh4u.ini and the settings)
inline GameFeatures game_features() {
    const GameVersion* v = content_version();
    return game_features_of(v != nullptr ? v->key : nullptr);
}
// The game running's name and short name, as Game.java's NAME and SHORT (XX's until a game folder says otherwise)
inline const char* game_name() { return content_title() == kTitleGen ? "Monster Hunter Generations" : "Monster Hunter XX"; }
inline const char* game_short() { return content_title() == kTitleGen ? "MHGen" : "MHXX"; }
