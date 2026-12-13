// MHXX and MH Generations (xx.h): the game's objects as the port reads them, once a frame. Every address and offset is
// in docs/research/mhxx-game-state.md with how it was found and checked; each version has its own table below.
#include "xx_game.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <string>

#include <fmt/format.h>

namespace Port::Xx::Game {

namespace {

// A version's addresses: the systems' instance pointers (each class's constructor stores its instance there), the
// classes' vtables (config/<folder>/mt_vtables.tsv) and the offsets that differ between XX and Generations.
struct Addresses {
    u32 sarea;            // sArea*: the areas alive (+0x3818 their count, +0x3820 the list, the topmost last)
    u32 sgame_control;    // sGameControl*: +0x14 the game's mode, +0x28 this console's player number
    u32 splayer;          // sPlayer*: +0x14 the players' units, by player number
    u32 sui;              // sUI*: +0xa0 the common interface unit (uUICommonUtility)
    u32 menu_flag;        // u32: 1 while the game holds the hunter for a window (a menu, a talk, the title, a scene)
    // the areas' classes (their vtables): the title (with the save's choice and the character's creation), the quest's
    // own area, the rewards, the hunting grounds (aMap..: `maps` of them, `map_stride` bytes apart, from `map_first`)
    u32 vt_title, vt_quest, vt_result;
    u32 map_first, map_stride, maps;
    u32 towns[10];        // the villages and the Gathering Hall (Generations: the Hunters' Hub): classes from aVillageBase
    u32 hunters[16];      // uPlayerQuest00..15, the hunter in a quest, by the game's weapon numbers (no 05; 15 the Prowler)
    u32 hunter_flags;     // u32 of the hunter: bit 8 the weapon out (the hunter's own question, a virtual)
    u32 bow_controls;     // u8 of sGameControl: the option Bow Controls (1 Type 2, R draws and X aims; 0 Type 1)
    u32 act_set;          // u16 of the hunter: its action's set, the action's number 4 bytes after it (the shell
                          // handler's, mhxx-bows.md): a bowgun aims in set 1 actions 45-48 and set 2 action 16
    // the common interface's objects (uUICommonUtility + 0x34: a list of them; their vtables)
    u32 vt_common, vt_talk, vt_key_bar, vt_menu_bar, vt_menu_bar_panel;
    u32 sui_common;       // sUI + this: uUICommonUtility* (XX 0xa0, Generations 0xa4)
    u32 ui_field;         // where the interface objects' own fields start (cUIObject's size: XX 0x4c, Generations 0x44):
                          // the talk window's open byte, the menu bar's mode and the key bar's are there
    // the quest's touch panels (the quick items): uUIHud (one of sUI's units), the objects' list of it (uUIBase + 0x34)
    // and there, at `hud_panels`, cUIOCustomizedPanel, whose cUIOArrangePanel slots each hold a panel of a type
    u32 vt_hud, vt_custom_panel, vt_arrange_panel;
    u32 hud_panels;       // the custom panel's index in the HUD's list (its creation, uUIBase's createObject: XX 18, Gen 17)
    u32 hunter_item;      // u16 of the hunter: its selected pouch slot (its item bar handler's; for the log)
};

constexpr u32 AREA_COUNT = 0x3818, AREA_TABLE = 0x3820;
constexpr u32 GC_MODE = 0x14;       // u8: 1 the title, 2 a town, 3 a scene the game plays or a loading, 5 a quest
constexpr u8 MODE_SCENE = 3;
constexpr u32 GC_PLAYER = 0x28;     // u32: this console's player number (sPlayer's getter for the local one reads it)
constexpr u32 SPLAYER_UNITS = 0x14;
constexpr u32 COMMON_LIST = 0x34;   // cUIObject*[]: 3 the talk window, 5 the key bar under the touch screen, 6 its menu bar
constexpr u32 LIST_TALK = 3, LIST_KEY_BAR = 5, LIST_MENU_BAR = 6;
// (from the objects' own fields, Addresses::ui_field: XX's offsets less 0x4c)
constexpr u32 TALK_OPEN = 0x00;     // u8 of cUIOTalkWindow: 1 a person's talk is up
constexpr u32 KEY_BAR_MENU = 0x08;  // u8 of cUIOUnderKeyAssign: 1 its keys are a menu's (A Confirm, B Back), 0 the panel's
constexpr u32 MENU_BAR_MODE = 0x00; // u8 of cUIOMenuBar: 1 the touch screen's panel at rest, 2 a menu or a window of the
                                    // game's on it (the START menu's page, Gestures, a choice), 0 the title, 255 a scene,
                                    // 4 a hub's panel at rest in local or online play (Keyboard, Chat, Menu; Gestures,
                                    // Connect, Disconnect; the players)
constexpr u8 MENU_BAR_HUB = 4;
constexpr u32 MENU_BAR_PANELS = 0x08;  // cUIOMenuBarPanel*[7]: its buttons; in a quest the third is Kick
constexpr u32 KICK_PANEL = 2, PANEL_ON = 0x10;  // u8 of the panel: 1 it takes a touch (in a quest: the hunter is free)
constexpr u32 HUNTER_ACTION = 0x24c;   // u16 of the hunter: its action (uPlayerQuest's virtual 67, 68 in Generations; MH4U's
                                       // numbers: 0x43 standing, 0x42 running, 0x05xx a sword and shield's drawn moves)
// The item bar on the top screen in a quest (its ring and the item's name at the bottom right; fractions of 400 x 240)
constexpr float ITEM_BAR[4] = {0.635f, 0.74f, 0.965f, 1.0f};
// The quest's touch panels (docs/research/mhxx-itembar.md): cUIOCustomizedPanel lays out the player's panel scheme (six
// type bytes, one a cell, at sUI + 0xfb in XX) in six cells of 160 x 72, two columns of three under the touch screen's
// 24-pixel tab bar, the cells in reading order (0 1 / 2 3 / 4 5); each panel placed gets one of its cUIOArrangePanel
// slots (their list at +0x50, the count after it), with the panel's type (+0x8c) and its middle (+0x98, +0x9c: floats,
// pixels from the cells' top left). A panel's shape is the game's table by type (XX v1.4 0x00c62c40: one cell, two side
// by side, two or three one above the other); the Item Shortcuts take one cell (cUIOCPanelItemRegistS, type 0x0c) or,
// wide, two side by side (cUIOCPanelItemRegistL, 0x0d), as MH4U's item shortcuts. (XX's offsets: the objects' own
// fields start Addresses::ui_field in, so Generations' are 8 less.)
constexpr u32 UI_OBJECTS = 0x34;                             // uUIBase: its objects (cUIObject*[])
constexpr u32 CUSTOM_SLOTS = 0x50 - 0x4c;                    // cUIOArrangePanel*[] and their count
constexpr u32 ARRANGE_TYPE = 0x8c - 0x4c, ARRANGE_MIDDLE = 0x98 - 0x4c;
constexpr u32 PANEL_ITEMS_S = 0x0c, PANEL_ITEMS_L = 0x0d;
constexpr u32 PANEL_MAP = 0x06;  // (the map: two cells one above the other, 160 x 144)
constexpr float PANEL_CELL_W = 160.0f, PANEL_CELL_H = 72.0f, PANELS_TOP = 24.0f;

constexpr Addresses XX14 = {
    0x00d4bf18, 0x00d3e400, 0x00d3bca8, 0x00d3fd04, 0x00d40580,
    0x00cf7c00, 0x00cf7bc0, 0x00cf8e74,
    0x00cf7500, 0x40, 27,
    {0x00ce43e4, 0x00ce14f4, 0x00cbf8d8, 0x00cbf91c, 0x00cbf960, 0x00cbf9a4, 0x00cbf9e8, 0x00cbfa2c, 0x00ce4428,
     0x00ce1538},
    {0x00cce2a0, 0x00cceb4c, 0x00ccf3f8, 0x00ccfca8, 0x00cd055c, 0, 0x00cd0e0c, 0x00cd16bc, 0x00cd1f70, 0x00cd2828,
     0x00cd30d8, 0x00cd398c, 0x00cd4238, 0x00cd4ae8, 0x00cd5398, 0x00cd5c44},
    0x23a8, 0x64, 0x217e,
    0x00ce41f8, 0x00ccd08c, 0x00ceb068, 0x00cc1a7c, 0x00cfd1c8,
    0xa0, 0x4c,
    0x00cf8e00, 0x00cecf50, 0x00ce2278, 18,
    0x2e98,
};
constexpr Addresses XX10 = {
    0x00d3efa0, 0x00d30ab8, 0x00d2e0f8, 0x00d3288c, 0x00d331f8,
    0x00cea7c8, 0x00cea788, 0x00ceba3c,
    0x00cea0c8, 0x40, 27,
    {0x00cd6fac, 0x00cd40bc, 0x00cb24a0, 0x00cb24e4, 0x00cb2528, 0x00cb256c, 0x00cb25b0, 0x00cb25f4, 0x00cd6ff0,
     0x00cd4100},
    {0x00cc0e68, 0x00cc1714, 0x00cc1fc0, 0x00cc2870, 0x00cc3124, 0, 0x00cc39d4, 0x00cc4284, 0x00cc4b38, 0x00cc53f0,
     0x00cc5ca0, 0x00cc6554, 0x00cc6e00, 0x00cc76b0, 0x00cc7f60, 0x00cc880c},
    0x23a8, 0x64, 0x217e,
    0x00cd6dc0, 0x00cbfc54, 0x00cddc30, 0x00cb4644, 0x00cefd90,
    0xa0, 0x4c,
    0x00ceb9c8, 0x00cdfb18, 0x00cd4e40, 18,
    0x2e98,
};
constexpr Addresses GEN = {
    0x00db7e14, 0x00da7f80, 0x00da5588, 0x00daa54c, 0x00dab308,
    0x00d6e15c, 0x00d6e11c, 0x00d6f278,
    0x00d6daec, 0x48, 22,
    {0x00d39ca8, 0x00d70734, 0x00d39d30, 0x00d39d74, 0x00d39db8, 0x00d39dfc, 0x00d39e40, 0x00d39e84},
    {0x00d488e0, 0x00d4901c, 0x00d49758, 0x00d49e98, 0x00d4a5d8, 0, 0x00d4ad18, 0x00d4b458, 0x00d4bb9c, 0x00d4c2e4,
     0x00d4ca24, 0x00d4d168, 0x00d4d8a4, 0x00d4dfe4, 0x00d4e724, 0x00d4ee60},
    0x21ec, 0x60, 0x1fe2,
    0x00d5b57c, 0x00d4772c, 0x00d61fbc, 0x00d3bffc, 0x00d73740,
    0xa4, 0x44,
    0x00d6f204, 0x00d63e3c, 0x00d5984c, 17,
    0x2c30,
};

const Addresses* A = nullptr;
std::string described;
Hooks::GameState last;  // the last frame's (between two areas the place and the menu stay as they were)
// (the PC app's presence, Place) the top area's town as its aVillage number and its map as its aMap number, -1 none
int g_village = -1, g_map = -1;

enum class AreaKind { None, Other, Title, Town, Quest, Result };

AreaKind Kind(u32 vtable, std::string* name) {
    const Addresses& a = *A;
    auto named = [&](AreaKind k, const std::string& n) {
        if (name) *name = n;
        return k;
    };
    if (vtable == a.vt_title) return named(AreaKind::Title, "aTitle");
    if (vtable == a.vt_quest) return named(AreaKind::Quest, "aQuest");
    if (vtable == a.vt_result) return named(AreaKind::Result, "aResult");
    if (vtable >= a.map_first && vtable < a.map_first + a.map_stride * a.maps && (vtable - a.map_first) % a.map_stride == 0) {
        return named(AreaKind::Quest, fmt::format("aMap {}", (vtable - a.map_first) / a.map_stride));
    }
    for (std::size_t i = 0; i < std::size(a.towns); ++i) {
        if (a.towns[i] != 0 && vtable == a.towns[i]) return named(AreaKind::Town, fmt::format("town {}", i));
    }
    return named(AreaKind::Other, fmt::format("area {:08x}", vtable));
}

/// The common interface's object `index` if it is of the class with `vtable`, else 0.
u32 CommonObject(const Guest& g, u32 index, u32 vtable) {
    const u32 ui = g.R32(A->sui);
    const u32 common = Guest::Heap(ui) ? g.R32(ui + A->sui_common) : 0;
    if (!Guest::Heap(common) || g.R32(common) != A->vt_common) return 0;
    const u32 list = g.R32(common + COMMON_LIST);
    const u32 object = Guest::Heap(list) ? g.R32(list + 4 * index) : 0;
    return Guest::Heap(object) && g.R32(object) == vtable ? object : 0;
}

/// The local hunter's unit, or 0: sPlayer's unit for this console's player number.
u32 LocalPlayer(const Guest& g) {
    const u32 control = g.R32(A->sgame_control), players = g.R32(A->splayer);
    if (!Guest::Heap(control) || !Guest::Heap(players)) return 0;
    const u32 number = g.R32(control + GC_PLAYER);
    if (number > 3) return 0;
    const u32 unit = g.R32(players + SPLAYER_UNITS + 4 * number);
    return Guest::Heap(unit) ? unit : 0;
}

/// The quest's Item Shortcuts panel on the touch screen: its cell (MH4U's slot numbers: 0-2 the left column from the top,
/// 3-5 the right one) and whether it is the wide one, and its part of the touch screen (fractions); false when the
/// player's scheme has none (or the panels are not made: out of quests).
bool ItemShortcuts(const Guest& g, int* slot, bool* wide, float rect[4]) {
    const Addresses& a = *A;
    const u32 ui = g.R32(a.sui);
    if (!Guest::Heap(ui)) return false;
    u32 hud = 0;
    for (u32 o = 0x80; o < 0x100 && hud == 0; o += 4) {  // (uUIHud among sUI's units: XX's +0xa8)
        const u32 unit = g.R32(ui + o);
        if (Guest::Heap(unit) && g.R32(unit) == a.vt_hud) hud = unit;
    }
    const u32 objects = hud ? g.R32(hud + UI_OBJECTS) : 0;
    const u32 panels = Guest::Heap(objects) ? g.R32(objects + 4 * a.hud_panels) : 0;
    if (!Guest::Heap(panels) || g.R32(panels) != a.vt_custom_panel) return false;
    const u32 f = a.ui_field;
    const u32 slots = g.R32(panels + f + CUSTOM_SLOTS), count = g.R32(panels + f + CUSTOM_SLOTS + 4);
    if (!Guest::Heap(slots) || count > 6) return false;
    const auto f32 = [&g](u32 at) {
        const u32 w = g.R32(at);
        float v;
        std::memcpy(&v, &w, 4);
        return v;
    };
    bool found = false;
    for (u32 i = 0; i < count; ++i) {
        const u32 cell = g.R32(slots + 4 * i);
        if (!Guest::Heap(cell) || g.R32(cell) != a.vt_arrange_panel) continue;
        const u32 type = g.R32(cell + f + ARRANGE_TYPE);
        if (type != PANEL_ITEMS_S && type != PANEL_ITEMS_L) continue;
        const bool l = type == PANEL_ITEMS_L;
        if (found && !l) continue;  // (both kinds: the wide one, more items)
        const float x = f32(cell + f + ARRANGE_MIDDLE), y = f32(cell + f + ARRANGE_MIDDLE + 4);
        if (!(x > 0.0f && x < 320.0f && y > 0.0f && y < 240.0f)) continue;
        const float w = (l ? 2 : 1) * PANEL_CELL_W;
        const float left = x - w * 0.5f, top = PANELS_TOP + y - PANEL_CELL_H * 0.5f;
        rect[0] = std::clamp(left / 320.0f, 0.0f, 1.0f);
        rect[1] = std::clamp(top / 240.0f, 0.0f, 1.0f);
        rect[2] = std::clamp((left + w) / 320.0f, 0.0f, 1.0f);
        rect[3] = std::clamp((top + PANEL_CELL_H) / 240.0f, 0.0f, 1.0f);
        const int row = std::clamp(static_cast<int>((y - PANEL_CELL_H * 0.5f) / PANEL_CELL_H + 0.5f), 0, 2);
        *slot = (l || x < PANEL_CELL_W ? 0 : 3) + row;
        *wide = l;
        found = true;
        if (l) break;
    }
    return found;
}

/// The quest's Map panel on the touch screen (two cells one above the other): its part of the touch screen (fractions);
/// false when the player's scheme has none (or the panels are not made). The single screen shows it on the main screen.
bool MapPanel(const Guest& g, float rect[4]) {
    const Addresses& a = *A;
    const u32 ui = g.R32(a.sui);
    if (!Guest::Heap(ui)) return false;
    u32 hud = 0;
    for (u32 o = 0x80; o < 0x100 && hud == 0; o += 4) {
        const u32 unit = g.R32(ui + o);
        if (Guest::Heap(unit) && g.R32(unit) == a.vt_hud) hud = unit;
    }
    const u32 objects = hud ? g.R32(hud + UI_OBJECTS) : 0;
    const u32 panels = Guest::Heap(objects) ? g.R32(objects + 4 * a.hud_panels) : 0;
    if (!Guest::Heap(panels) || g.R32(panels) != a.vt_custom_panel) return false;
    const u32 f = a.ui_field;
    const u32 slots = g.R32(panels + f + CUSTOM_SLOTS), count = g.R32(panels + f + CUSTOM_SLOTS + 4);
    if (!Guest::Heap(slots) || count > 6) return false;
    for (u32 i = 0; i < count; ++i) {
        const u32 cell = g.R32(slots + 4 * i);
        if (!Guest::Heap(cell) || g.R32(cell) != a.vt_arrange_panel || g.R32(cell + f + ARRANGE_TYPE) != PANEL_MAP) continue;
        const u32 xw = g.R32(cell + f + ARRANGE_MIDDLE), yw = g.R32(cell + f + ARRANGE_MIDDLE + 4);
        float x, y;
        std::memcpy(&x, &xw, 4);
        std::memcpy(&y, &yw, 4);
        if (!(x > 0.0f && x < 320.0f && y > 0.0f && y < 240.0f)) continue;
        const float left = x - PANEL_CELL_W * 0.5f, top = PANELS_TOP + y - PANEL_CELL_H;
        rect[0] = std::clamp(left / 320.0f, 0.0f, 1.0f);
        rect[1] = std::clamp(top / 240.0f, 0.0f, 1.0f);
        rect[2] = std::clamp((left + PANEL_CELL_W) / 320.0f, 0.0f, 1.0f);
        rect[3] = std::clamp((top + 2.0f * PANEL_CELL_H) / 240.0f, 0.0f, 1.0f);
        return true;
    }
    return false;
}

/// The weapon number of a hunter's class (uPlayerQuestNN), -1 for any other class.
int WeaponOf(u32 vtable) {
    for (int i = 0; i < 16; ++i) {
        if (A->hunters[i] != 0 && A->hunters[i] == vtable) return i;
    }
    return -1;
}

}  // namespace

u32 QuestHunter(const Guest& g, int* weapon) {
    const u32 hunter = A != nullptr ? LocalPlayer(g) : 0;
    const int w = hunter ? WeaponOf(g.R32(hunter)) : -1;
    if (weapon) *weapon = w;
    return w >= 0 ? hunter : 0;
}

void Reset(Version version) {
    A = version == Version::Xx14 ? &XX14 : version == Version::Xx10 ? &XX10 : version == Version::Gen ? &GEN : nullptr;
    described.clear();
    last = Hooks::GameState{};
    g_village = g_map = -1;
}

void Place(int* village, int* map) {
    if (village) *village = g_village;
    if (map) *map = g_map;
}

// (Hunter) sPlayer keeps a record per hunter, 0x488 bytes apart from +0x4a8 in XX v1.4 (seen in the PC game's dumps of
// KHORNE's save, in a town and in a quest): the hunter's unit*, then at +0x08 its name (UTF-8, 32 bytes with the end) and
// a copy at +0x28, and its Hunter Rank, a u16, 0x40 after the name (the MHGU port's player data: +0x514 the name, +0x554
// the HR, the same engine). The local hunter's record is the one holding the local unit (sPlayer +0x14 by sGameControl
// +0x28's player number): looked for in sPlayer's first records, so that a version whose sPlayer starts elsewhere finds it
// too, and nothing is said when none holds it. Generations' record (from +0x4b0, seen the same way with integ2's
// gen_quest save) has its HR first, a u16 at +0x08, and the name after it, at +0x0a (the copy at +0x2a); XX v1.0's is
// XX v1.4's.
constexpr u32 HUNTER_RECORDS_FROM = SPLAYER_UNITS + 4 * 4, HUNTER_RECORDS_TO = 0x2000;  // (past the four units)
constexpr u32 RECORD_NAME = 0x08, NAME_BYTES = 32, NAME_TO_HR = 0x40;
constexpr u32 GEN_RECORD_NAME = 0x0a, GEN_RECORD_HR = 0x08;

bool Hunter(const Guest& g, std::string* name, int* hr) {
    if (A == nullptr) return false;
    const u32 players = g.R32(A->splayer), control = g.R32(A->sgame_control);
    if (!Guest::Heap(players) || !Guest::Heap(control)) return false;
    const u32 number = g.R32(control + GC_PLAYER);
    const u32 unit = number < 4 ? g.R32(players + SPLAYER_UNITS + 4 * number) : 0;
    if (!Guest::Heap(unit)) return false;
    for (u32 off = HUNTER_RECORDS_FROM; off < HUNTER_RECORDS_TO; off += 4) {
        if (g.R32(players + off) != unit) continue;
        const bool gen = A == &GEN;
        const u32 at = players + off + (gen ? GEN_RECORD_NAME : RECORD_NAME);
        std::string s;
        bool text = true;
        for (u32 i = 0; i < NAME_BYTES; ++i) {
            const u8 c = g.R8(at + i);
            if (c == 0) break;
            if (c < 0x20 || c == 0x7f) text = false;  // (not a name: another field holds the unit)
            s += static_cast<char>(c);
        }
        if (!text || s.empty()) continue;
        const u16 rank = g.R16(gen ? players + off + GEN_RECORD_HR : at + NAME_TO_HR);
        if (name) *name = s;
        if (hr) *hr = rank >= 1 && rank <= 999 ? rank : 0;
        return true;
    }
    return false;
}

std::string Describe() {
    return described;
}

u32 QuestHunter(const Guest& g) {
    if (A == nullptr) return 0;
    const u32 hunter = LocalPlayer(g);
    return hunter && WeaponOf(g.R32(hunter)) >= 0 ? hunter : 0;
}

u32 MenuBarPanel(const Guest& g, u32 index) {
    if (A == nullptr) return 0;
    const u32 menu_bar = CommonObject(g, LIST_MENU_BAR, A->vt_menu_bar);
    const u32 panel = menu_bar ? g.R32(menu_bar + A->ui_field + MENU_BAR_PANELS + 4 * index) : 0;
    return Guest::Heap(panel) && g.R32(panel) == A->vt_menu_bar_panel ? panel : 0;
}

u32 GameControl(const Guest& g) {
    if (A == nullptr) return 0;
    const u32 control = g.R32(A->sgame_control);
    return Guest::Heap(control) ? control : 0;
}

u32 QuestArea(const Guest& g) {
    if (A == nullptr) return 0;
    const u32 areas = g.R32(A->sarea);
    const u32 count = Guest::Heap(areas) ? g.R32(areas + AREA_COUNT) : 0;
    for (u32 i = 0; i < count && i < 8; ++i) {
        const u32 area = g.R32(areas + AREA_TABLE + 4 * i);
        if (Guest::Heap(area) && g.R32(area) == A->vt_quest) return area;
    }
    return 0;
}

Hooks::GameState Step(const Guest& g, u32 frame, std::string* area) {
    Hooks::GameState s;
    s.frame = frame;
    if (A == nullptr) return s;
    const Addresses& a = *A;
    const u32 areas = g.R32(a.sarea);
    const u32 count = Guest::Heap(areas) ? g.R32(areas + AREA_COUNT) : 0;
    const u32 top = count >= 1 && count <= 8 ? g.R32(areas + AREA_TABLE + 4 * (count - 1)) : 0;
    const u32 vtable = Guest::Heap(top) ? g.R32(top) : 0;
    const AreaKind kind = vtable ? Kind(vtable, area) : AreaKind::None;
    if (area && kind == AreaKind::None) *area = "no area";
    {  // (Place) the town's aVillage number (XX's towns: the Hub's two, aVillage01..06, aVillage07's two; Generations':
       // the Hub's two, aVillage00..05) and the map's aMap number (XX's first class is aMap01, Generations' aMap00)
        static constexpr int kXxVillages[10] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 7};
        static constexpr int kGenVillages[10] = {0, 0, 99, 1, 2, 3, 4, 5, -1, -1};  // (99: aVillage00, not named)
        const bool gen = A == &GEN;
        if (kind == AreaKind::Town) {
            g_map = -1;
            for (std::size_t i = 0; i < std::size(a.towns); ++i)
                if (a.towns[i] != 0 && vtable == a.towns[i]) g_village = gen ? kGenVillages[i] : kXxVillages[i];
        } else if (kind == AreaKind::Quest) {
            g_village = -1;
            if (vtable >= a.map_first && vtable < a.map_first + a.map_stride * a.maps)
                g_map = static_cast<int>((vtable - a.map_first) / a.map_stride) + (gen ? 0 : 1);
        } else if (kind != AreaKind::None) {
            g_village = g_map = -1;
        }
    }
    const u32 control = g.R32(a.sgame_control);
    const u8 mode = Guest::Heap(control) ? g.R8(control + GC_MODE) : 0;
    const u32 hold = g.R32(a.menu_flag);
    const bool held = hold != 0;  // the game holds the hunter: a window, a talk, a scene
    const u32 talk = CommonObject(g, LIST_TALK, a.vt_talk);
    const u32 menu_bar = CommonObject(g, LIST_MENU_BAR, a.vt_menu_bar);
    const u32 f = a.ui_field;
    const int bar = menu_bar ? g.R8(menu_bar + f + MENU_BAR_MODE) : -1;
    const bool talking = talk && g.R8(talk + f + TALK_OPEN) == 1;
    const u32 key_bar = CommonObject(g, LIST_KEY_BAR, a.vt_key_bar);
    const bool keys_menu = key_bar && g.R8(key_bar + f + KEY_BAR_MENU) == 1;
    const u32 kick = menu_bar ? g.R32(menu_bar + f + MENU_BAR_PANELS + 4 * KICK_PANEL) : 0;
    const int kick_on = Guest::Heap(kick) && g.R32(kick) == a.vt_menu_bar_panel ? g.R8(kick + f + PANEL_ON) : -1;
    int item_slot = -1;  // (the hunter's selected pouch slot, for the log)
    switch (kind) {
    case AreaKind::Title:  // the title, the save's choice, the character's creation
        s.place = Hooks::GameState::PLACE_OTHER;
        s.front_end = 1;
        s.menu = 1;
        break;
    case AreaKind::Town:
        s.place = Hooks::GameState::PLACE_TOWN;
        // a scene the game plays (the arrival in the village) holds the hunter too, but no window is up: not a menu.
        // The facilities' menus don't always set the hold (the Manvil Smithy's lists, the item box's menu, the Hire
        // page: held 0): there the touch screen's menu bar says a menu (2) and the key bar a menu's keys (A Confirm,
        // B Back); at rest the bar is 1 and the keys the panel's (runs e2 of the single screen, XX v1.4)
        // In a hub with others (Connect: Create Hub or Search Hubs) the hold is set all the time, the hunter free or
        // not (the online group's run x1, XX v1.4's hosted Local Play hub: 1 walking about); there the menu bar's
        // panel at rest is the hub's (4), 2 under its own menus (Connect, Chat, Gestures), and a hold over 1 is a
        // window over the one the hub keeps. Read as "held" it put the app in its menu layout for the whole hub
        // (the chat's lines hidden, the menu pad up).
        if (bar == MENU_BAR_HUB) {
            s.menu = (hold > 1 || keys_menu || talking) && mode != MODE_SCENE ? 1 : 0;
        } else {
            s.menu = (held || bar == 2 || keys_menu) && mode != MODE_SCENE ? 1 : 0;
        }
        break;
    case AreaKind::Quest:
        // (the hold is set all through a quest: there the touch screen's Kick says whether the hunter is free; a window
        // of the game's, the START menu, the Item Pouch or the supply box, turns it off)
        s.place = Hooks::GameState::PLACE_QUEST;
        s.menu = kick_on < 0 ? -1 : kick_on == 0 ? 1 : 0;
        break;
    case AreaKind::Result:
        s.place = Hooks::GameState::PLACE_OTHER;
        s.menu = 1;
        break;
    default:  // between two areas (the loading's own areas alone): as it was
        s.place = last.place;
        s.front_end = last.front_end;
        s.menu = last.menu;
        break;
    }
    if (talking && s.place != Hooks::GameState::PLACE_OTHER) s.menu = 1;
    // the touch screen: a menu or a window of the game's on it (its menu bar's mode), or its panel at rest
    if (s.place == Hooks::GameState::PLACE_QUEST) {
        s.touch_menu = s.menu;  // (the quest's touch panels are its menu bar's 2: a window over the hunt takes them)
    } else if (s.place == Hooks::GameState::PLACE_TOWN) {
        s.touch_menu = bar == 2 ? 1 : bar == 1 ? 0 : -1;
    } else if (s.front_end == 1) {
        s.touch_menu = 1;  // (the title's menus, the save's choice and the creation are on the touch screen)
    }
    // the hunter: in a quest a uPlayerQuestNN, its class the weapon
    if (s.place == Hooks::GameState::PLACE_QUEST) {
        const u32 hunter = LocalPlayer(g);
        const int weapon = hunter ? WeaponOf(g.R32(hunter)) : -1;
        if (weapon >= 0) {
            s.weapon = weapon;
            s.ranged = weapon == 10 ? 1 : weapon == 4 || weapon == 6 ? 2 : 0;
            s.bow_type = g.R8(control + a.bow_controls) == 1 ? 1 : 0;  // (the touch controls' shot: R draws with 1)
            s.weapon_drawn = (g.R32(hunter + a.hunter_flags) >> 8) & 1;
            s.action = g.R16(hunter + HUNTER_ACTION);
            // the aim (mhxx-bows.md): a bow's aiming mode, MH4U's numbers (0x565; 0x504 is the walk with the bow out,
            // not an aim: 1.2.1, mhxx_bows.inc); a bowgun's aim (R held: action 0x501 or 0x522 there) by its set and
            // number, as the MHGU port's weapon_aiming
            const u16 set = g.R16(hunter + a.act_set), no = g.R16(hunter + a.act_set + 4);
            if (s.ranged == 1) s.aiming = s.action == 0x565 ? 1 : 0;
            if (s.ranged == 2) s.aiming = (set == 1 && no >= 45 && no <= 48) || (set == 2 && no == 16) ? 1 : 0;
        }
        // the item bar: drawn while the hunter is played (a window over the hunt covers it); a Prowler has none
        s.item_bar_shown = weapon == 15 ? 0 : s.menu == 0 ? 1 : s.menu == 1 ? 0 : -1;
        for (int i = 0; i < 4; ++i) s.item_bar[i] = ITEM_BAR[i];
        if (hunter && weapon >= 0) item_slot = g.R16(hunter + a.hunter_item);
        // the Item Shortcuts panel, while the quest's panels are up (the hunter played: no window over them)
        int slot = -1;
        bool wide = false;
        float rect[4] = {};
        if (s.menu == 0 && ItemShortcuts(g, &slot, &wide, rect)) {
            s.touch_items_slot = slot;
            s.touch_items_wide = wide ? 1 : 0;
            for (int i = 0; i < 4; ++i) s.items_rect[i] = rect[i];
        }
        // the Map panel, likewise (the single screen shows it on the main screen as the HUD's map: mhxx_single.inc)
        float map[4] = {};
        s.map_shown = s.menu == 0 && MapPanel(g, map) ? 1 : 0;
        for (int i = 0; i < 4; ++i) s.map_rect[i] = s.map_shown ? map[i] : 0.0f;
    } else if (s.place >= 0) {
        s.item_bar_shown = 0;  // (no item bar in the towns, the title and the rewards)
    }
    described = fmt::format("mode {} held {} talk {} touch bar {} keys {} kick {}", mode, hold, talking ? 1 : 0, bar,
                            key_bar ? g.R8(key_bar + f + KEY_BAR_MENU) : -1, kick_on);
    if (s.place == Hooks::GameState::PLACE_QUEST) {
        described += fmt::format(" pouch slot {}", item_slot);
        if (s.touch_items_slot >= 0) {
            described += fmt::format(" item shortcuts {}{} at {:.3f} {:.3f} {:.3f} {:.3f}", s.touch_items_slot,
                                     s.touch_items_wide ? " wide" : "", s.items_rect[0], s.items_rect[1], s.items_rect[2],
                                     s.items_rect[3]);
        }
    }
    last = s;
    return s;
}

}  // namespace Port::Xx::Game
