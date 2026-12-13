// The weapon tree's runtime side (weapon_tree.h): what the Smithy shows, the player's weapons and the game's tables.
//
// The game's weapon tables: their places and record formats are those Heavenfall documents for the European
// executable (core/equipment/tables/layout.py and records.py of Heavenfall, by popzol and BlitzWOLF, GPL-3.0:
// https://github.com/popzol/Heavenfall). The tables are byte for byte the same, at the same addresses, in USA v1.3.0
// (Heavenfall's digest of the table regions, c7b1d7b7..., matches this executable's): the addresses below are those
// facts, the code that reads them is this port's own. Their record formats:
// - a melee class: 24 bytes an id from its table's start; the game's own record of the weapon begins 4 bytes in, so its
//   last 4 bytes (sort key, flags, sound) are the first 4 of the next id's: sharpness row +0x06 and level +0x07, price
//   u32 +0x08, attack u16 at +0x0c (the true attack: the game shows it times the class's multiplier), defense +0x0e,
//   affinity s8 +0x0f, element +0x10 and its value / 10 s8 +0x11 (negative: needs Awaken), status +0x12 and +0x13,
//   slots +0x14, rarity index +0x17, flags (the next id's +0x02: a weapon of the game's when its low two bits are 1
//   or 2);
// - a bow or a bowgun: 40 bytes: rarity index +0x04, price u32 +0x08, attack u16 +0x0c, defense +0x0e, slots +0x10,
//   affinity +0x11, element +0x12 and +0x13, status +0x14 and +0x15, flags +0x1c;
// - the upgrades: a record an id (fewer records than weapons: the last ones have none), 24 bytes (4 materials to upgrade
//   into it, u16 item and u16 count each, then the 4 weapons it upgrades into, u16 at +0x10), the insect glaive's 12 (2
//   materials, its one child u16 at +0x08);
// - the create recipes (forged from scratch): 24 bytes each, its equipment type +0x00, its id u16 +0x02 and 4
//   materials from +0x04 (u16 item, u16 count);
// - the sharpness rows: 7 u16 each, where each colour ends (red ... purple); a weapon shows its row up to 150 + 50 x its
//   sharpness level (Heavenfall's gear_weapons.py: MH Generations' level byte / 2 is MH4U's level).
// What forging or upgrading costs is the weapon's price (the Smithy asks it for either).
//
// Where the game is (found for this port, USA v1.3.0, docs/research/weapon-tree.md): in a town the controller cLbMain
// ([0x00edbe90], its class checked by its vtable) runs one facility at a time, its number the byte +0x9788 (the
// facility switch 0x009ecbc0: 4 the Smithy, 0x009ad564). The Smithy keeps its state at +0xb708: +0x00 its state (2 the
// classes, 7 never set, 8 Upgrade...), +0x10 the list's row under the cursor (s16), +0x1c the list's rows, and from
// +0x434 the rows, 20 bytes each: the equipment type +0, the id u16 +4 (as 0x00a38450 reads them for the stats view).
// The save object [0x00fcf7ec] (its data from +0x5c): the weapon worn's type +0x9c and id +0x9e; the equipment box
// from the data's +0x173e, 0x1c bytes a slot, 1100 slots and 200 more for each of the data's +0xf220 bits 0x40 and
// 0x80 (0x00c1e7b4), each slot's type at +0 and id at +2.
#include "weapon_tree.h"

#include "game_addr.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <fmt/format.h>

extern "C" {
#include "recomp.h"
}

namespace Port::WeaponTree {

namespace {

// (game addresses: GameAddr, port/src/game_addr.h and config/port_addresses.txt; USA v1.3.0's values)
GameAddr LOBBY{0x00edbe90};         // cLbMain*: the towns' controller (null in quests)
GameAddr VT_CLBMAIN{0x00e6b544};    // its vtable
GameAddr SAVE{0x00fcf7ec};          // the save object*
GameAddr GAME_CONTROL{0x00fb6b7c};  // sGameControl*
GameAddr WEAPON_RECIPES{0x00f51dfc};  // the weapons' create recipes, 565 of 24 bytes
GameAddr WEAPON_SHARPNESS{0x00f581e4};  // the sharpness rows, 119 of 14 bytes
// each class's stats table and upgrade table, in equipment type order (7 the great sword ... 20 the charge blade)
GameAddr GS_STATS{0x00f70850}, GS_UP{0x00f61fea};
GameAddr SNS_STATS{0x00f71f60}, SNS_UP{0x00f6354a};
GameAddr HAMMER_STATS{0x00f73688}, HAMMER_UP{0x00f64b52};
GameAddr LANCE_STATS{0x00f74db0}, LANCE_UP{0x00f660fa};
GameAddr LBG_STATS{0x00f7f894}, LBG_UP{0x00f6e662};
GameAddr HBG_STATS{0x00f7e00c}, HBG_UP{0x00f6d912};
GameAddr LS_STATS{0x00f761f0}, LS_UP{0x00f6870a};
GameAddr SA_STATS{0x00f77738}, SA_UP{0x00f69a72};
GameAddr GL_STATS{0x00f789c8}, GL_UP{0x00f673ba};
GameAddr BOW_STATS{0x00f8157c}, BOW_UP{0x00f6f682};
GameAddr DB_STATS{0x00f79e80}, DB_UP{0x00f6ab82};
GameAddr HH_STATS{0x00f7b3f8}, HH_UP{0x00f6bf92};
GameAddr IG_STATS{0x00f7c550}, IG_UP{0x00f569ac};
GameAddr CB_STATS{0x00f7d450}, CB_UP{0x00f6cf9a};

struct ClassTable {
    GameAddr& stats;
    int count;
    GameAddr& upgrades;
    int upgrade_count;
    float multiplier;  // the attack shown, of the true one
    bool ranged;
    bool short_upgrades;  // the insect glaive's: 12 bytes, one child
};
const ClassTable kTables[kClasses] = {
    {GS_STATS, 246, GS_UP, 228, 4.8f, false, false},      // 7 great sword
    {SNS_STATS, 247, SNS_UP, 235, 1.4f, false, false},    // 8 sword and shield
    {HAMMER_STATS, 247, HAMMER_UP, 231, 5.2f, false, false},  // 9 hammer
    {LANCE_STATS, 216, LANCE_UP, 200, 2.3f, false, false},    // 10 lance
    {LBG_STATS, 185, LBG_UP, 172, 1.3f, true, false},     // 11 light bowgun
    {HBG_STATS, 157, HBG_UP, 142, 1.5f, true, false},     // 12 heavy bowgun
    {LS_STATS, 227, LS_UP, 207, 3.3f, false, false},      // 13 long sword
    {SA_STATS, 198, SA_UP, 182, 5.4f, false, false},      // 14 switch axe
    {GL_STATS, 221, GL_UP, 206, 2.3f, false, false},      // 15 gunlance
    {BOW_STATS, 206, BOW_UP, 190, 1.2f, true, false},     // 16 bow
    {DB_STATS, 229, DB_UP, 214, 1.4f, false, false},      // 17 dual blades
    {HH_STATS, 185, HH_UP, 171, 5.2f, false, false},      // 18 hunting horn
    {IG_STATS, 160, IG_UP, 134, 3.1f, false, true},       // 19 insect glaive
    {CB_STATS, 125, CB_UP, 101, 3.6f, false, false},      // 20 charge blade
};
constexpr int kRecipes = 565, kSharpnessRows = 119;
// FNV-1a of every region above (the melee tables with the 4 bytes past their last id, then the upgrades, the create
// recipes and the sharpness rows): the game's own tables (computed on USA v1.3.0's code.bin, sha1 c9225f87...)
constexpr std::uint64_t kTablesDigest = 0x85f3097e62b06025ull;

constexpr u32 LOBBY_FACILITY = 0x9788;  // u8: the facility the town runs (4 the Smithy)
constexpr u8 FACILITY_SMITHY = 4;
constexpr u32 SMITHY = 0xb708;          // the Smithy's state block
constexpr u32 SMITHY_STATE = 0x00, SMITHY_ROW = 0x10, SMITHY_ROWS = 0x1c, SMITHY_LIST = 0x434, SMITHY_ROW_SIZE = 20;
constexpr int kMaxRows = 400;
constexpr u32 SAVE_DATA = 0x5c, SAVE_WORN = 0x9c;
constexpr u32 BOX_AT = 0x173e, BOX_SLOT = 0x1c, BOX_FLAGS = 0xf220;
constexpr u32 GAME_CONTROL_LANGUAGE = 0x11;  // u8: the game's language (hunt_aids.cpp)
constexpr int kBoxEvery = 30;  // in the Smithy: the box read again every this many frames

struct Options {
    bool on = true;
    bool trace = false;
    std::uint32_t states = ~0u;  // weapon_tree_states: the Smithy's states (bits 0-31) whose list's weapon shows
};
Options options;
std::atomic<bool> reveal{false};  // (v11, D4) weapon_tree_reveal: the whole line named, no "?" (weapon_tree_view.h Build)
void (*log_line)(const std::string&) = nullptr;
std::atomic<std::string (*)(int, int, int)> name_of{nullptr};  // SetNames
std::atomic<void (*)(int)> prepare_names{nullptr};
std::atomic<std::string (*)(int, int)> item_of{nullptr};
std::atomic<bool (*)(int, std::vector<std::uint8_t>*, int*)> icons_of{nullptr};

void Log(const std::string& line) {
    if (log_line != nullptr) log_line(line);
}

bool IsOn(const std::string& v) {
    return v == "1" || v == "true" || v == "on" || v == "yes";
}
bool IsOff(const std::string& v) {
    return v == "0" || v == "false" || v == "off" || v == "no";
}

bool HeapPointer(u32 p) {
    return p >= 0x08000000 && p < 0x10000000 && (p & 3) == 0;
}

// ── What the frames publish, under the mutex
std::mutex mutex;
Smithy smithy;                                   // Current()
std::vector<weapon_tree::Class> classes;         // the tables, by class (no names), once read
bool tables_known = false;                       // read, and the game's own
std::vector<std::vector<std::uint8_t>> owned(kClasses);  // by class, by id: a copy in the box (MHXX: its highest level)
int worn_type = -1, worn_id = -1;
int worn_level = 0;                              // (MHXX, Generations)

// ── The emulation thread's own
bool tables_read = false;
std::uint32_t frames = 0, box_at = 0;
int last_type = -1, last_id = -1, last_state = -1;

// A recipe's `n` materials from `at` (u16 item, u16 count each): the items' ids (Tree names them)
void Materials(RCtx* ctx, u32 at, int n, weapon_tree::Recipe* out) {
    for (int k = 0; k < n; ++k) {
        const int item = static_cast<int>(rd16(ctx, at + 4 * k)), count = static_cast<int>(rd16(ctx, at + 4 * k + 2));
        if (item <= 0 || count <= 0) continue;
        weapon_tree::Material m;
        m.item = item, m.count = count;
        out->items.push_back(m);
    }
}

int ElementOf(int type) {  // the tables' element numbers: 1 fire, 2 water, 3 thunder, 4 dragon, 5 ice
    switch (type) {
    case 1: return weapon_tree::kFire;
    case 2: return weapon_tree::kWater;
    case 3: return weapon_tree::kThunder;
    case 4: return weapon_tree::kDragon;
    case 5: return weapon_tree::kIce;
    default: return weapon_tree::kElementNone;
    }
}
int StatusOf(int type) {  // 1 poison, 2 paralysis, 3 sleep, 4 blast
    switch (type) {
    case 1: return weapon_tree::kPoison;
    case 2: return weapon_tree::kParalysis;
    case 3: return weapon_tree::kSleep;
    case 4: return weapon_tree::kBlast;
    default: return weapon_tree::kElementNone;
    }
}

std::uint64_t Digest(RCtx* ctx) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    auto add = [&](u32 at, u32 size) {
        for (u32 i = 0; i < size; ++i) h = (h ^ rd8(ctx, at + i)) * 0x100000001b3ull;
    };
    for (const ClassTable& t : kTables) {
        add(t.stats, t.count * (t.ranged ? 40 : 24) + (t.ranged ? 0 : 4));
        add(t.upgrades, t.upgrade_count * (t.short_upgrades ? 12 : 24));
    }
    add(WEAPON_RECIPES, kRecipes * 24);
    add(WEAPON_SHARPNESS, kSharpnessRows * 14);
    return h;
}

// The game's tables, once: every class's weapons, their upgrades and which are forged from scratch.
void ReadTables(RCtx* ctx) {
    tables_read = true;
    const std::uint64_t digest = Digest(ctx);
    if (digest != kTablesDigest) {
        Log(fmt::format("weapon tree: the game's weapon tables are not the ones known (digest {:016x}): the Smithy's "
                        "tree is off", digest));
        return;
    }
    std::vector<weapon_tree::Class> out(kClasses);
    for (int c = 0; c < kClasses; ++c) {
        const ClassTable& t = kTables[c];
        std::vector<weapon_tree::Weapon>& ws = out[c].weapons;
        ws.resize(t.count);
        for (int id = 0; id < t.count; ++id) {
            weapon_tree::Weapon& w = ws[id];
            const u32 r = t.stats + id * (t.ranged ? 40 : 24);
            const u32 flags = t.ranged ? rd8(ctx, r + 0x1c) : rd8(ctx, r + 24 + 2);
            w.real = (flags & 3) == 1 || (flags & 3) == 2;
            if (!w.real) continue;
            const int stored = static_cast<int>(rd16(ctx, r + 0x0c));
            w.attack = static_cast<int>(std::lround(stored * t.multiplier));
            int element, element_value, status, status_value;
            const int price = static_cast<int>(rd32(ctx, r + 0x08));
            w.defense = rd8(ctx, r + 0x0e);
            if (t.ranged) {
                w.rarity = rd8(ctx, r + 0x04) + 1;
                w.slots = rd8(ctx, r + 0x10);
                w.affinity = static_cast<s8>(rd8(ctx, r + 0x11));
                element = rd8(ctx, r + 0x12), element_value = static_cast<s8>(rd8(ctx, r + 0x13));
                status = rd8(ctx, r + 0x14), status_value = static_cast<s8>(rd8(ctx, r + 0x15));
                if (c == 11 - kFirstType || c == 12 - kFirstType) element = status = 0;  // (bowguns: ammo instead)
            } else {
                w.rarity = rd8(ctx, r + 0x17) + 1;
                w.slots = rd8(ctx, r + 0x14);
                w.affinity = static_cast<s8>(rd8(ctx, r + 0x0f));
                element = rd8(ctx, r + 0x10), element_value = static_cast<s8>(rd8(ctx, r + 0x11));
                status = rd8(ctx, r + 0x12), status_value = static_cast<s8>(rd8(ctx, r + 0x13));
                const int row = rd8(ctx, r + 0x06), level = rd8(ctx, r + 0x07);
                if (row < kSharpnessRows && level <= 6) {  // (the row up to its level's cut)
                    for (int k = 0; k < 7; ++k)
                        w.sharpness.push_back(std::min<int>(rd16(ctx, WEAPON_SHARPNESS + 14 * row + 2 * k), 150 + 50 * level));
                }
            }
            const bool has_element = ElementOf(element) != weapon_tree::kElementNone && element_value != 0;
            const bool has_status = StatusOf(status) != weapon_tree::kElementNone && status_value != 0;
            if (has_element) {
                w.element = ElementOf(element), w.element_value = std::abs(element_value) * 10;
                w.element_hidden = element_value < 0;
            }
            if (has_status) {
                int& kind = has_element ? w.element2 : w.element;
                int& value = has_element ? w.element2_value : w.element_value;
                kind = StatusOf(status), value = std::abs(status_value) * 10;
                if (!has_element) w.element_hidden = status_value < 0;
            }
            if (id < t.upgrade_count) {
                const u32 u = t.upgrades + id * (t.short_upgrades ? 12 : 24);
                const int kids = t.short_upgrades ? 1 : 4;
                for (int k = 0; k < kids; ++k) {
                    const int child = static_cast<int>(rd16(ctx, u + (t.short_upgrades ? 8 : 16) + 2 * k));
                    if (child > 0 && child < t.count) w.children.push_back(child);
                }
                Materials(ctx, u, t.short_upgrades ? 2 : 4, &w.upgrade);
                if (!w.upgrade.items.empty()) w.upgrade.zenny = price;
            }
            w.create.zenny = price;  // (kept for a create recipe: the recipes below)
        }
    }
    for (int i = 0; i < kRecipes; ++i) {
        const u32 r = WEAPON_RECIPES + 24 * i;
        const int type = rd8(ctx, r), id = static_cast<int>(rd16(ctx, r + 2));
        const int c = type - kFirstType;
        if (c >= 0 && c < kClasses && id >= 0 && id < static_cast<int>(out[c].weapons.size())) {
            weapon_tree::Weapon& w = out[c].weapons[id];
            w.forge = true;
            if (w.create.items.empty()) Materials(ctx, r + 4, 4, &w.create);
        }
    }
    for (int c = 0; c < kClasses; ++c) {
        if (!kTables[c].ranged) out[c].sharpness_full = 450;
        for (weapon_tree::Weapon& w : out[c].weapons)
            if (!w.forge) w.create = weapon_tree::Recipe{};  // (its price only where a create recipe is)
    }
    int count = 0;
    for (const auto& c : out)
        count += static_cast<int>(std::count_if(c.weapons.begin(), c.weapons.end(), [](const auto& w) { return w.real; }));
    Log(fmt::format("weapon tree: the game's weapon tables read ({} weapons in 14 classes)", count));
    std::lock_guard lock(mutex);
    classes = std::move(out);
    tables_known = true;
}

// The box's weapons and the one worn.
void ReadBox(RCtx* ctx) {
    const u32 save = rd32(ctx, SAVE);
    if (!HeapPointer(save)) return;
    const u32 data = save + SAVE_DATA;
    const u32 bits = rd32(ctx, data + BOX_FLAGS);
    const u32 slots = 1100 + ((bits & 0x40) ? 200 : 0) + ((bits & 0x80) ? 200 : 0);
    std::vector<std::vector<std::uint8_t>> had(kClasses);
    for (int c = 0; c < kClasses; ++c) had[c].assign(kTables[c].count, 0);
    for (u32 i = 0; i < slots; ++i) {
        const u32 slot = data + BOX_AT + i * BOX_SLOT;
        const int c = static_cast<int>(rd8(ctx, slot)) - kFirstType;
        if (c < 0 || c >= kClasses) continue;
        const int id = static_cast<int>(rd16(ctx, slot + 2));
        if (id > 0 && id < kTables[c].count) had[c][id] = 1;
    }
    const int wt = rd8(ctx, save + SAVE_WORN), wid = static_cast<int>(rd16(ctx, save + SAVE_WORN + 2));
    std::lock_guard lock(mutex);
    owned = std::move(had);
    worn_type = wt, worn_id = wid;
}

bool mh3u = false;  // (SetMh3u: an MH3U library, its own tables and Smithy)

#include "weapon_tree_mh3u.inc"

// MH3U: its tables, once (weapon_tree_mh3u.inc)
void ReadTablesMh3u(RCtx* ctx) {
    tables_read = true;
    std::vector<weapon_tree::Class> out;
    int count = 0;
    if (!mh3u_tables::Read(ctx, &out, &count)) {
        Log("weapon tree: MH3U's weapon tables are not where they are known to be: the Smithy's tree is off");
        return;
    }
    for (auto& c : out) {  // (a melee class's bar is 450 long, as MH4U's: weapon_tree_mh3u.inc)
        const bool bars = std::any_of(c.weapons.begin(), c.weapons.end(), [](const auto& w) { return !w.sharpness.empty(); });
        c.sharpness_full = bars ? 450 : 0;
    }
    Log(fmt::format("weapon tree: MH3U's weapon tables read ({} weapons in 12 classes)", count));
    std::lock_guard lock(mutex);
    classes = std::move(out);
    tables_known = true;
}

// MH3U: the box's weapons and the one worn (weapon_tree_mh3u.inc)
void ReadBoxMh3u(RCtx* ctx) {
    std::vector<std::vector<std::uint8_t>> had;
    int wt = -1, wid = -1;
    if (!mh3u_tables::ReadBox(ctx, &had, &wt, &wid)) return;
    std::lock_guard lock(mutex);
    owned = std::move(had);
    worn_type = wt, worn_id = wid;
}

void Publish(bool shown, int type, int id, int language, int level = 0) {
    std::lock_guard lock(mutex);
    if (shown != smithy.shown || type != smithy.type || id != smithy.id || level != smithy.level) ++smithy.serial;
    smithy.shown = shown, smithy.type = type, smithy.id = id, smithy.language = language, smithy.level = level;
}

#include "weapon_tree_xx.inc"

// MHXX, Generations: the box's weapons (by the port's type, by base: the highest level had) and the one worn
void ReadBoxXx(RCtx* ctx) {
    using namespace xx_tree;
    std::vector<std::vector<std::uint8_t>> had(kClasses, std::vector<std::uint8_t>(256, 0));
    const u32 box = rd32(ctx, A->equip_box);
    int cls, base, level;
    if (Heap(box)) {
        for (u32 i = 0; i < A->box_count; ++i) {
            if (!WeaponOf(ctx, box + BOX_FIRST + i * A->equip_size, &cls, &base, &level)) continue;
            std::uint8_t& h = had[TypeOf(cls) - kFirstType][base];
            h = static_cast<std::uint8_t>(std::max<int>(h, std::min(level, 255)));
        }
    }
    int wt = -1, wid = -1, wl = 0;
    const u32 player = rd32(ctx, A->splayer);
    if (A->worn != 0 && Heap(player) && WeaponOf(ctx, player + A->worn, &cls, &base, &level))
        wt = TypeOf(cls), wid = base, wl = level;
    std::lock_guard lock(mutex);
    owned = std::move(had);
    worn_type = wt, worn_id = wid, worn_level = wl;
}

// MHXX, Generations: the tree of the Smithy's weapon (`now`), as the MHGU port builds it from the same tables: each base
// one weapon at the level had (the Smithy's, the one worn, the highest in the box; none for the others), its children
// the bases it upgrades into, and where it comes from (the level of its parent that upgrades into it)
bool TreeXx(const Smithy& now, const std::vector<std::uint8_t>& had, int worn, int worn_lv, weapon_tree::Class* cls,
            weapon_tree::View* view) {
    using namespace xx_tree;
    const std::shared_ptr<const Tables> t = CurrentTables();
    const int c = ClassOf(now.type);
    if (!t || c < 0 || c >= static_cast<int>(t->classes.size())) return false;
    const std::vector<Base>& bases = t->classes[c];
    const int n = static_cast<int>(bases.size());
    if (now.id <= 0 || now.id >= n || !bases[now.id].real) return false;
    cls->weapons.assign(n, weapon_tree::Weapon{});
    std::vector<std::uint8_t> have(n, 0);
    for (int i = 0; i < n; ++i) {
        const Base& b = bases[i];
        weapon_tree::Weapon& w = cls->weapons[i];
        w.real = b.real;
        if (!b.real) continue;
        const int box_level = i < static_cast<int>(had.size()) ? had[i] : 0;
        have[i] = box_level != 0;
        int level = i == now.id ? now.level : 0;
        if (i == worn) level = std::max(level, worn_lv);
        level = std::clamp(std::max(level, box_level), 0, static_cast<int>(b.levels.size()));
        w.level = level, w.levels = static_cast<int>(b.levels.size());
        w.name = level == w.levels && !b.final_name.empty() && b.final_name != "(None)" ? b.final_name : b.name;
        const Level& l = b.levels[std::max(level, 1) - 1];
        w.attack = l.attack, w.affinity = l.affinity, w.slots = l.slots, w.defense = l.defense;
        w.element = ElementXx(b.element), w.element_value = w.element ? l.element_value : 0;
        w.element2 = ElementXx(b.element2), w.element2_value = w.element2 ? l.element2_value : 0;
        w.forge = b.forge, w.rarity = b.rarity;
        if (l.sharpness >= 0 && static_cast<std::size_t>(l.sharpness) < t->sharpness.size())
            for (int k = 0; k < 7; ++k) w.sharpness.push_back(std::min(t->sharpness[l.sharpness][k], l.cut));
        w.create = b.create, w.upgrade = b.levels[0].recipe;
        if (level >= 1 && level < w.levels) w.next = b.levels[level].recipe;  // (its next level's, when it is had)
        if (w.upgrade.level == 1) w.upgrade.level = 0;
        for (const auto& k : b.kids) w.children.push_back(k.second);
    }
    cls->sharpness_full = 450;
    for (int i = 0; i < n; ++i)  // (the level of its parent that upgrades into it)
        for (const auto& k : bases[i].kids)
            if (k.second < n && cls->weapons[k.second].from_level == 0) cls->weapons[k.second].from_level = k.first;
    *view = weapon_tree::Build(*cls, now.id, have, worn, reveal.load(std::memory_order_relaxed));
    return !view->nodes.empty();
}

// MHXX, Generations: once a frame (weapon_tree.cpp's Frame)
void FrameXx(RCtx* ctx) {
    using namespace xx_tree;
    const u32 control = rd32(ctx, A->game_control);
    const int language = version == 3 ? (Heap(control) ? static_cast<int>(rd8(ctx, control + GEN_LANGUAGE)) : -1) : 0;
    const u32 sm = FindSmithy(ctx, frames);
    if (sm == 0) {
        if (last_state != -1) {
            if (options.trace) Log(fmt::format("weapon tree: f{} the Smithy closed", frames));
            last_state = last_type = last_id = -1;
            Publish(false, -1, -1, -1);
        }
        return;
    }
    {  // (the tables, on the platform's thread: asked while this language's are missing, at most every 300 frames)
        static u32 asked_at = 0;
        const std::shared_ptr<const Tables> t = CurrentTables();
        const auto prepare = prepare_names.load();
        if (prepare != nullptr && language >= 0 && (!t || t->language != language) &&
            (asked_at == 0 || frames - asked_at >= 300)) {
            asked_at = frames;
            prepare(language);
        }
    }
    const int state = rd8(ctx, sm + A->smithy_state);
    int cls = -1, base = -1, level = 0, type = -1;
    // (its menu and its classes keep the last weapon shown: by default Forge's lists and Upgrade's only)
    const std::uint32_t states = options.states == ~0u ? kXxStates : options.states;
    if (A->smithy_shown != 0 && state < 32 && (states >> state & 1) &&
        WeaponOf(ctx, sm + A->smithy_shown, &cls, &base, &level))
        type = TypeOf(cls);
    if (type < 0) base = -1, level = 0;
    static int last_level = 0;
    const bool changed = type != last_type || base != last_id || level != last_level;
    if (changed || frames - box_at >= kBoxEvery) {
        ReadBoxXx(ctx);
        box_at = frames;
    }
    static int last_sub = -1;
    const int sub = rd8(ctx, sm + A->smithy_state + 1);
    if (options.trace && (state != last_state || sub != last_sub || changed)) {
        Log(fmt::format("weapon tree: f{} Smithy {:08x} state {} sub {}: {}", frames, sm, state, sub,
                        type < 0 ? std::string("no weapon")
                                 : fmt::format("type {} (class {:02d}) base {} level {}", type, cls, base, level)));
    }
    last_state = state, last_sub = sub, last_type = type, last_id = base, last_level = level;
    // (the button only once the tables are there: a tap before would open nothing)
    Publish(type >= 0 && CurrentTables() != nullptr, type, base, language, level);
    if (options.trace && changed && type >= 0) {
        weapon_tree::Class c;
        weapon_tree::View view;
        int t = 0;
        if (Tree(&c, &view, &t)) {
            const weapon_tree::Weapon& w = c.weapons[base];
            Log(fmt::format("weapon tree: the tree of type {} base {} level {} ({} nodes, {} columns, {} rows):\n{}"
                            "weapon tree: {} Lv {}/{} attack {} affinity {} element {} {} slots {} defense {} rarity {} "
                            "forge {}z, upgrade {}z, next {}z{}", t, base, level, view.nodes.size(), view.columns,
                            view.rows, weapon_tree::Text(c, view), w.name, w.level, w.levels, w.attack, w.affinity,
                            w.element, w.element_value, w.slots, w.defense, w.rarity, w.create.zenny, w.upgrade.zenny,
                            w.next.zenny, w.next.points.empty() ? "" : " and " + w.next.points));
        } else {
            Log(fmt::format("weapon tree: no tree for type {} base {} (the tables {})", type, base,
                            CurrentTables() ? "have no such weapon" : "not read yet"));
        }
    }
}

}  // namespace

Smithy Current() {
    std::lock_guard lock(mutex);
    return smithy;
}

bool Tree(weapon_tree::Class* cls, weapon_tree::View* view, int* type) {
    Smithy now;
    std::vector<std::uint8_t> had;
    int worn = -1;
    if (xx_tree::A != nullptr) {  // MHXX, Generations: the game's files, with levels (weapon_tree_xx.inc)
        int worn_lv = 0;
        {
            std::lock_guard lock(mutex);
            if (!smithy.shown || smithy.type < kFirstType || smithy.type >= kFirstType + kClasses) return false;
            now = smithy;
            had = owned[now.type - kFirstType];
            if (worn_type == now.type) worn = worn_id, worn_lv = worn_level;
        }
        if (!TreeXx(now, had, worn, worn_lv, cls, view)) return false;
        *type = now.type;
        return true;
    }
    {
        std::lock_guard lock(mutex);
        if (!smithy.shown || !tables_known) return false;
        now = smithy;
        const int c = now.type - kFirstType;
        *cls = classes[c];
        had = owned[c];
        worn = worn_type == now.type ? worn_id : -1;
    }
    const auto name = name_of.load();
    const auto item = item_of.load();
    for (int id = 0; id < static_cast<int>(cls->weapons.size()); ++id) {
        weapon_tree::Weapon& w = cls->weapons[id];
        if (!w.real) continue;
        if (name != nullptr) w.name = name(now.language, now.type, id);
        for (weapon_tree::Recipe* r : {&w.create, &w.upgrade})
            for (weapon_tree::Material& m : r->items)
                if (item != nullptr) m.name = item(now.language, m.item);
    }
    *view = weapon_tree::Build(*cls, now.id, had, worn, reveal.load(std::memory_order_relaxed));
    *type = now.type;
    return !view->nodes.empty();
}

bool SetOption(const std::string& key, const std::string& value) {
    if (key == "weapon_tree") {
        options.on = !IsOff(value);
        if (!options.on) Publish(false, -1, -1, -1);
    } else if (key == "weapon_tree_states") {  // (tests: "all", or the states, "3 8")
        options.states = 0;
        std::size_t at = 0;
        while (at < value.size()) {
            const std::size_t end = value.find_first_of(" ,", at);
            const std::string word = value.substr(at, end == std::string::npos ? std::string::npos : end - at);
            if (word == "all") options.states = ~0u;
            else if (!word.empty() && word.find_first_not_of("0123456789") == std::string::npos && std::stoi(word) < 32)
                options.states |= 1u << std::stoi(word);
            if (end == std::string::npos) break;
            at = end + 1;
        }
    } else if (key == "weapon_tree_trace") {
        options.trace = IsOn(value);
    } else if (key == "weapon_tree_reveal") {  // (v11, D4: off unless on)
        reveal.store(IsOn(value), std::memory_order_relaxed);
    } else {
        return false;
    }
    return true;
}

bool On() {
    return options.on;
}

void SetMh3u(bool on) {
    mh3u = on;
}

void SetXx(int version, bool spanish_patch) {
    xx_tree::version = version;
    xx_tree::spanish_patch = version == 1 && spanish_patch;
    xx_tree::A = version == 1 ? &xx_tree::kXx14 : version == 2 ? &xx_tree::kXx10 : version == 3 ? &xx_tree::kGen : nullptr;
    xx_tree::smithy_unit = xx_tree::smithy_search_at = 0;
}

bool IsXx() {
    return xx_tree::A != nullptr;
}

std::vector<std::string> XxItemNames(bool (*read)(const std::string& path, std::vector<std::uint8_t>* out), int language) {
    using namespace xx_tree;
    static const char* const kLang[6] = {"jpn", "eng", "fre", "spa", "ger", "ita"};
    const int l = version == 3 && language >= 1 && language <= 5 ? language : 0;
    const std::string lang = version == 3 ? kLang[l == 0 ? 1 : l] : "jpn";
    Bytes d;
    if (!read("table/itemData_" + lang + ".gmd", &d)) return {};
    std::vector<std::string> texts = GmdTexts(d), names;
    if (spanish_patch) SpanishPatchTexts(&texts);
    for (std::size_t i = 0; i < texts.size(); i += 2) names.push_back(Trim(texts[i]));  // (two texts an item: its name, its line)
    return names;
}

bool LoadXx(bool (*read)(const std::string& path, std::vector<std::uint8_t>* out), int language) {
    using namespace xx_tree;
    // (MHXX: table/<file>, the texts _jpn whatever the translation; Generations: its language's, from 1 eng)
    static const char* const kLang[6] = {"jpn", "eng", "fre", "spa", "ger", "ita"};
    // (Generations' word for a category's value, as its Smithy writes it in English: "Value")
    static const char* const kValue[6] = {"Value", "Value", "Valeur", "Valor", "Wert", "Valore"};
    const int l = version == 3 && language >= 1 && language <= 5 ? language : 0;
    const std::string lang = version == 3 ? kLang[l == 0 ? 1 : l] : "jpn";
    auto file = [&](const std::string& name) {
        Bytes d;
        if (!read("table/" + name, &d)) d.clear();
        return d;
    };
    // (the texts as the game shows them: the Spanish patch's signs for its accented letters made those letters)
    auto texts = [&](const std::string& name) {
        std::vector<std::string> v = GmdTexts(file(name));
        if (spanish_patch) SpanishPatchTexts(&v);
        return v;
    };
    const auto t0 = std::chrono::steady_clock::now();
    auto t = std::make_shared<Tables>();
    t->language = language;
    const std::vector<std::string> items = texts("itemData_" + lang + ".gmd");
    const std::vector<std::string> categories = texts("itemCategoryTypeData_" + lang + ".gmd");
    // (a category's value as the Smithy names it: MHXX's own word, the 33rd text of LbShop_EqMakeMsg (XX v1.0's
    // Japanese one, "Value" or "Valor" with the patches); Generations' by its language)
    std::string value_word = kValue[l];
    if (version != 3) {
        const std::vector<std::string> smithy = texts("LbShop_EqMakeMsg_jpn.gmd");
        const std::string word = smithy.size() > 32 ? Trim(smithy[32]) : std::string();
        if (!word.empty() && word.size() < 32) value_word = word;
    }
    const Bytes kd = file("kireajiData.kad");
    std::size_t nk, ks;
    if (Records(kd, &nk, &ks) && (ks == 14 || ks == 12)) {  // (Generations' rows have no purple)
        t->sharpness.assign(nk, std::array<int, 7>{});
        for (std::size_t i = 0; i < nk; ++i)
            for (std::size_t k = 0; k < ks / 2; ++k) t->sharpness[i][k] = Le16(kd.data() + 8 + ks * i + 2 * k);
        for (std::size_t i = 0; ks == 12 && i < nk; ++i) t->sharpness[i][6] = t->sharpness[i][5];
    }
    t->classes.resize(kTableClasses);
    int weapons = 0, classes_read = 0;
    std::string missing;
    for (int c = 0; c < kTableClasses; ++c) {
        if (TypeOf(c) < 0) continue;
        const std::string nn = fmt::format("{:02d}", c);
        t->classes[c] = ParseClass(c, file("weapon" + nn + "BaseData.w" + nn + "d"), file("weapon" + nn + "LevelData.w" + nn + "d"),
                                   file("weaponCreateW" + nn + ".wcd"), file("weaponProcessW" + nn + ".wpd"),
                                   file("weapon" + nn + "MsgData.w" + nn + "m"),
                                   texts("weapon" + nn + "MsgData_" + lang + ".gmd"), items, categories,
                                   value_word.c_str(), version == 3);
        if (t->classes[c].empty()) {
            missing += (missing.empty() ? "" : " ") + nn;
            continue;
        }
        ++classes_read;
        weapons += static_cast<int>(std::count_if(t->classes[c].begin(), t->classes[c].end(), [](const Base& b) { return b.real; }));
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (classes_read == 0) {
        Log(fmt::format("weapon tree: the game's weapon tables can't be read (table/weapon00BaseData.w00d ...): the "
                        "Smithy's tree is off"));
        return false;
    }
    Log(fmt::format("weapon tree: the game's weapon tables read ({} weapons in {} classes{}, {} items, {} sharpness rows, "
                    "texts _{}; {:.1f} ms)", weapons, classes_read, missing.empty() ? "" : ", none for " + missing,
                    items.size() / 2, t->sharpness.size(), lang, ms));
    std::lock_guard lock(tables_mutex);
    tables = std::move(t);
    return true;
}

void Reset() {
    options = Options{};
    reveal.store(false, std::memory_order_relaxed);
    mh3u = false;
    tables_read = false;
    frames = box_at = 0;
    last_type = last_id = last_state = -1;
    SetXx(0);
    {
        std::lock_guard lock(xx_tree::tables_mutex);
        xx_tree::tables.reset();
    }
    std::lock_guard lock(mutex);
    smithy = Smithy{};
    classes.clear();
    tables_known = false;
    owned.assign(kClasses, {});
    worn_type = worn_id = -1;
    worn_level = 0;
}

void SetLog(void (*log)(const std::string& line)) {
    log_line = log;
}

void SetNames(std::string (*name)(int language, int type, int id), void (*prepare)(int language),
              std::string (*item)(int language, int id), bool (*icons)(int, std::vector<std::uint8_t>*, int*)) {
    name_of = name;
    prepare_names = prepare;
    item_of = item;
    icons_of = icons;
}

bool Icons(int language, std::vector<std::uint8_t>* rgba, int* cell) {
    const auto icons = icons_of.load();
    return icons != nullptr && icons(language, rgba, cell);
}

void Frame(RCtx* ctx) {
    ++frames;
    if (!options.on) return;
    if (xx_tree::A != nullptr) {  // MHXX, Generations: their tables, Smithy and box (weapon_tree_xx.inc)
        FrameXx(ctx);
        return;
    }
    if (mh3u) {  // MH3U: its own tables, Smithy and save (weapon_tree_mh3u.inc)
        const mh3u_tables::SmithyNow n = mh3u_tables::ReadSmithy(ctx);
        if ((n.open || options.trace) && !tables_read) {
            ReadTablesMh3u(ctx);
            ReadBoxMh3u(ctx);
            box_at = frames;
            if (options.trace) {
                int weapons = 0;
                {
                    std::lock_guard lock(mutex);
                    for (const auto& c : owned) weapons += static_cast<int>(std::count(c.begin(), c.end(), 1));
                }
                Log(fmt::format("weapon tree: MH3U's box holds {} weapons; worn type {} id {}", weapons, worn_type,
                                worn_id));
            }
        }
        if (!n.open) {
            if (last_state != -1) {
                if (options.trace) Log(fmt::format("weapon tree: f{} the Smithy closed", frames));
                last_state = last_type = last_id = -1;
                Publish(false, -1, -1, -1);
            }
            return;
        }
        if (const auto prepare = prepare_names.load(); prepare != nullptr && n.language >= 0) prepare(n.language);
        const bool changed = n.type != last_type || n.id != last_id;
        if (changed || frames - box_at >= kBoxEvery) {
            ReadBoxMh3u(ctx);
            box_at = frames;
        }
        static int last_sub = -1;  // (the trace's: Upgrade's grid of the box or its upgrade screen)
        if (options.trace && (n.state != last_state || n.sub != last_sub || changed)) {
            Log(fmt::format("weapon tree: f{} MH3U Smithy state {} sub {} row {} of {}: {}", frames, n.state, n.sub,
                            n.row, n.rows,
                            n.type < 0 ? std::string("no weapon") : fmt::format("type {} id {}", n.type, n.id)));
        }
        last_state = n.state, last_sub = n.sub, last_type = n.type, last_id = n.id;
        Publish(n.type >= 0, n.type, n.id, n.language);
        if (options.trace && changed && n.type >= 0) {
            weapon_tree::Class cls;
            weapon_tree::View view;
            int ty = 0;
            if (Tree(&cls, &view, &ty)) {
                Log(fmt::format("weapon tree: the tree of type {} id {} ({} nodes):\n{}", ty, n.id, view.nodes.size(),
                                weapon_tree::Text(cls, view)));
                const weapon_tree::Weapon& w = cls.weapons[n.id];  // (the stats the panel shows, to compare with the game's)
                std::string sharp;
                for (const int end : w.sharpness) sharp += (sharp.empty() ? "" : " ") + std::to_string(end);
                Log(fmt::format("weapon tree: {} attack {} element {} {}{} second {} {} affinity {} slots {} defense {} "
                                "sharpness [{}] of {}", w.name, w.attack, w.element, w.element_value,
                                w.element_hidden ? " (needs Awaken)" : "", w.element2, w.element2_value, w.affinity,
                                w.slots, w.defense, sharp, cls.sharpness_full));
            }
        }
        return;
    }
    const u32 lobby = rd32(ctx, LOBBY);
    const bool town = HeapPointer(lobby) && rd32(ctx, lobby) == VT_CLBMAIN;
    if (town && options.trace && !tables_read) {  // (tests: the tables' check and the names' and icons' reading in any
        ReadTables(ctx);                          // town, logged)
        const u32 control = rd32(ctx, GAME_CONTROL);
        const auto prepare = prepare_names.load();
        if (HeapPointer(control) && prepare != nullptr) prepare(rd8(ctx, control + GAME_CONTROL_LANGUAGE));
    }
    if (!town || rd8(ctx, lobby + LOBBY_FACILITY) != FACILITY_SMITHY) {
        if (last_state != -1) {
            if (options.trace) Log(fmt::format("weapon tree: f{} the Smithy closed", frames));
            last_state = last_type = last_id = -1;
            Publish(false, -1, -1, -1);
        }
        return;
    }
    if (!tables_read) ReadTables(ctx);
    const u32 st = lobby + SMITHY;
    const int state = rd8(ctx, st + SMITHY_STATE);
    const int rows = static_cast<int>(rd16(ctx, st + SMITHY_ROWS));
    const int row = static_cast<s16>(rd16(ctx, st + SMITHY_ROW));
    int type = -1, id = -1;
    if (state < 32 && (options.states >> state & 1) && rows > 0 && rows <= kMaxRows && row >= 0 && row < rows) {
        const u32 r = st + SMITHY_LIST + SMITHY_ROW_SIZE * row;
        type = rd8(ctx, r);
        id = static_cast<int>(rd16(ctx, r + 4));
        const int c = type - kFirstType;
        if (c < 0 || c >= kClasses || id <= 0 || id >= kTables[c].count) type = id = -1;
    }
    const u32 control = rd32(ctx, GAME_CONTROL);
    const int language = HeapPointer(control) ? rd8(ctx, control + GAME_CONTROL_LANGUAGE) : -1;
    if (const auto prepare = prepare_names.load(); prepare != nullptr && language >= 0) prepare(language);  // (once)
    const bool changed = type != last_type || id != last_id;
    if (changed || frames - box_at >= kBoxEvery) {
        ReadBox(ctx);
        box_at = frames;
    }
    static int last_sub = -1;  // (the trace's: the state's sub-state too, Upgrade's box or its list)
    const int sub = rd8(ctx, st + 1);
    if (options.trace && (state != last_state || sub != last_sub || changed)) {
        Log(fmt::format("weapon tree: f{} Smithy state {} sub {} class {} view {} row {} of {}: {}", frames, state,
                        sub, rd8(ctx, st + 7), rd8(ctx, st + 0x1bc), row, rows,
                        type < 0 ? std::string("no weapon") : fmt::format("type {} id {}", type, id)));
    }
    last_state = state, last_sub = sub;
    last_type = type, last_id = id;
    Publish(type >= 0, type, id, language);
    if (options.trace && changed && type >= 0) {
        weapon_tree::Class cls;
        weapon_tree::View view;
        int t = 0;
        if (Tree(&cls, &view, &t)) {
            Log(fmt::format("weapon tree: the tree of type {} id {} ({} nodes, {} columns, {} rows):\n{}", t, id,
                            view.nodes.size(), view.columns, view.rows, weapon_tree::Text(cls, view)));
        }
    }
}

}  // namespace Port::WeaponTree
