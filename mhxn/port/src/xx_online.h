// MHXX and Generations: the MHGU port's three options for playing together (its runtime/hle/hpscale.c,
// runtime/hle/villagehub.c and runtime/net/emsync.c), on these games' own code (docs/research/mhxx-online.md):
//  - the large monsters' health by the number of hunters in a Hub quest (monster_hp_1 .. monster_hp_4), and a Village
//    quest's played in the Hub (monster_hp_village); in a hub, the host's values;
//  - the Village quests at the Hub's quest counter, L / R switching its list (village_in_hub);
//  - small monsters synced between the players in an area (sync_small_monsters).
// Off in a crossplay session (MH4N_XPLAY): the games then play as the originals. Nothing of it runs with MH4U's or
// MH3U's library.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

extern "C" {
#include "recomp.h"
}

namespace Port {
class Platform;
}

namespace Port::XxOnline {

/// The options back to their defaults (the MHGU port's: health x1 for 1 to 4 hunters, x2 first for a Village quest in
/// the Hub, Village quests in the Hub on, small monsters synced on), before mh4u.ini is read.
void Reset();
/// mh4u.ini's and the live set's keys of this file (monster_hp_1 .. monster_hp_4, monster_hp_village, village_in_hub,
/// sync_small_monsters; research: xx_online_trace, xx_online_dump, xx_online_hunters). False for any other key. Taken at
/// once (the next frame, the next monster).
bool SetOption(const std::string& key, const std::string& value);
/// Whether the running version does something with that key: false for these keys when its code library lacks the hook
/// points or this file lacks the version's addresses; true for any other key, or with no MHXX or Generations library.
bool Supports(const std::string& key);

/// From InstallMhxx (hooks.cpp), after the hook points are set: which version runs (Xx::Version's number, 0 none), the
/// library's hook points (by name), the platform (the room's messages), the return address the game's functions are
/// called with (port_map.txt's CALL_GAME_RETURN) and the log.
void Install(int version, const RCodeInfo& info, Platform* platform, std::uint32_t call_return,
             void (*log)(const std::string& line), std::vector<std::string>& lines);

/// Once a game frame on the game's thread (sMain::updateFrameTiming, after the frame's update): the hub host's settings
/// told, who runs each area's small monsters, the area's town, the research traces.
void Frame(RCtx* ctx);

// The hook points (config/<folder>/hooks.txt; hooks.cpp's MHXX_HOOKS)
void NandoRow(RCtx* ctx, RFunc original);       // uEnemy::nandoRow: a large monster's health row, scaled
void EmReceive(RCtx* ctx, RFunc original);      // uEnemy::netReceive: a small monster's message dropped
void QuestFilter(RCtx* ctx, RFunc original);    // sQuestSelector::filter (XX): the counter's list, as a village's
void ListStep(RCtx* ctx, RFunc original);       // sQuestSelector::listStep (Generations): the same, its job's step
void Categories(RCtx* ctx, RFunc original);     // sQuestSelector::categories: built as a village's
void CategoryGet(RCtx* ctx, RFunc original);    // sQuestSelector::category (XX): read as a village's
void QuestLookup(RCtx* ctx, RFunc original);    // sQuestSelector::lookup: a posted quest of the other list
void CounterUpdate(RCtx* ctx, RFunc original);  // uUIQuestCounter::update: L / R, and its menus as a village's
void CounterDraw(RCtx* ctx, RFunc original);    // uUIQuestCounter::draw: its menus as a village's

}  // namespace Port::XxOnline
