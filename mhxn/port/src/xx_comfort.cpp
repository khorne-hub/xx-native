// MHXX and MH Generations (xx.h): the comforts MH4U's and MH3U's ports give (docs/research/mhxx-comfort.md has how each
// was found, in the three versions), as those ports' options in mh4u.ini:
//
// - supply_box_wait (off: no wait): the quest's supply box takes the next item at once. The box's window
//   (cUIOSupplyBox, object 0 of the uUISupplyBox unit) flies each item taken to the pouch: +0x54 1 while it flies, +0x4c
//   (f32) the frames left, and the box takes nothing until the flight ends (its update, XX v1.4 0x003a5b5c: +0x4c spent,
//   then 0x0092402c and +0x54 = 0). Between two frames a flight under way is given 0 frames left, so the next update
//   ends it the game's way. As the MHGU port's supplybox.c (the same window, the same fields in XX).
// - event_skip (on): A plays the rest of a town's event scene (a uScheduler whose rScheduler's path starts "event\")
//   at once: the scheduler's speed (+0x3c, f32) goes to 30, so everything the scene does on its way and at its end
//   still happens, in order (the MHGU port's evskip.c: uScheduler is the same 0x58 bytes in XX and Generations, +0x34
//   the frame, +0x3c the speed, +0x40 paused, +0x41 looping, +0x54 the rScheduler, its path at + 0x08; the update, XX
//   v1.4 0x001ebe48, adds the unit's delta times the speed).
// - qol_rewards_no_limit: the rewards' lists (uUIResult's states 2 to 5) and the pages after them (the money, the points:
//   8 to 13 and 15, which A leaves) keep their countdown (+0x10c, f32 seconds; 180 a list, 120 a page, 0x00a45de8; at 0 a
//   list takes what is left and goes on, 0x00a3ed08): held in the middle of a second before each frame, as MH4U's port
//   holds its own.
// - rewards_send_all: the lists' Send to Item Box (uUIResult's step +0x44 = 4, the list +0x4c's mode: the hunter's two
//   and the Palico's two, the same code for all) sends every reward at once, through the same calls and in the order
//   the game's A on a reward makes them (XX v1.4 0x00a3e6e0): the item's data, an item of its own way (+0x16 of its
//   data, 0x0098f164), the box's room (0x009ca5f4) and add (0x009cb704, what didn't fit left in the slot), the quest's
//   note of it (0x00a40894); one sound for all, and with the list empty the menu back as the game sets it after the
//   last one (0x00a3e7fc). What the box can't take stays in the list, as the game leaves it.
//
// Memory only (Step, between two frames) for the supply box and the scenes; with the game's calls (ComfortFrame, the
// frame hook on the game's thread, before the frame's systems and units) for the rewards. No hook point of its own: the
// code libraries don't change for any of it.
#include "xx.h"

#include "gather.h"
#include "xx_game.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>

#include <fmt/format.h>

namespace Port::Xx {

namespace {

using s16 = std::int16_t;
using s32 = std::int32_t;

// A version's addresses and offsets (docs/research/mhxx-comfort.md)
struct Addresses {
    u32 sunit;            // sUnit*: every unit, by line
    u32 spad;             // sPad*: +0x8c the buttons held, as sPad::processInput builds them (A 0x2000)
    // the supply box
    u32 vt_supply_ui;     // uUISupplyBox: its object 0 the box's window
    u32 vt_supply_box;    // cUIOSupplyBox
    u32 supply_left;      // f32 of the window: the frames left of the item's flight to the pouch
    u32 supply_flying;    // u8 of the window: 1 while an item flies
    // the town's event scenes
    u32 vt_scheduler, vt_mh_scheduler;  // uScheduler and uMhScheduler (both have the speed and the flags)
    // the rewards (uUIResult)
    u32 vt_result;
    u32 res_state, res_step, res_mode, res_redraw, res_lists, res_menu, res_box, res_left;
    u32 items;            // the item data's owner*
    u32 fn_item_data;     // (items, item): the item's data, 0 none
    u32 box;              // the item box's owner*
    u32 fn_box_room;      // (box, item): 0 the box can't take it
    u32 fn_box_add;       // (box, item, count, 0; [sp] &left): adds what fits, left the rest
    u32 fn_note;          // (result, item): the quest's note of an item taken
    u32 special;          // the owner* for an item of its own way
    u32 fn_special;       // (special, slot*, 0)
    u32 fn_sound;         // (0, sound): a menu sound
    u32 fn_cursor_reset;  // (cursor*, how)
    u32 fn_list_empty;    // (result, mode): 1 the list has no item left
};

// (XX v1.0's are XX v1.4's through tools/version_map.py: the same code at each place)
constexpr Addresses XX14 = {
    0x00d4bf74, 0x00d4bf54,
    0x00cc904c, 0x00cca468, 0x4c, 0x54,
    0x00cc0d88, 0x00cc7f4c,
    0x00cfb41c, 0x3c, 0x44, 0x4c, 0x55, 0x5c, 0xa0, 0xb4, 0x10c,
    0x00d3b298, 0x009f7990, 0x00d3b2b0, 0x009ca5f4, 0x009cb704, 0x00a40894, 0x00d6f68c, 0x0098f164, 0x00182538,
    0x0017afd0, 0x00a4039c,
};
constexpr Addresses XX10 = {
    0x00d3f004, 0x00d3efe0,
    0x00cbbc14, 0x00cbd030, 0x4c, 0x54,
    0x00cb3950, 0x00cbab14,
    0x00cedfe4, 0x3c, 0x44, 0x4c, 0x55, 0x5c, 0xa0, 0xb4, 0x10c,
    0x00d2d608, 0x009eb00c, 0x00d2d628, 0x009bdc70, 0x009bed80, 0x00a33d94, 0x00d635c4, 0x009827f4, 0x001824bc,
    0x0017af5c, 0x00a3389c,
};
// (Generations': the same code by its shape, its own addresses and the interface's fields 8 less: cUIObject 0x44, the
// supply box's window 0x50; uUIResult's update 0x00a6923c, its lists' 0x00a62450, Send to Item Box 0x00a62960)
constexpr Addresses GEN = {
    0x00db7ea0, 0x00db7e68,
    0x00d43678, 0x00d449e0, 0x44, 0x4c,
    0x00d3b0d8, 0x00d425ec,
    0x00d71a30, 0x3c, 0x44, 0x48, 0x51, 0x54, 0x98, 0xac, 0x104,
    0x00da43f8, 0x00a1c5b0, 0x00da4428, 0x009f5968, 0x009f699c, 0x00a64738, 0x00de8564, 0x009b9210, 0x0018b13c,
    0x0018530c, 0x00a64218,
};

// The hunter's own comforts (gathering, the flex, the sharpening, eating): the hunter's actions, its gathering point and
// the game's calls for them. XX v1.0's through tools/version_map.py; Generations' hunter code is too different for the
// map: its own, found by the code's shape (below).
struct HunterAddresses {
    u32 sfesta_pad;       // sFestaPad*: its cJoyData at +0x248 (+0x24c held, +0x254 pressed, +0x260 the circle pad's push)
    u32 spop;             // sPop*: the gathering points
    u32 squest;           // sQuest*
    u32 pouch;            // the pouch's owner* (0x0025d9c8's)
    u32 fn_to_neutral;    // (hunter, rest mode, 4, 0; [sp] 0.0f): the action's end into the rest mode's neutral
    u32 fn_action_update; // (hunter): the action's update (the hunter's update runs it after the commands)
    u32 fn_point_count;   // (sPop, point index, &point): the gather counted, 1 one, 2 the last, 0 or 3 none
    u32 fn_point_ready;   // (point): 1 it can be gathered
    u32 fn_point_roll;    // (point, &item u16, &count u8): its item
    u32 fn_give;          // (hunter, item, count, tool, [sp] 0): the gather's item given, the tool's use, the message
    u32 fn_pouch_room;    // (pouch, item): how many more fit, 0 none of that item, -1 no free slot
    u32 fn_pouch_count;   // (hunter, item): how many the pouch holds
    u32 fn_quest_busy;    // (sQuest, 5, 1): not 0 while the quest's end holds the hunter (Generations': two arguments)
    // the hunter (uPlayerQuestNN)
    u32 h_local;          // bit 0: this console's hunter (XX 0x00a5fd74)
    u32 h_speed;          // f32: the motion's speed (every new action puts it back at 1)
    u32 h_frame;          // f32: the motion's frame
    u32 h_flags;          // u32: bit 4 the hunter holds up an item it carries
    u32 h_rest;           // u8: the mode its actions go back to
    u32 h_set;            // u16: the action's set, its number (u16) 4 bytes on
    u32 h_tool;           // u16: the item in use (a pickaxe, a bug net, a whetstone)
    u32 h_carried;        // u8: 1 an item carried (an egg, a stone)
    u32 h_point;          // s16: the gathering point's index (-1 none)
    // a gathering point (cPop) and sPop's list of them
    u32 pop_first, pop_next, pop_index, pop_left, pop_sure, pop_place, pop_area, pop_kind, pop_how;
    bool flex_other;      // the drink's other flex, 1:312 (XX; Generations has none)
};
constexpr HunterAddresses XX14_HUNTER = {
    0x00d3e2ac, 0x00d3d1d0, 0x00d3d24c, 0x00d3b2c8,
    0x002fadb0, 0x002630d0, 0x008470bc, 0x00ad27c8, 0x00ad2768, 0x002e6868, 0x001d32d4, 0x00a5e288, 0x00ae7228,
    0x104c, 0x1130, 0x1150, 0x2178, 0x217d, 0x217e, 0x2198, 0x2ea0, 0x2eae,
    0x54, 0x2c, 0x4c, 0x4e, 0x50, 0x04, 0x55, 0x5c, 0x5d, true,
};
constexpr HunterAddresses XX10_HUNTER = {
    0x00d30934, 0x00d2f810, 0x00d2f89c, 0x00d2d640,
    0x002fac38, 0x00263050, 0x0083a81c, 0x00ac4e0c, 0x00ac4dac, 0x002e67c4, 0x001d3254, 0x00a51788, 0x00ad98e0,
    0x104c, 0x1130, 0x1150, 0x2178, 0x217d, 0x217e, 0x2198, 0x2ea0, 0x2eae,
    0x54, 0x2c, 0x4c, 0x4e, 0x50, 0x04, 0x55, 0x5c, 0x5d, true,
};
// (Generations': the same code by its shape, its own fields: the flex 0x0034dbfc ending with 0x00326498, the action
// update 0x0028a710, the gather 0x0034c53c giving at 0x0034cb20, the Speed Eating speeds at 0x003353a0; a cPop's layout
// is its own)
constexpr HunterAddresses GEN_HUNTER = {
    0x00da7d9c, 0x00da7048, 0x00da7134, 0x00da4458,
    0x00326498, 0x0028a710, 0x0084b7a8, 0x00ae60b8, 0x00ae6058, 0x0031faa0, 0x001db8b0, 0x00a81cac, 0x00af799c,
    0xf48, 0x1040, 0x1060, 0x1fdc, 0x1fe0, 0x1fe2, 0x2000, 0x2c38, 0x2c3c,
    0x54, 0x08, 0x24, 0x28, 0x2a, 0x2c, 0x27, 0x26, 0x4c, false,
};
constexpr u32 H_PHASE = 0x05;          // u8: the action's phase (0 its first update)
constexpr u32 H_AREA = 0xcf4, H_PLACE = 0x40;  // (the hunter's area of the map, u8; its place, vec3: both games)
// the pad (sFestaPad's cJoyData, the game's bits; the same in the three)
constexpr u32 FP_HELD = 0x24c, FP_PRESSED = 0x254, FP_STICK = 0x260;
constexpr u32 FB_Y = 0x10, FB_X = 0x20, FB_B = 0x80, FB_A = 0x100, FB_L = 0x400;
constexpr u32 STICK_WALK = 0x32;       // (the circle pad's push the walk takes, 0x00a5d758)
constexpr u16 POP_ENDLESS = 0xffff;
// the actions (set 1, by number)
constexpr u16 ACT_FLEX = 87, ACT_FLEX_OTHER = 312, ACT_SHARPEN = 90;
constexpr u16 ACT_DRINK = 85, ACT_DRINK_OTHER = 109, ACT_MEAT = 86;
enum GatherKind { GATHER_NONE = -1, GATHER_HAND, GATHER_MINE, GATHER_BUGS, GATHER_CARVE };
GatherKind GatherOf(u16 set, u16 no) {
    if (set != 1) return GATHER_NONE;
    switch (no) {
    case 0x4d: case 0x4e: case 0xd1: case 0xd2: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0x152: case 0x153:
        return GATHER_HAND;
    case 0x51: case 0xd3: return GATHER_MINE;
    case 0x52: case 0xd4: return GATHER_BUGS;
    case 0x53: case 0x54: case 0xd5: case 0xd6: return GATHER_CARVE;
    default: return GATHER_NONE;
    }
}
bool NeutralOf(u16 set, u16 no) {
    return set == 1 && (no == 0x00 || no == 0x18 || no == 0x2d || no == 0x2e);
}

constexpr u32 SUNIT_LINES = 0x614;                  // u32: how many lines
constexpr u32 LINE_FIRST = 0x20, LINE_SIZE = 0x18;  // a line's first unit (sUnit + 0x20 + 0x18 * line)
constexpr u32 UNIT_NEXT = 0x14;                     // cUnit*: the next unit of its line
constexpr u32 UI_OBJECTS = 0x34;                    // uUIBase: its objects (cUIObject*[])
constexpr u32 SPAD_HELD = 0x8c, PAD_A = 0x2000;
// uScheduler (the MHGU port's evskip.c; the same in XX: 0x001ebe48)
constexpr u32 SC_SPEED = 0x3c, SC_PAUSED = 0x40, SC_LOOP = 0x41, SC_RESOURCE = 0x54, RESOURCE_PATH = 0x08;
constexpr float SKIP_SPEED = 30.0f;
// uUIResult's step in a list, its menu's cursor
constexpr u32 STEP_MENU = 2, STEP_SEND = 4;
constexpr u32 CURSOR_ROW = 7, CURSOR_ROWS = 8, CURSOR_PAGE = 0xa;  // (of the menu's cCursor: u8, u8, u16)
constexpr u32 ITEM_OWN_WAY = 0x16;                   // u8 of an item's data: 1 sent its own way
constexpr u32 SOUND_SENT = 0x1f, SOUND_NO_ROOM = 3;

const Addresses* A = nullptr;
std::atomic<Version> version{Version::None};
u32 supply_ui = 0, result_unit = 0;  // (the units found last: checked by their class each frame)
u32 supply_logged = 0;               // the items whose flight was cut (trace)
u32 pad_last = 0;                    // sPad's buttons the last frame (event_skip's press of A)
// the rewards
u32 rewards_state = ~0u;             // the list being held (its state), ~0 none
float rewards_held_at = -1.0f;
u32 sent_result = 0, sent_state = ~0u;  // the list whose Send to Item Box was handled (until its step leaves Send)
// the hunter's
const HunterAddresses* H = nullptr;
bool hold_gathering = false;         // A held through a gather, still held
int hold_neutral = 0;                // frames back at the neutral with A held, a gather asked again
u32 gather_point = 0;                // the hunter's gathering point last frame, and its counts then
u16 gather_left = 0, gather_sure = 0;
u16 eat_logged = 0;                  // (trace) the drink or meal whose speed was logged
std::atomic<int> point_here{0};  // (tests: 1 xx_point_here, Comfort::PointHere; 2 xx_point_near, Comfort::PointNear)
std::atomic<u32> test_rewards{0};     // (tests: xx_test_rewards, Comfort::TestRewards: the list's state to start at)
u32 result_logged = ~0u;             // (trace) uUIResult's state and step as last logged

/// The units alive in sUnit's lines whose class is one of `vtables` (0 ends the list), up to `max` in `out`; how many.
int FindUnits(const Guest& g, std::initializer_list<u32> vtables, u32* out, int max) {
    const u32 units = g.R32(A->sunit);
    if (!Guest::Heap(units)) return 0;
    const u32 lines = std::min<u32>(g.R32(units + SUNIT_LINES), 64);
    int n = 0;
    for (u32 line = 0; line < lines && n < max; ++line) {
        u32 u = g.R32(units + LINE_FIRST + LINE_SIZE * line);
        for (int k = 0; Guest::Heap(u) && k < 8192 && n < max; ++k, u = g.R32(u + UNIT_NEXT)) {
            const u32 vt = g.R32(u);
            for (const u32 v : vtables) {
                if (v != 0 && vt == v) out[n++] = u;
            }
        }
    }
    return n;
}

/// The unit of class `vtable` (the one found before while it still is one), else 0. A walk of sUnit's lines only
/// every `every` frames while none is found.
u32 Unit(const Guest& g, u32* cache, u32 vtable, u32 frame, u32 every) {
    if (*cache && g.R32(*cache) == vtable) return *cache;
    *cache = 0;
    if (frame % every != 0) return 0;
    u32 found = 0;
    if (FindUnits(g, {vtable}, &found, 1) == 1) *cache = found;
    return *cache;
}

// ── The supply box without the wait (between two frames) ──
void SupplyStep(const Guest& g, const Hooks::GameState& state, const Settings& settings, u32 frame) {
    if (settings.supply_box_wait || state.place != Hooks::GameState::PLACE_QUEST) {
        supply_ui = 0;
        return;
    }
    // (the box's window is up while the game holds the hunter for it: a menu; its unit lives through the quest)
    const u32 ui = Unit(g, &supply_ui, A->vt_supply_ui, frame, 15);
    const u32 objects = ui ? g.R32(ui + UI_OBJECTS) : 0;
    const u32 box = Guest::Heap(objects) ? g.R32(objects) : 0;
    if (!Guest::Heap(box) || g.R32(box) != A->vt_supply_box) return;
    if (g.R8(box + A->supply_flying) != 1) return;
    const float left = g.F32(box + A->supply_left);
    if (!(left > 0.0f && left <= 60.0f)) return;  // (none under way; another value: not touched)
    g.WF32(box + A->supply_left, 0.0f);
    if (settings.trace_state > 0) {
        Log(fmt::format("comfort: supply box: item {} taken, its flight ({:.1f} frames) ended at the next update",
                        ++supply_logged, left));
    }
}

// ── A on a town's event scene (between two frames) ──
std::string SchedulerPath(const Guest& g, u32 s) {
    const u32 res = g.R32(s + SC_RESOURCE);
    if (!Guest::Heap(res)) return {};
    std::string path;
    for (u32 k = 0; k < 96; ++k) {
        const char ch = static_cast<char>(g.R8(res + RESOURCE_PATH + k));
        if (ch == 0) break;
        path += ch;
    }
    return path;
}

u32 events_logged[8] = {};  // (trace: the event scenes seen, not logged again)

void EventSkipStep(const Guest& g, const Settings& settings, u32 frame) {
    const u32 pad = g.R32(A->spad);
    const u32 held = Guest::Heap(pad) ? g.R32(pad + SPAD_HELD) : 0;
    const bool pressed = (held & PAD_A) && !(pad_last & PAD_A);
    pad_last = held;
    const bool trace = settings.trace_state > 0 && frame % 30 == 0;
    if ((!settings.event_skip || !pressed) && !trace) return;
    u32 found[32];
    const int n = FindUnits(g, {A->vt_scheduler, A->vt_mh_scheduler}, found, 32);
    for (int i = 0; i < n; ++i) {
        const u32 s = found[i];
        const std::string path = SchedulerPath(g, s);
        if (path.compare(0, 6, "event\\") != 0) continue;
        if (trace && std::find(std::begin(events_logged), std::end(events_logged), s) == std::end(events_logged)) {
            std::rotate(std::begin(events_logged), std::begin(events_logged) + 1, std::end(events_logged));
            events_logged[7] = s;
            Log(fmt::format("comfort: an event scene {} (unit {:08x}): frame {:.0f}, speed {:.2f}, paused {}, looping {}",
                            path, s, g.F32(s + 0x34), g.F32(s + SC_SPEED), g.R8(s + SC_PAUSED), g.R8(s + SC_LOOP)));
        }
        if (!settings.event_skip || !pressed) continue;
        if (g.R8(s + SC_LOOP) || g.R8(s + SC_PAUSED)) continue;  // (the stages' own: birds, smoke...; a paused one)
        const float speed = g.F32(s + SC_SPEED);
        if (!(speed > 0.0f && speed < SKIP_SPEED)) continue;
        g.WF32(s + SC_SPEED, SKIP_SPEED);
        Log(fmt::format("comfort: A: the scene {} at {:.0f} times its speed (it was {:.2f})", path, SKIP_SPEED, speed));
    }
}

// ── The rewards (ComfortFrame: before the frame, with the game's calls) ──

u32 Call(const GameCalls& c, u32 function, std::initializer_list<u32> args, u8* scratch = nullptr) {
    u32 a[4] = {};
    int n = 0;
    for (const u32 v : args) {
        if (n < 4) a[n++] = v;
    }
    return c.call(c.user, function, a, n, scratch);
}

/// The list of uUIResult's `mode` (0x00a3e0b0's: modes 0, 4 and 5 the first, 1 to 3 the next three), {slots*, count}.
u32 ListOf(u32 result, u32 mode) {
    const u32 index = mode >= 1 && mode <= 3 ? mode : 0;
    return result + A->res_lists + 8 * index;
}

void SendAll(const Guest& g, const GameCalls& c, u32 result, u32 state, u32 mode, int trace) {
    const u32 list = ListOf(result, mode);
    const u32 slots = g.R32(list), count = g.R32(list + 4);
    const u32 items = g.R32(A->items), box = g.R32(A->box), special = g.R32(A->special);
    if (!Guest::Heap(slots) || count == 0 || count > 256 || !Guest::Heap(items) || !Guest::Heap(box)) return;
    int sent = 0, part = 0, kept = 0, own = 0;
    for (u32 i = 0; i < count; ++i) {
        const u32 slot = slots + 4 * i;
        const u32 item = g.R16(slot);
        if (item == 0) continue;
        c.write(c.user, result + A->res_redraw, 1, 1);
        const u32 data = Call(c, A->fn_item_data, {items, item});
        if (data == 0) {  // (the game does nothing more with it)
            ++kept;
            continue;
        }
        if (g.R8(data + ITEM_OWN_WAY) == 1) {
            Call(c, A->fn_special, {special, slot, 0});
            c.write(c.user, slot, 0, 2);
            c.write(c.user, slot + 2, 0, 2);
            ++sent, ++own;
            continue;
        }
        if (Call(c, A->fn_box_room, {box, item}) == 0) {  // (the box can't take it: it stays)
            ++kept;
            continue;
        }
        const s32 had = static_cast<s16>(g.R16(slot + 2));
        u8 scratch[16] = {};
        const u32 args[4] = {box, item, static_cast<u32>(had), 0};
        const u32 stack[1] = {kScratch};  // (the add's fifth argument: where it leaves what didn't fit)
        c.call_stack(c.user, A->fn_box_add, args, 4, stack, 1, scratch);
        Call(c, A->fn_note, {result, item});
        s32 left;
        std::memcpy(&left, scratch, 4);
        if (left <= 0) {
            c.write(c.user, slot, 0, 2);
            c.write(c.user, slot + 2, 0, 2);
            ++sent;
        } else {
            c.write(c.user, slot + 2, static_cast<u32>(left) & 0xffff, 2);
            if (left != had) ++part;
            else ++kept;
        }
    }
    if (sent + part > 0) Call(c, A->fn_sound, {0, SOUND_SENT});
    else if (kept > 0) Call(c, A->fn_sound, {0, SOUND_NO_ROOM});
    const bool empty = Call(c, A->fn_list_empty, {result, mode}) != 0;
    if (empty) {  // (as after the last one: the menu, its cursor on the third row, both cursors reset)
        c.write(c.user, result + A->res_step, STEP_MENU, 4);
        const u32 menu = result + A->res_menu;
        const u32 rows = g.R8(menu + CURSOR_ROWS);
        if (rows != 0) {
            c.write(c.user, menu + CURSOR_PAGE, 2 / rows, 2);
            c.write(c.user, menu + CURSOR_ROW, 2 % rows, 1);
        }
        Call(c, A->fn_cursor_reset, {menu, 0});
        Call(c, A->fn_cursor_reset, {result + A->res_box, 2});
    }
    (void)trace;
    Log(fmt::format("comfort: Send to Item Box sent {} rewards at once ({} their own way), {} partly, {} left in the list "
                    "(state {}, mode {}){}",
                    sent, own, part, kept, state, mode, empty ? ": none left, back to the menu" : ""));
}

void RewardsStep(const Guest& g, const GameCalls& c, const Settings& settings, u32 frame) {
    if (!settings.rewards_no_limit && !settings.rewards_send_all) {
        rewards_state = ~0u, sent_result = 0;
        return;
    }
    const Hooks::GameState now = State();
    const u32 test_state = test_rewards.load(std::memory_order_relaxed);
    const bool testing = test_state != 0;
    // (the rewards are an area of their own; the screen is made while the quest's area still shows: the tests look then)
    if (now.place == Hooks::GameState::PLACE_TOWN || (now.place == Hooks::GameState::PLACE_QUEST && !testing)) {
        result_unit = 0, rewards_state = ~0u, sent_result = 0;
        return;
    }
    const u32 result = Unit(g, &result_unit, A->vt_result, frame, testing ? 1 : 10);
    if (!result) {
        rewards_state = ~0u, sent_result = 0;
        return;
    }
    const u32 state = g.R32(result + A->res_state);
    if (settings.trace_state > 0 && (state << 8 | g.R32(result + A->res_step)) != result_logged) {
        result_logged = state << 8 | g.R32(result + A->res_step);
        Log(fmt::format("comfort: the rewards (uUIResult {:08x}): state {}, step {}, mode {}, countdown {:.1f}, lists {:08x} {} "
                        "{:08x} {} {:08x} {} {:08x} {}", result, state, g.R32(result + A->res_step),
                        g.R32(result + A->res_mode), g.F32(result + A->res_left), g.R32(result + A->res_lists),
                        g.R32(result + A->res_lists + 4), g.R32(result + A->res_lists + 8), g.R32(result + A->res_lists + 12),
                        g.R32(result + A->res_lists + 16), g.R32(result + A->res_lists + 20),
                        g.R32(result + A->res_lists + 24), g.R32(result + A->res_lists + 28)));
    }
    if (testing && (state <= 1 || state == 7)) {
        // (tests: a quest completed by its own function has no item rewards, and the game skips empty lists: three
        // items in each empty list, the pickaxes and bug nets of XX's item numbers; the screen is first seen past its
        // lists, in state 7, so it is sent back to the first list's state, 2, its step and mode 0)
        test_rewards = 0;
        static constexpr u16 items[3][2] = {{0x39, 3}, {0x3a, 2}, {0x3c, 1}};
        for (u32 k = 0; k < 4; ++k) {
            const u32 list = result + A->res_lists + 8 * k;
            const u32 slots = g.R32(list), count = g.R32(list + 4);
            bool empty = true;
            for (u32 i = 0; Guest::Heap(slots) && i < count && i < 256; ++i) empty = empty && g.R16(slots + 4 * i) == 0;
            if (Guest::Heap(slots) && count >= 3 && count <= 256 && empty) {
                for (u32 i = 0; i < 3; ++i) c.write(c.user, slots + 4 * i, items[i][0] | static_cast<u32>(items[i][1]) << 16, 4);
            }
            Log(fmt::format("comfort test: the rewards' list {} ({:08x}, {} slots){}", k, slots, count,
                            Guest::Heap(slots) && count >= 3 && empty ? ": three items put in" : ""));
        }
        if (state == 7) {
            c.write(c.user, result + A->res_mode, 0, 4);
            c.write(c.user, result + A->res_step, 0, 4);
            c.write(c.user, result + A->res_state, test_state, 4);
            Log(fmt::format("comfort test: the rewards screen sent back to its list of state {}", test_state));
        }
    }
    const bool list = state >= 2 && state <= 5;
    // (the pages after the lists, the money, the points...: states 8 to 13 and 15, where A goes on or the countdown runs
    // out, XX v1.4 0x00a43bf8, Generations 0x00a67b08)
    const bool page = (state >= 8 && state <= 13) || state == 15;
    // the countdown held, in the middle of a second (the frame takes its time off and the number shown stays)
    if (settings.rewards_no_limit && (list || page)) {
        const float left = g.F32(result + A->res_left);
        if (std::isfinite(left) && left > 0.0f) {
            if (rewards_state != state || left > rewards_held_at + 1.0f) {
                rewards_held_at = left >= 1.5f ? std::floor(left) - 0.5f : left;
                rewards_state = state;
                if (settings.trace_state > 0) {
                    Log(fmt::format("comfort: the rewards' {} {} holds its countdown at {:.1f} s", list ? "list" : "page",
                                    state, rewards_held_at));
                }
            }
            if (left != rewards_held_at) g.WF32(result + A->res_left, rewards_held_at);
        }
    } else {
        rewards_state = ~0u;
    }
    // Send to Item Box: once, the frame after the menu chose it
    const u32 step = list ? g.R32(result + A->res_step) : 0;
    if (step != STEP_SEND) {
        sent_result = 0, sent_state = ~0u;
        return;
    }
    if (!settings.rewards_send_all || c.call_stack == nullptr || (sent_result == result && sent_state == state)) return;
    sent_result = result, sent_state = state;
    SendAll(g, c, result, state, g.R32(result + A->res_mode), settings.trace_state);
}

// ── The hunter's comforts ──

/// This console's hunter in a quest, played (no window of the game's over the hunt), else 0.
u32 LocalHunter(const Guest& g, const Hooks::GameState& state) {
    if (H == nullptr || state.place != Hooks::GameState::PLACE_QUEST || state.menu != 0) return 0;
    const u32 h = Game::QuestHunter(g);
    return h && (g.R32(h + H->h_local) & 1) ? h : 0;
}

/// A held to gather again (between two frames): while A stays held through a gather (by hand, mining, bugs, a carve) and
/// for a moment back at the neutral after it, A is taken off sFestaPad's held word, so the pad's next update sees it
/// pressed again: the gather's own command window chains the next gather (0x0032b2a8), the neutral starts one at the
/// point. Only the hunter's pad word (+0x248); the menus' (+0x2a0) is another.
void HoldGatherStep(const Guest& g, const Hooks::GameState& state, const Settings& settings) {
    const u32 h = settings.hold_gather ? LocalHunter(g, state) : 0;
    const u32 pad = h ? g.R32(H->sfesta_pad) : 0;
    if (!Guest::Heap(pad)) {
        hold_gathering = false;
        return;
    }
    const u32 held = g.R32(pad + FP_HELD);
    const u16 set = g.R16(h + H->h_set), no = g.R16(h + (H->h_set + 4));
    bool again = false;
    if (!(held & FB_A)) {
        hold_gathering = false;
    } else if (GatherOf(set, no) != GATHER_NONE) {
        if (!hold_gathering && settings.trace_state > 0) Log(fmt::format("comfort: gathering ({}:{:03}) with A held", set, no));
        hold_gathering = true, hold_neutral = 0, again = true;
    } else if (hold_gathering && NeutralOf(set, no) && hold_neutral < 15) {
        ++hold_neutral, again = true;  // (half a second at the neutral: a gather again where there is a point)
    } else if (!NeutralOf(set, no)) {
        hold_gathering = false;
    }
    if (again) g.W32(pad + FP_HELD, held & ~FB_A);
}

/// Eating and drinking faster (between two frames): what the Speed Eating skills do (XX v1.4 0x0031e9d4: a drink's speed
/// 1.7 from its first update; the meat's 0x0033be2c: 1.8 between its motion's frames 38 and 180, 1 out of them), written
/// to the hunter's motion speed (+0x1130, which the hunter's update applies each frame and every new action puts back at
/// 1); "faster" drinks at 2.5. A speed the game set higher (its own skills) is left.
void EatStep(const Guest& g, const Hooks::GameState& state, const Settings& settings) {
    const u32 h = settings.eat_fast > 0 ? LocalHunter(g, state) : 0;
    if (!h || g.R16(h + H->h_set) != 1 || g.R8(h + H_PHASE) == 0) {
        if (!h) eat_logged = 0;
        return;
    }
    const u16 no = g.R16(h + (H->h_set + 4));
    float want;
    if (no == ACT_DRINK || no == ACT_DRINK_OTHER) {
        want = settings.eat_fast >= 2 ? 2.5f : 1.7f;
    } else if (no == ACT_MEAT) {
        const float frame = g.F32(h + H->h_frame);
        want = frame >= 38.0f && frame <= 180.0f ? 1.8f : 1.0f;
    } else {
        eat_logged = 0;
        return;
    }
    const float now = g.F32(h + H->h_speed);
    if (!std::isfinite(now) || now == want || (want > 1.0f && now > want)) return;
    g.WF32(h + H->h_speed, want);
    if (settings.trace_state > 0 && eat_logged != no) {
        eat_logged = no;
        Log(fmt::format("comfort: eating fast: action 1:{:03} at {:.1f} times the speed (it was {:.1f})", no, want, now));
    }
}

/// The flex after a drink or a meal and the sharpening, ended early (ComfortFrame, before the frame): as the game ends
/// them when their motion is over, 0x002fadb0(hunter, its rest mode, 4, 0; 0.0f) and then the action's update once (the
/// neutral's first update, which puts its commands' table back), so this frame's commands take the input: the stick walks,
/// B rolls, X draws, Y uses an item. The press that ended it was the last frame's: a button still held is taken off the
/// pad's held word, so the pad's update of this frame sees it pressed again (the hunter's commands read that).
void CancelStep(const Guest& g, const GameCalls& c, const Hooks::GameState& state, const Settings& settings) {
    if (!settings.flex_cancel && !settings.sharpen_cancel) return;
    const u32 h = LocalHunter(g, state);
    const u32 pad = h ? g.R32(H->sfesta_pad) : 0;
    if (!Guest::Heap(pad) || g.R16(h + H->h_set) != 1 || g.R8(h + H_PHASE) != 1 || c.call_stack == nullptr) return;
    const u16 no = g.R16(h + (H->h_set + 4));
    const bool flex = settings.flex_cancel && (no == ACT_FLEX || (H->flex_other && no == ACT_FLEX_OTHER));
    const bool sharpen = settings.sharpen_cancel && no == ACT_SHARPEN;
    if (!flex && !sharpen) return;
    const u32 held = g.R32(pad + FP_HELD), pressed = g.R32(pad + FP_PRESSED);
    const bool stick = g.R32(pad + FP_STICK) >= STICK_WALK;
    const u32 faces = FB_A | FB_B | FB_X | FB_Y;
    const bool go = flex ? stick || (!(held & FB_L) && (pressed & faces)) : (pressed & FB_B) != 0;
    if (!go) return;
    const u32 rest = g.R8(h + H->h_rest);
    const u32 args[4] = {h, rest, 4, 0};
    const u32 stack[1] = {0};  // (0.0f)
    c.call_stack(c.user, H->fn_to_neutral, args, 4, stack, 1, nullptr);
    Call(c, H->fn_action_update, {h});
    const u32 again = pressed & held & (flex ? faces : FB_B);
    if (again) c.write(c.user, pad + FP_HELD, held & ~again, 4);
    Log(fmt::format("comfort: {} (1:{:03}) ended by {}: now {}:{:03}", flex ? "the flex" : "the sharpening", no,
                    flex && stick && !(pressed & faces) ? "the stick" : (pressed & FB_B) ? "B" : (pressed & FB_A) ? "A"
                    : (pressed & FB_X) ? "X" : "Y", g.R16(h + H->h_set), g.R16(h + (H->h_set + 4))));
}

/// The point of `index` (sPop's list: 0x008470bc's walk), else 0.
u32 PointOf(const Guest& g, u32 pop, s16 index) {
    if (index < 0 || !Guest::Heap(pop)) return 0;
    u32 p = g.R32(pop + H->pop_first);
    for (int n = 0; Guest::Heap(p) && n < 4096; ++n, p = g.R32(p + H->pop_next)) {
        if (static_cast<s16>(g.R16(p + H->pop_index)) == index) return p;
    }
    return 0;
}

/// Everything from the point in one gather (ComfortFrame, before the frame): when the hunter's own gather counted one off
/// its point in the last frame, the same steps the gather takes for an item (XX v1.4 0x0033a850 to 0x0033a924: the count
/// 0x008470bc with the game's rules and skills, the roll 0x00ad2768, the give 0x002e6868 with the tool's use and break,
/// the skills' extra items and the message) run again on that point until it is spent. It stops at the last gather, at
/// an item the pouch can't take (the point gets that gather back: 0x001d32d4, the pouch's own room, checked before the
/// give), at an item carried, when the tool is gone, and when the quest's end holds the hunter. Endless points are the
/// game's. The points are this console's own: nothing goes on the network.
void GatherAllStep(const Guest& g, const GameCalls& c, const Hooks::GameState& state) {
    const u32 h = Gather::On() ? LocalHunter(g, state) : 0;
    const u32 pop = h ? g.R32(H->spop) : 0;
    const s16 index = h ? static_cast<s16>(g.R16(h + H->h_point)) : -1;
    const u32 point = PointOf(g, pop, index);
    if (!point || c.call_stack == nullptr) {
        gather_point = 0;
        return;
    }
    const u16 left = g.R16(point + H->pop_left), sure = g.R16(point + H->pop_sure);
    const GatherKind kind = GatherOf(g.R16(h + H->h_set), g.R16(h + (H->h_set + 4)));
    const bool counted = gather_point == point && left != POP_ENDLESS && (left < gather_left || sure < gather_sure);
    const bool gathered = kind != GATHER_NONE && counted;
    gather_point = point, gather_left = left, gather_sure = sure;
    if (counted && !gathered) {  // (fix1208: a player's "some areas don't": which action counted it, once each, to add it)
        static u32 said[8] = {};
        const u32 key = static_cast<u32>(g.R16(h + H->h_set)) << 16 | g.R16(h + (H->h_set + 4));
        if (std::find(std::begin(said), std::end(said), key) == std::end(said)) {
            for (u32& k : said)
                if (k == 0) {
                    k = key;
                    break;
                }
            Log(fmt::format("comfort: gather everything: the point ({}) counted a gather in action {}:{:03X}, not one "
                            "known as a gather: the rest stays", index, key >> 16, key & 0xffff));
        }
    }
    if (!gathered) return;
    if (Call(c, H->fn_quest_busy, {g.R32(H->squest), 5, 1}) != 0) return;
    const u32 tool = kind == GATHER_MINE || kind == GATHER_BUGS ? 1 : 0;
    const u32 pouch = g.R32(H->pouch);
    const bool carried_before = g.R8(h + H->h_carried) == 1 || (g.R32(h + H->h_flags) & 0x10);
    int more = 0, full_rolls = 0;
    const char* why = "the point is spent";
    for (int n = 0; n < 40; ++n) {
        if (Call(c, H->fn_point_ready, {point}) == 0) break;
        if (tool && static_cast<s32>(Call(c, H->fn_pouch_count, {h, g.R16(h + H->h_tool)})) < 1) {
            why = "no tool left";
            break;
        }
        const u16 was_left = g.R16(point + H->pop_left), was_sure = g.R16(point + H->pop_sure);
        const u32 counted = Call(c, H->fn_point_count, {pop, static_cast<u32>(static_cast<s32>(index)), kScratch}) & 0xff;
        if (counted != 1 && counted != 2) {
            why = "the point gave nothing";
            break;
        }
        u8 out[16] = {};
        if (Call(c, H->fn_point_roll, {point, kScratch, kScratch + 4}, out) == 0) {
            why = "no item rolled";
            break;
        }
        const u32 item = static_cast<u32>(out[0] | out[1] << 8), count = out[4];
        const s32 room = static_cast<s32>(Call(c, H->fn_pouch_room, {pouch, item}));
        if (room >= 0 && room < static_cast<s32>(count ? count : 1)) {  // (none of it fits: the point keeps the gather)
            c.write(c.user, point + H->pop_left, was_left, 2);
            c.write(c.user, point + H->pop_sure, was_sure, 2);
            // (fix1208) and the next roll, as the next press would: an item the pouch is full of (ten Herbs) stopped it
            // at the first roll of it, and on points rich in it the option gave nothing or one more ("Recolectar todo no
            // anda en algunas zonas": the PC runner, quest 10107's area 1, its points 0 and 1 with a full stack). Six
            // such rolls in a row: the point keeps the rest, as before
            if (++full_rolls < 6) continue;
            why = "the pouch can't carry more of the point's items (the point keeps the rest)";
            break;
        }
        full_rolls = 0;
        if (room < 0) {  // (no free slot: left to the game's own gather and its window)
            c.write(c.user, point + H->pop_left, was_left, 2);
            c.write(c.user, point + H->pop_sure, was_sure, 2);
            why = "the pouch is full (the point keeps the rest)";
            break;
        }
        const u32 args[4] = {h, item, count, tool};
        const u32 stack[1] = {0};
        c.call_stack(c.user, H->fn_give, args, 4, stack, 1, nullptr);
        ++more;
        if (!carried_before && (g.R8(h + H->h_carried) == 1 || (g.R32(h + H->h_flags) & 0x10))) {
            why = "an item carried";
            break;
        }
        if (counted == 2) break;
    }
    gather_left = g.R16(point + H->pop_left), gather_sure = g.R16(point + H->pop_sure);
    Log(fmt::format("comfort: gather everything: {} more from the point ({}, kind {}): {}", more, index,
                    static_cast<int>(kind), why));
}

}  // namespace

namespace Comfort {

void Reset(Version v) {
    version = v;
    A = v == Version::Xx14 ? &XX14 : v == Version::Xx10 ? &XX10 : v == Version::Gen ? &GEN : nullptr;
    supply_ui = result_unit = 0;
    supply_logged = 0;
    pad_last = 0;
    rewards_state = ~0u, rewards_held_at = -1.0f;
    sent_result = 0, sent_state = ~0u;
    std::fill(std::begin(events_logged), std::end(events_logged), 0u);
    H = v == Version::Xx14 ? &XX14_HUNTER : v == Version::Xx10 ? &XX10_HUNTER : v == Version::Gen ? &GEN_HUNTER : nullptr;
    hold_gathering = false, hold_neutral = 0;
    gather_point = 0, gather_left = gather_sure = 0;
    eat_logged = 0;
}

void Step(const Guest& g, const Hooks::GameState& state, const Settings& settings, u32 frame) {
    if (A == nullptr) return;
    SupplyStep(g, state, settings, frame);
    EventSkipStep(g, settings, frame);
    HoldGatherStep(g, state, settings);
    EatStep(g, state, settings);
    if (const int test = point_here.exchange(0); test != 0 && H != nullptr) {
        // (tests: the nearest gathering point of the hunter's area that has gathers left brought to the hunter's feet,
        // as the MHGU port's poptest: A then gathers it; or, xx_point_near, the hunter brought beside it, the point
        // where the game has it, untouched: the game's own reach and prompt, as a player walking up to it)
        const u32 h = state.place == Hooks::GameState::PLACE_QUEST ? Game::QuestHunter(g) : 0;
        const u32 pop = h ? g.R32(H->spop) : 0;
        u32 best = 0;
        float best_d = 1e30f;
        for (u32 p = Guest::Heap(pop) ? g.R32(pop + H->pop_first) : 0, n = 0; Guest::Heap(p) && n < 4096;
             p = g.R32(p + H->pop_next), ++n) {
            const u16 left = g.R16(p + H->pop_left);
            if (g.R8(p + H->pop_area) != g.R8(h + H_AREA) || left == 0 || left == POP_ENDLESS) continue;
            const float dx = g.F32(p + H->pop_place) - g.F32(h + H_PLACE), dz = g.F32(p + H->pop_place + 8) - g.F32(h + H_PLACE + 8);
            if (dx * dx + dz * dz < best_d) best_d = dx * dx + dz * dz, best = p;
        }
        if (best && test == 2) {
            // (60 units from the point toward where the hunter was, a little above the higher of the two: it lands)
            const float px = g.F32(best + H->pop_place), pz = g.F32(best + H->pop_place + 8);
            float dx = g.F32(h + H_PLACE) - px, dz = g.F32(h + H_PLACE + 8) - pz;
            const float d = std::sqrt(dx * dx + dz * dz);
            if (d < 1.0f) dx = 1.0f, dz = 0.0f;
            else dx /= d, dz /= d;
            const float y = std::max(g.F32(h + H_PLACE + 4), g.F32(best + H->pop_place + 4)) + 20.0f;
            const float to[3] = {px + dx * 60.0f, y, pz + dz * 60.0f};
            for (int k = 0; k < 3; ++k) g.W32(h + H_PLACE + 4 * k, std::bit_cast<u32>(to[k]));
            Log(fmt::format("comfort test: the hunter brought beside the point {} (kind {}, how {}, left {}, sure {}), {:.0f} away "
                            "before; the point untouched",
                            static_cast<s16>(g.R16(best + H->pop_index)), g.R8(best + H->pop_kind), g.R8(best + H->pop_how),
                            g.R16(best + H->pop_left), g.R16(best + H->pop_sure), std::sqrt(best_d)));
        } else if (best) {
            for (u32 k = 0; k < 12; k += 4) g.W32(best + H->pop_place + k, g.R32(h + H_PLACE + k));
            Log(fmt::format("comfort test: the point {} (kind {}, how {}, left {}, sure {}) was {:.0f} away: now at the hunter",
                            static_cast<s16>(g.R16(best + H->pop_index)), g.R8(best + H->pop_kind), g.R8(best + H->pop_how),
                            g.R16(best + H->pop_left), g.R16(best + H->pop_sure), std::sqrt(best_d)));
        } else {
            Log("comfort test: no gathering point with gathers left in the hunter's area");
        }
    }
    if (settings.trace_state > 1 && H != nullptr) {  // (research: the hunter's actions, set:number, as they change)
        static u32 seen = 0;
        const u32 h = state.place == Hooks::GameState::PLACE_QUEST ? Game::QuestHunter(g) : 0;
        const u32 now = h ? static_cast<u32>(g.R16(h + H->h_set)) << 16 | g.R16(h + (H->h_set + 4)) : 0;
        if (h && now != seen) {
            Log(fmt::format("comfort: frame {} the hunter's action {}:{:03} (0x{:x}), rest mode {}, point {}, speed {:.2f}",
                            frame, now >> 16, now & 0xffff, now & 0xffff, g.R8(h + H->h_rest),
                            static_cast<s16>(g.R16(h + H->h_point)), g.F32(h + H->h_speed)));
        }
        seen = now;
    }
}

void PointHere() {
    point_here = 1;
}

void PointNear() {
    point_here = 2;
}

void TestRewards(bool palico) {
    test_rewards = palico ? 4 : 2;  // (state 4: the Palico's items, mode 2)
}

}  // namespace Comfort

void ComfortFrame(const GameCalls& calls) {
    if (A == nullptr || calls.call == nullptr || calls.write == nullptr) return;
    Memory m;
    if (!LastMemory(&m)) return;
    const Guest g{m};
    static u32 frame = 0;
    ++frame;
    const Settings& settings = CurrentSettings();
    RewardsStep(g, calls, settings, frame);
    const Hooks::GameState state = State();
    CancelStep(g, calls, state, settings);
    GatherAllStep(g, calls, state);  // (gather_all is gather.cpp's: Gather::On)
}

bool Supports(const std::string& key) {
    const Version v = version.load(std::memory_order_relaxed);
    if (v == Version::None) return true;
    // (what these games don't have: the touch screen's Skip after a quest, docs/research/mhxx-buttons.md)
    if (key == "skip") return false;
    // (the hunter's comforts, Generations included: gathering everything, A held, the flex cut, eating fast and B on the
    // sharpening were run there on the PC, docs/research/mhxx-comfort.md)
    return true;  // (the supply box, the event scenes, the rewards: the three versions)
}

}  // namespace Port::Xx
