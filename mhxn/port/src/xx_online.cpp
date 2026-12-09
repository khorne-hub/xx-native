// MHXX and Generations: the MHGU port's three options for playing together, on these games' own code. The MHGU port's
// files are the model (runtime/hle/hpscale.c, runtime/hle/villagehub.c, runtime/net/emsync.c): MHGU is XX's later
// release on the same engine, so the same functions are here, smaller (32-bit) and at other places; how each was found
// is in docs/research/mhxx-online.md. XX v1.4's addresses (its Spanish patch's too); XX v1.0's through
// tools/version_map.py; Generations' its own.
//
// 1. The large monsters' health by the number of hunters (monster_hp_1 .. monster_hp_4; monster_hp_village). A quest
//    gives each large monster rows of the difficulty table (rEnemyNandoData: rows of 8 floats, the first the health
//    multiplier; the row numbers are the status block's +0x38c, +0x38d, +0x38e: health, attack, the rest), and the
//    game makes a monster's most health its base health x the row's multiplier, in two functions that read the row
//    through one getter (uEnemy::nandoRow, (monster, column), column 0 the health). Hooked there: for the health column
//    in a Hub-type quest it returns a copy of the row with only the multiplier scaled, so attack, defense, stamina...
//    stay as the quest made them. Both callers read it at once, so the copy lives below the caller's stack pointer.
//    Village quests (numbers below 10000, and the Village Prowler quests 100000-109999) are left alone, unless posted
//    in the Hub (2.): then they get monster_hp_village first. In a hub every game works its monsters' health out
//    itself, so all use the host's values: the host (player 0) tells them to the others in the room every 2 s.
// 2. Village quests at the Hub's quest counter (village_in_hub): L or R in the counter's rank menu or star menu
//    switches its list between the Hub's quests and the Village quests. The counter's list comes from sQuestSelector:
//    when an area loads, a job (the QDLoader thread) walks every quest of the quest group through a filter (list,
//    quest number, counter type) and asks for the data of those it takes; the categories (one per star...) are built
//    from it, and the counter's menus read them by a table per counter type. The counter type is the area type
//    (sGameControl +0x44: 0 the Hub, 1-6 the villages, 7 the G-rank hall). The Village quests' data is where a village
//    has it: XX asks for each quest's data by name, found in the archive of the town's quests' data a town keeps loaded
//    (the Hub quest/gq and gq2, a village quest/vq), so the Hub first asks the loader for the villages' archive as a
//    village does, owned with the Hub's own quest archives (the area's end lets go of it with them); Generations' job
//    holds each quest's own archive (quest/q%07d), in any town. Then the game's job runs again with the village type
//    (passed to the filter; Generations' step), and its list replaces the Hub's while the Hub's entries wait (each mode
//    has the list's whole room); L / R swaps them, the categories are built anew with the area type reading a village
//    for the duration, and the counter's own update and draw see a village in its rank and star menus (in the list and
//    while accepting it stays the Hub's, which posts the quest to the hub like any other). Village quests this save
//    hasn't unlocked are kept out (XX's filter) or not let in (a joiner's lookup); a quest of the list not shown is
//    found for a joiner among the waiting entries (XX; a Generations lookup finds a quest's archive in the loader).
// 3. Small monsters synced (sync_small_monsters). The game syncs large monsters: each has a master player whose game
//    runs its AI and sends every new action (netEmAction), the others replay it. Small monsters (network ids 10000 +
//    a quest-wide index) get the same code but no master: every game runs them itself (status flag 0x80, "simulated
//    here"), so each player sees them elsewhere. Here, per area, one player is their master (the first one there: claims
//    over the room's port messages), its game sends their actions (flag 8), the others' copies follow them (0x80
//    cleared). Only that area's small monsters are marked, only while this hunter stands there with another one; as
//    this hunter walks out of the area (the game lets the area's monsters go before the area byte changes) or its area
//    changes, at once, and at any other moment, the monsters marked get their own two bits back and no other one is
//    written (solo play keeps the game's own). A filter in the per-monster
//    receive (uEnemy::netReceive) lets a small monster's message through only into a copy marked to follow, from the
//    master it follows, in its area.
//
// Crossplay (MH4N_XPLAY): every game plays as the original, the emulators' too: all three stay off.
#include "xx_online.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <mutex>
#include <string_view>
#include <unordered_set>
#include <fmt/format.h>

#include "hooks.h"
#include "platform.h"
#include "xx.h"

namespace Port::XxOnline {

namespace {

// ---- each version's addresses (0: not known there: that part stays off)
struct Table {
    const char* name;
    u32 senemy;          // sEnemy*: +slots the ten monsters of the area (large and small)
    u32 splayer;         // sPlayer*: +0x14 the four hunters' units, by player number
    u32 sgame_control;   // sGameControl*: +0x28 this console's player number, +gc_area the area type
    u32 squest;          // sQuest*: +quest_data the quest played's data (+8 its number)
    u32 selector;        // sQuestSelector* (research: xx_online_dump)
    u32 fn_my_number;    // (): this console's player number in the hub, or in the quest (the network messages' own)
    u32 slots;           // sEnemy: the ten monsters' slots
    u32 em_status;       // a monster's status block*
    u32 senemy_nando;    // sEnemy: rEnemyNandoData* (+0x60 its rows, +0x64 how many)
    u32 quest_data;      // sQuest: the quest played's data* (+8 its number); 0: none (quest_number)
    u32 quest_number;    // sQuest: the quest played's number itself (Generations)
    u32 em_small;        // a monster's u8: 0 a large one (hunt_aids_xx.inc's em_small; its id 7 bytes before)
    u32 join_count;      // sQuestSelector: the quest's hunters (u8); 0: not known (the hunters there are counted)
    u32 gc_area;         // sGameControl: the area type, u8 (MHGU +0x4c): 0 the Hub, 1-6 the villages, 7 the G-rank hall
    // 2. Village quests in the Hub (0: that part stays off)
    u32 spad;            // sPad*: +0x8c the buttons held (L 0x100, R 0x200)
    u32 fn_unlocked;     // (quest number, 0xff, 0): unlocked in this save (the counters' own test)
    u32 fn_list_load;    // (selector): the list job started (as an area's loading does)
    u32 fn_list_done;    // (selector): the list job has finished
    u32 fn_categories;   // (selector): the categories built anew (as an area's start does)
    u32 fn_cat_reset;    // (selector): the categories emptied first (as an area's start does: a build only adds)
    u32 loader;          // sFestaFileLoader*: the archives an area keeps loaded (+0x38 how many, +0x44 their entries)
    u32 fn_arc_request;  // (loader, kind, part, area type, [sp] owner): an area's archive asked for, kept in the loader
    u32 arc_owner;       // the object* whose +arc_owner_at owns an area's quest archives (released with the area)
    u32 arc_owner_at, arc_guard_at;  // ... and its byte that, set, leaves the quest archives out
    u32 quest_kind;      // the loader's kind for the quest archives (part 1 a quest's own, 2 the town's quests' data)
    u32 fn_release;      // a list entry let go: XX (resource), Generations (loader, archive, selector)
    u32 list_max;        // the list's room (the job's cap)
    u32 ui_state;        // uUIQuestCounter: u8, 0 lays its menu out, 1 the rank menu, 2 the star menu, 5 the list
    u32 sel_held_arc;    // sQuestSelector: an ordered download quest's archive, which the job's start lets go
    bool town_archive;   // XX: the list job asks for each quest's data by name, so a village's archive of its quests'
                         // data (quest/vq) must be loaded; Generations asks for each quest's own archive (quest/q%07d)
};

constexpr Table XX14 = {"XX v1.4", 0x00d3a8e0, 0x00d3bca8, 0x00d3e400, 0x00d3d24c, 0x00d3d568, 0x008a1d88,
                        0x14, 0x10a8, 0x23cc, 0x9c, 0, 0xa307, 0, 0x44,
                        0x00d4bf54, 0x003cee7c, 0x0045f3ec, 0x0045f4b4, 0x00463608, 0x0045f994, 0x00d3b0d0, 0x0054b3f8, 0x00d3fa50,
                        0x3bc, 0x36d, 1, 0x009eba64, 0x360, 0x3c, 0xaf54, true};
constexpr Table XX10 = {"XX v1.0", 0x00d2caa0, 0x00d2e0f8, 0x00d30ab8, 0x00d2f89c, 0x00d2fbb8, 0x00895414,
                        0x14, 0x10a8, 0x23cc, 0x9c, 0, 0xa307, 0, 0x44,
                        0x00d3efe0, 0x003cecdc, 0x0045effc, 0x0045f0c4, 0x00463218, 0x0045f5a4, 0x00d2d3f8, 0x0054ab3c, 0x00d32548,
                        0x3bc, 0x36d, 1, 0x009df0e0, 0x360, 0x3c, 0xaf54, true};
// Generations: its own code (version_map places few of these), found by the same shapes: the health row's getter
// 0x008c5e3c and the per-monster receive 0x008b4000 (the status block at +0xfac), the player number 0x008a5fac; the area
// type at +0x40, the quest's number at sQuest +0xc8 (XX's is also at +0xd8: found in a dump, xx_online_dump). Its list
// job holds each listed quest's own archive (the loader's, owned by the selector), and a lookup finds a quest's archive
// in the loader, in the list or not; its counter's state at +0x38
constexpr Table GEN = {"Generations v1.0", 0x00da2da8, 0x00da5588, 0x00da7f80, 0x00da7134, 0x00da73e8, 0x008a5fac,
                       0x14, 0xfac, 0x23cc, 0, 0xc8, 0x9e9f, 0, 0x40,
                       0x00db7e68, 0x003d6a3c, 0x00488b64, 0x00488c2c, 0x0048cda4, 0x004892d0, 0x00da4068, 0x0056dd6c, 0x00daa010,
                       0x37c, 0x334, 2, 0x0056dadc, 0x2c0, 0x38, 0xd820, false};

// fields (the MHGU port's own, at these games' offsets)
constexpr u32 GC_PLAYER = 0x28;    // sGameControl: this console's player number (MHGU +0x30)
constexpr u32 SPLAYER_UNITS = 0x14;
constexpr u32 C_AREA = 0xcf4;      // a character's (a hunter's, a monster's) area of the map, u8
constexpr u32 ST_FLAGS = 0x1a8;    // status block: u32, 8 master (its actions are sent), 0x80 simulated here
constexpr u32 ST_ID = 0x1b6;       // status block: u16 network id (0xffff none; small monsters 10000 +)
constexpr u32 NANDO_ROWS = 0x60, NANDO_COUNT = 0x64, ROW_SIZE = 32;
constexpr u32 SEL_LIST = 0x1c, SEL_COUNT = 0x20;  // sQuestSelector: its list (entries*), how many
constexpr u32 PAD_HELD = 0x8c, PAD_L = 0x100, PAD_R = 0x200;
constexpr u32 LD_COUNT = 0x38, LD_ENTRIES = 0x44;  // sFestaFileLoader's entries: +4 the archive, +8 kind (s8), +0xc part,
constexpr u32 ARC_STATE = 0x50;                    // +0x10 area type, +0x14 owner; an archive's +0x50: 1 loaded, 0x10 failed
constexpr u32 F_MASTER = 0x8, F_LOCAL = 0x80, ZAKO_FIRST = 10000;
constexpr u8 AREA_HUB = 0, AREA_VILLAGE = 1, AREA_HALL = 7;
constexpr float HP_MIN = 0.05f, HP_MAX = 20.0f;

// ---- the options
struct Options {
    float hp[4] = {1, 1, 1, 1};
    float hp_village = 2;
    bool village_in_hub = true;
    bool sync_small = true;
    int trace = 0;
};
std::mutex options_mutex;
Options options;
Options Opts() {
    std::lock_guard lock(options_mutex);
    return options;
}

const Table* T = nullptr;
Platform* platform = nullptr;
void (*log_fn)(const std::string&) = nullptr;
u32 call_return = 0;
bool hooked_hp = false, hooked_sync = false, hooked_village = false;
std::atomic<int> trace{0};
std::atomic<int> trace_ms{3000};  // (research: xx_online_trace_ms, the quest trace's period)
// (tests, one game alone: xx_online_test_state 1 marks the area's small monsters as their master would, 2 as a follower
// would, with no other hunter there; xx_online_test_old 1 marks as 1.0.2.6 did: every small monster in the slots,
// kept until the areas settle, no cut when this hunter's area changes)
std::atomic<int> test_state{0};
std::atomic<bool> test_old{false};
std::string dump_tag;  // (research: xx_online_dump)
std::mutex dump_mutex;

void Log(const std::string& line) {
    if (log_fn) log_fn(line);
}

bool Crossplay() {
    static const bool on = [] {
        const char* e = std::getenv("MH4N_XPLAY");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    return on;
}

double NowS() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool Sane(u32 a) {  // (the application heap and the linear heap, where these games keep their objects)
    return (a & 3) == 0 && ((a >= 0x08000000u && a < 0x10000000u) || (a >= 0x30000000u && a < 0x38000000u));
}
float F32(u32 w) { float f; std::memcpy(&f, &w, 4); return f; }
u32 U32(float f) { u32 w; std::memcpy(&w, &f, 4); return w; }

/// A game function with up to four arguments on `ctx` (a hook's), every register and flag as it was after; its stack
/// below `gap` bytes under the stack pointer, so the caller may keep data of its own in that gap.
u32 Call(RCtx* ctx, u32 fn, std::initializer_list<u32> args, u32 gap = 64) {
    u32 regs[16];
    std::copy(std::begin(ctx->r), std::end(ctx->r), regs);
    const u32 flags[4] = {ctx->fn, ctx->fz, ctx->fc, ctx->fv};
    const u32 expect_next = ctx->expect_next;
    ctx->expect_next = 0;
    int i = 0;
    for (const u32 a : args) ctx->r[i++] = a;
    ctx->r[13] = (regs[13] - gap) & ~7u;
    ctx->r[14] = call_return;
    rc_call(ctx, fn);
    const u32 result = ctx->r[0];
    std::copy(std::begin(regs), std::end(regs), ctx->r);
    ctx->fn = flags[0], ctx->fz = flags[1], ctx->fc = flags[2], ctx->fv = flags[3];
    ctx->expect_next = expect_next;
    return result;
}

/// The same with a fifth argument, on the stack.
u32 Call5(RCtx* ctx, u32 fn, std::initializer_list<u32> args, u32 fifth, u32 gap = 64) {
    const u32 sp = (ctx->r[13] - gap) & ~7u;
    const u32 kept = rd32(ctx, sp);
    wr32(ctx, sp, fifth);
    const u32 result = Call(ctx, fn, args, gap);
    wr32(ctx, sp, kept);
    return result;
}

u32 AreaTypeAddr(RCtx* ctx) {
    const u32 gc = rd32(ctx, T->sgame_control);
    return Sane(gc) ? gc + T->gc_area : 0;
}
/// This console's player number: the game's own (in a quest the quest's, which the network messages carry), else
/// sGameControl's.
int MySlot(RCtx* ctx) {
    if (T->fn_my_number != 0 && call_return != 0) {
        const s32 n = static_cast<s32>(Call(ctx, T->fn_my_number, {}));
        return n >= 0 && n <= 3 ? n : -1;
    }
    const u32 gc = rd32(ctx, T->sgame_control);
    const u32 slot = Sane(gc) ? rd32(ctx, gc + GC_PLAYER) : ~0u;
    return slot <= 3 ? static_cast<int>(slot) : -1;
}

// ---- the room's port messages: u32 magic, u8 kind, u8 sender's player number, then the kind's
constexpr u32 MSG_MAGIC = 0x4e4f5858;  // "XXON"
constexpr u8 MSG_SETTINGS = 1;         // f32 hp[4], f32 hp_village: the host's monster health
constexpr u8 MSG_CLAIM = 2;            // u8 area, u8 claim: runs that area's small monsters

std::mutex net_mutex;
struct HostSettings {
    float hp[4];
    float village;
    double at = -1e9;  // when it came (NowS)
};
HostSettings host;                // the hub host's, while we are a client in a hub
std::atomic<bool> in_quest_now{false};
constexpr double HOST_STALE_S = 30.0;  // (and never in a quest: its monsters' health was worked out with them)
struct ClaimIn {
    double at = -1e9;
    u8 area = 0xff, claim = 0;
};
std::array<ClaimIn, 4> claims;    // by player number
constexpr double CLAIM_STALE_S = 2.5;

void Send(u8 kind, u8 slot, const void* body, std::size_t size) {
    if (platform == nullptr) return;
    std::vector<std::uint8_t> m(6 + size);
    std::memcpy(m.data(), &MSG_MAGIC, 4);
    m[4] = kind, m[5] = slot;
    if (size) std::memcpy(m.data() + 6, body, size);
    platform->SendPortMessage(m);
}

void Received(const std::array<std::uint8_t, 6>& from, bool session, const std::vector<std::uint8_t>& m) {
    u32 magic = 0;
    if (m.size() < 6) return;
    std::memcpy(&magic, m.data(), 4);
    const u8 kind = m[4], slot = m[5];
    if (magic != MSG_MAGIC || slot > 3) return;
    if (trace.load(std::memory_order_relaxed) >= 2) {
        Log(fmt::format("xx online: from {:02X}:{:02X}:{:02X}:{:02X}:{:02X}:{:02X} ({}): kind {} slot {}", from[0],
                        from[1], from[2], from[3], from[4], from[5], session ? "plays with us" : "not with us", kind,
                        slot));
    }
    if (!session) return;  // (another group's console in the same room)
    std::lock_guard lock(net_mutex);
    if (kind == MSG_SETTINGS && m.size() >= 6 + 20 && slot == 0) {
        HostSettings s;
        std::memcpy(s.hp, m.data() + 6, 16);
        std::memcpy(&s.village, m.data() + 22, 4);
        for (const float v : {s.hp[0], s.hp[1], s.hp[2], s.hp[3], s.village}) {
            if (!(v >= HP_MIN && v <= HP_MAX)) return;  // (a damaged or hostile message: the ini's range)
        }
        const bool changed = NowS() - host.at > HOST_STALE_S || std::memcmp(host.hp, s.hp, 16) != 0 ||
                             host.village != s.village;
        s.at = NowS();
        host = s;
        if (changed) {
            Log(fmt::format("xx online: the hub host's monster health applies: x{:.2f} / {:.2f} / {:.2f} / {:.2f} for 1-4 "
                            "hunters, Village quests x{:.2f} first", s.hp[0], s.hp[1], s.hp[2], s.hp[3], s.village));
        }
    } else if (kind == MSG_CLAIM && m.size() >= 8) {
        claims[slot].area = m[6], claims[slot].claim = m[7], claims[slot].at = NowS();
    }
}

// ================================================================ 1. the monsters' health
std::atomic<int> town{-1};  // the last town's area type seen (a quest is started from there)

bool VillageQuest(u32 q) {
    const u32 group = q % 1000000u / 10000u;  // (event quests are 1xxxxxx)
    return group == 0 || group == 10;
}

std::atomic<u32> quest_at{0};  // (research: xx_online_quest_at, sQuest's own word with the quest's number)

u32 QuestNo(RCtx* ctx) {
    const u32 q = rd32(ctx, T->squest), at = quest_at.load(std::memory_order_relaxed);
    if (!Sane(q)) return 0;
    if (at != 0) return rd32(ctx, q + at);
    if (T->quest_number != 0) return rd32(ctx, q + T->quest_number);
    if (T->quest_data == 0) return 0;
    const u32 qd = rd32(ctx, q + T->quest_data);
    return Sane(qd) ? rd32(ctx, qd + 8) : 0;
}

int Hunters(RCtx* ctx) {
    if (T->join_count != 0) {
        const u32 sel = rd32(ctx, T->selector);
        const int n = Sane(sel) ? static_cast<int>(rd8(ctx, sel + T->join_count)) : 0;
        if (n >= 1 && n <= 4) return n;
    }
    const u32 sp = rd32(ctx, T->splayer);  // (no join count: the hunters there are)
    int n = 0;
    for (u32 i = 0; Sane(sp) && i < 4; ++i) n += Sane(rd32(ctx, sp + SPLAYER_UNITS + 4 * i)) ? 1 : 0;
    return n ? n : 1;
}

/// The factors (the host's in a hub we joined): for `n` hunters, and a Village quest's first.
void Factors(int n, float* f, float* village, bool* from_host) {
    const Options o = Opts();
    std::lock_guard lock(net_mutex);
    *from_host = host.at > 0 && (in_quest_now.load() || NowS() - host.at < HOST_STALE_S);
    *f = *from_host ? host.hp[n - 1] : o.hp[n - 1];
    *village = *from_host ? host.village : o.hp_village;
}

}  // namespace

void NandoRow(RCtx* ctx, RFunc original) {
    const u32 em = ctx->r[0], column = ctx->r[1];
    original(ctx);
    if (column != 0 || T == nullptr || Crossplay()) return;
    const u32 row = ctx->r[0], sen = rd32(ctx, T->senemy), tbl = Sane(sen) ? rd32(ctx, sen + T->senemy_nando) : 0;
    if (!Sane(tbl) || !Sane(em)) return;
    // the large monsters only: the monster's id (em number | variant << 8 | small << 12, 7 bytes before its small byte),
    // which its class sets as it is made; where it isn't set yet, the small byte (hunt_aids_xx.inc's)
    const u32 kind = rd16(ctx, em + T->em_small - 7);
    if (trace.load(std::memory_order_relaxed) > 0)
        Log(fmt::format("xx online: health row for monster {:08X}: id {:04X}, small byte {}", em, kind, rd8(ctx, em + T->em_small)));
    if (kind == 0 || kind == 0xffff ? rd8(ctx, em + T->em_small) != 0 : (kind & 0xf000) != 0) return;
    const u32 rows = rd32(ctx, tbl + NANDO_ROWS), count = rd32(ctx, tbl + NANDO_COUNT);
    if (row < rows || row >= rows + count * ROW_SIZE) return;  // (outside quests the getter gives a fixed row)
    const u32 q = QuestNo(ctx);
    const int at = town.load(std::memory_order_relaxed);
    const bool from_hub = at == AREA_HUB || at == AREA_HALL;
    if (q == 0 && trace.load(std::memory_order_relaxed) > 0) {
        Log(fmt::format("xx online: a monster's health row {} (x{:.2f}), the quest's number not known", (row - rows) / ROW_SIZE,
                        F32(rd32(ctx, row))));
    }
    if (q == 0 || (VillageQuest(q) && !from_hub)) return;
    const int n = Hunters(ctx);
    float f = 1, village = 1;
    bool from_host = false;
    Factors(n, &f, &village, &from_host);
    const float v = VillageQuest(q) ? village : 1.0f, k = v * f, hp = F32(rd32(ctx, row));
    const u32 info = Sane(em) ? rd32(ctx, em + T->em_status) : 0;
    Log(fmt::format("xx online: quest {}, {} hunter(s): monster {} health x{:.2f} (row {}) x {:.2f}{}{} = x{:.3f}", q, n,
                    Sane(info) ? rd16(ctx, info + ST_ID) : 0xffffu, hp, (row - rows) / ROW_SIZE, k,
                    v != 1.0f ? " (a Village quest from the Hub)" : "", from_host ? " (the hub host's)" : "", hp * k));
    if (k == 1.0f) return;
    // (both callers read the row at once: the copy lives below the caller's stack pointer, which nothing writes before)
    const u32 copy = (ctx->r[13] - 0x100) & ~7u;
    for (u32 i = 0; i < ROW_SIZE; i += 4) wr32(ctx, copy + i, rd32(ctx, row + i));
    wr32(ctx, copy, U32(hp * k));
    ctx->r[0] = copy;
}

namespace {

// ================================================================ 3. small monsters
// Marked only while this console's hunter stands in an area with another hunter, and only the small monsters of that
// area: 8 over the monster's own 0x80 on the master's game, neither on the others' (their copies replay what the
// master sends). At any other moment (alone, the sync off, out of the quest, and at once as this hunter walks out of
// its area or its area byte changes, before the 0.7 s that settle the areas) every monster this file marked gets its
// own two bits back, and no other one is ever written: a solo game's small monsters stay exactly as the game made them.
// (The 1.0.2.6 marks outlived a change of area: the game kept the old area's marked small monster, as a synced one, and
// unloaded its module, roEmsNNN, under it: "bad guest memory access" in the unloaded module at the next call through
// its vtable, as players reported; and its solo writes forced 0x80 on small monsters that never have it.)
int g_area = -1;                 // this console's area while it takes part (-1: off)
bool g_master = false;           // master of the area's small monsters
bool g_claiming = false;         // our claim (kept while we stay in the area)
int g_state = 0;                 // 0 the game's own way, 1 runs them (master), 2 follows g_master_slot
int g_master_slot = -1;          // whose small monsters this console's copies follow (state 2)
// each player's area, debounced: a new value counts once read for STABLE_S
constexpr double STABLE_S = 0.7;
struct SlotArea {
    int stable = -1, cand = -1, raw = -1;
    double since = 0;
};
std::array<SlotArea, 4> slot_areas;
// the small monsters this file marked, each with its own 8 / 0x80 bits from before (put back on unmarking)
struct Marked {
    u32 monster = 0, info = 0;
    u16 id = 0;
    u32 bits = 0;
};
std::vector<Marked> marked;

int SlotAreaRaw(RCtx* ctx, u32 splayer, int i) {
    const u32 p = rd32(ctx, splayer + SPLAYER_UNITS + 4u * static_cast<u32>(i));
    return Sane(p) ? static_cast<int>(rd8(ctx, p + C_AREA)) : -1;
}

void AreasUpdate(RCtx* ctx, u32 splayer, double now) {
    for (int i = 0; i < 4; ++i) {
        const int v = SlotAreaRaw(ctx, splayer, i);
        SlotArea& s = slot_areas[i];
        s.raw = v;
        if (v == s.stable) {
            s.cand = v;
            continue;
        }
        if (v != s.cand) s.cand = v, s.since = now;
        else if (now - s.since >= STABLE_S) s.stable = v;
    }
}

bool ValidArea(int a) { return a >= 0 && a < 0xff; }  // (255 or none: between areas, loading)

// A hunter's move flags (uPlayerQuest +0x23a8, xx_arts.cpp's "flags"): bit 16 is set as the hunter walks out of an area
// and stays set through the change, seconds before the game lets the old area's monsters go and unloads their modules
// (the area byte changes only once the new area is up, after that). XX v1.4 and v1.0 (seen in runs); Generations'
// +0x21ec found by the same code (the hunter's move set-ups set bit 16 of it, 47 of them in its code.bin, XX's 58).
constexpr u32 HUNTER_MOVE_FLAGS_XX = 0x23a8, HUNTER_MOVE_FLAGS_GEN = 0x21ec, MOVE_CARRIED = 0x10000;
u32 HunterMoveFlags() {
    return T == &XX14 || T == &XX10 ? HUNTER_MOVE_FLAGS_XX : T == &GEN ? HUNTER_MOVE_FLAGS_GEN : 0;
}

/// Whether this hunter is on its way out of its area (or in another move that carries it): the sync is cut then.
bool Leaving(RCtx* ctx, u32 splayer, int me) {
    const u32 at = HunterMoveFlags(), h = at ? rd32(ctx, splayer + SPLAYER_UNITS + 4u * static_cast<u32>(me)) : 0;
    return Sane(h) && (rd32(ctx, h + at) & MOVE_CARRIED) != 0;
}

bool IsZako(RCtx* ctx, u32 en, u32* info) {
    if (!Sane(en)) return false;
    const u32 in = rd32(ctx, en + T->em_status);
    if (!Sane(in)) return false;
    const u32 id = rd16(ctx, in + ST_ID);
    *info = in;
    return id >= ZAKO_FIRST && id != 0xffff;
}

Marked* FindMarked(u32 monster, u32 info, u16 id) {
    for (Marked& m : marked) {
        if (m.monster == monster && m.info == info && m.id == id) return &m;
    }
    return nullptr;
}

void SetBits(RCtx* ctx, u32 info, u32 bits) {
    const u32 v = rd32(ctx, info + ST_FLAGS), n = (v & ~(F_MASTER | F_LOCAL)) | bits;
    if (n != v) wr32(ctx, info + ST_FLAGS, n);
}

/// Every marked small monster still in sEnemy's slots (the same monster, status block and id) gets its own bits back;
/// the list is emptied (one gone from the slots is never written again). `keep_area` >= 0: the monsters of that area,
/// with `state` > 0, stay marked (the caller marks them again). Returns how many got their bits back.
int UnmarkAll(RCtx* ctx, int state = 0, int keep_area = -1) {
    const u32 sen = rd32(ctx, T->senemy);
    std::vector<Marked> kept;
    int n = 0;
    for (u32 k = 0; Sane(sen) && k < 10; ++k) {
        const u32 en = rd32(ctx, sen + T->slots + 4 * k);
        u32 info = 0;
        if (!IsZako(ctx, en, &info)) continue;
        const Marked* m = FindMarked(en, info, static_cast<u16>(rd16(ctx, info + ST_ID)));
        if (m == nullptr) continue;
        if (state > 0 && keep_area >= 0 && static_cast<int>(rd8(ctx, en + C_AREA)) == keep_area) {
            kept.push_back(*m);
            continue;
        }
        SetBits(ctx, info, m->bits);
        ++n;
    }
    marked.swap(kept);
    return n;
}

bool ClaimsArea(int slot, int area, double now) {
    const ClaimIn& c = claims[slot];
    return c.claim && c.area == area && now - c.at < CLAIM_STALE_S;
}

void SyncOff(RCtx* ctx, bool in_quest, const char* why) {
    if (!marked.empty()) {
        const int n = in_quest ? UnmarkAll(ctx) : 0;
        marked.clear();
        Log(fmt::format("xx online: small monsters as the game runs them ({}; {} given their own marks back)", why, n));
    }
    g_area = -1, g_claiming = false, g_master = false, g_state = 0, g_master_slot = -1;
}

void SyncFrame(RCtx* ctx, bool in_quest) {
    static double last = 0, last_sent = 0;
    static int sent_area = -2, sent_claim = -1, was = -1;
    const double now = NowS();
    if (now - last < 0.033) return;
    last = now;
    if (!hooked_sync || !Opts().sync_small || Crossplay() || !in_quest) {
        if (was > 0 || !marked.empty()) SyncOff(ctx, in_quest, !in_quest ? "out of the quest" : "the sync off");
        g_area = -1, g_claiming = false, g_master = false, g_state = 0, g_master_slot = -1, was = -1;
        sent_area = -2, sent_claim = -1;
        return;
    }
    const u32 sen = rd32(ctx, T->senemy), spl = rd32(ctx, T->splayer);
    if (!Sane(sen) || !Sane(spl)) {  // (the quest's monsters gone: nothing of ours to give back)
        marked.clear();
        g_area = -1, g_claiming = false, g_master = false, g_state = 0, g_master_slot = -1;
        return;
    }
    const int me = MySlot(ctx);
    if (me < 0) return;  // (keep the last state: a passing glitch)
    AreasUpdate(ctx, spl, now);
    if (trace.load(std::memory_order_relaxed) >= 3) {  // (research: this hunter's area bytes and flags as they change)
        static std::array<u8, 0x10> was_bytes{};
        static u32 was_flags = 0;
        const u32 h = rd32(ctx, spl + SPLAYER_UNITS + 4u * static_cast<u32>(me));
        if (Sane(h)) {
            std::array<u8, 0x10> b{};
            for (u32 i = 0; i < b.size(); ++i) b[i] = static_cast<u8>(rd8(ctx, h + 0xcf0 + i));
            const u32 f = rd32(ctx, h + 0x23a8);
            if (b != was_bytes || f != was_flags) {
                std::string hex;
                for (const u8 x : b) hex += fmt::format("{:02x}", x);
                Log(fmt::format("xx online: hunter +cf0 {} flags {:08x} (at {})", hex, f,
                                std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::system_clock::now().time_since_epoch()).count()));
                was_bytes = b, was_flags = f;
            }
        }
        static std::string was_slots;
        std::string slots;
        for (u32 k = 0; k < 10; ++k) {
            const u32 en = rd32(ctx, sen + T->slots + 4 * k);
            u32 info = 0;
            if (IsZako(ctx, en, &info)) {
                slots += fmt::format(" {}:{:08x}/{:x}/a{}", k, en, rd32(ctx, info + ST_FLAGS) & 0xff, rd8(ctx, en + C_AREA));
            }
        }
        if (slots != was_slots) {
            Log(fmt::format("xx online: small monsters in the slots:{} (at {})", slots.empty() ? " none" : slots,
                            std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch()).count()));
            was_slots = slots;
        }
    }
    const int area = slot_areas[me].stable;
    const bool in_area = ValidArea(area);
    int here = 0;
    if (area != g_area) g_claiming = false;  // (a new area: claims start over)
    bool lower_claim = false;
    int master_slot = -1;
    {
        std::lock_guard lock(net_mutex);
        for (int i = 0; i < 4; ++i) {
            if (!in_area || slot_areas[i].stable != area) continue;
            ++here;
            if (i != me && ClaimsArea(i, area, now)) {
                if (master_slot < 0) master_slot = i;
                if (i < me) lower_claim = true;
            }
        }
    }
    if (g_claiming && lower_claim) g_claiming = false;  // (arrived together: the lower player number keeps it)
    if (!g_claiming && master_slot < 0 && in_area) g_claiming = true;  // nobody runs this area: we do
    if (g_claiming != (sent_claim == 1) || area != sent_area || now - last_sent > 0.5) {
        const u8 body[2] = {static_cast<u8>(in_area ? area : 0xff), static_cast<u8>(g_claiming)};
        Send(MSG_CLAIM, static_cast<u8>(me), body, sizeof body);
        sent_area = area, sent_claim = g_claiming, last_sent = now;
    }
    g_area = area, g_master = g_claiming;
    // this hunter's area as read now: a change cuts the sync at once (the game lets the old area's monsters go and
    // unloads their modules as the new area comes; none of them may be left marked), the claims wait for STABLE_S
    const bool old = test_old.load(std::memory_order_relaxed);
    const bool leaving = !old && Leaving(ctx, spl, me);
    const bool settled = in_area && (old || slot_areas[me].raw == area) && !leaving;
    int state = !settled || here <= 1 ? 0 : g_master ? 1 : master_slot >= 0 ? 2 : 0;
    if (const int t = test_state.load(std::memory_order_relaxed); t == 1 || t == 2) {
        state = settled ? t : 0;
        master_slot = state == 2 ? (me == 0 ? 1 : 0) : -1;
    }
    g_state = state, g_master_slot = state == 2 ? master_slot : -1;
    if (state != was) {
        Log(fmt::format("xx online: player {}, area {}, {} hunter(s) here: small monsters {}{}", me, area, here,
                        state == 0 ? "local (as the game runs them)" : state == 1 ? "run here, sent to the others"
                                                                       : "follow the master",
                        state == 2 ? fmt::format(" (player {})", master_slot) : std::string()));
        was = state;
    }
    if (state == 0) {
        if (!marked.empty()) {
            const int n = UnmarkAll(ctx);
            if (trace.load(std::memory_order_relaxed) > 0) {
                Log(fmt::format("xx online: {} small monster(s) given their own marks back ({})", n,
                                leaving ? "this hunter on its way out of the area"
                                : !settled ? "this hunter's area changing" : "alone in the area"));
            }
        }
        return;
    }
    // the monsters of another area (one that walked out, or the old area's on the way out) get their own bits back
    if (!old) UnmarkAll(ctx, state, area);
    for (u32 k = 0; k < 10; ++k) {
        const u32 en = rd32(ctx, sen + T->slots + 4 * k);
        u32 info = 0;
        if (!IsZako(ctx, en, &info) || (!old && static_cast<int>(rd8(ctx, en + C_AREA)) != area)) continue;
        const u16 id = static_cast<u16>(rd16(ctx, info + ST_ID));
        const Marked* m = FindMarked(en, info, id);
        if (m == nullptr) {
            marked.push_back({en, info, id, rd32(ctx, info + ST_FLAGS) & (F_MASTER | F_LOCAL)});
            m = &marked.back();
        }
        // the master's: 8 (its actions are sent) over the monster's own 0x80 (some kinds, Aptonoth, have it, others
        // never: a pack's, as area 2's of the Jurassic Frontier; forcing it on them changes how they act); the others':
        // neither, their copies replay what the master sends
        SetBits(ctx, info, state != 1 ? 0 : old ? F_MASTER | F_LOCAL : (m->bits & F_LOCAL) | F_MASTER);
    }
}

}  // namespace

// The per-monster receive (r0 the monster, r2 the message: byte 1 the sender's player number). The game never sends a
// small monster's message (it marks none of them its master's): every one comes from a console that syncs them. This
// console takes one only into a copy it marked to follow, in its own area, from the master it follows there; any
// other (the sync off or this console running them, another area, the area changing, a monster this file didn't mark,
// a sender byte out of range) is dropped, so nothing from the room reaches a small monster the game runs itself.
void EmReceive(RCtx* ctx, RFunc original) {
    u32 info = 0;
    if (T != nullptr && IsZako(ctx, ctx->r[0], &info)) {
        const u32 en = ctx->r[0], msg = ctx->r[2];
        const int sender = msg != 0 ? static_cast<int>(rd8(ctx, msg + 1)) : -1;
        const bool take = g_state == 2 && sender >= 0 && sender <= 3 && sender == g_master_slot &&
                          slot_areas[sender].stable == g_area && static_cast<int>(rd8(ctx, en + C_AREA)) == g_area &&
                          FindMarked(en, info, static_cast<u16>(rd16(ctx, info + ST_ID))) != nullptr;
        if (!take) {
            if (trace.load(std::memory_order_relaxed) >= 2) {
                Log(fmt::format("xx online: a small monster's message from player {} dropped (state {}, monster {} in area {})",
                                sender, g_state, rd16(ctx, info + ST_ID), rd8(ctx, en + C_AREA)));
            }
            rc_hook_return(ctx);
            return;
        }
    }
    original(ctx);
}

namespace {

// ================================================================ 2. Village quests in the Hub
// The counter's list (sQuestSelector +0x1c, how many +0x20) holds one mode's quests: the Hub's, as the area's job made
// it, or the Village quests, from the same job run again with the village type (StartPass). The other mode's entries
// wait here, each with the reference the job took, until the next switch (Swap) or until the area ends (they are let go
// then, as the game lets the list's go). So each mode has the list's whole room (a save with every quest unlocked
// has more than one list holds, both together).
std::atomic<bool> g_village{false};  // the counter shows the Village quests
u32 pad_last = 0;
enum class Pass { Idle, Archive, Job };
Pass pass = Pass::Idle;
double pass_since = 0;
std::atomic<bool> village_job{false};  // the job runs for the Village quests (its filter on its thread, as a village's)
u32 list_ptr = 0;                      // the list (its entries' array) the two modes go with; 0 none yet
bool have_village = false;             // the Village quests were loaded for list_ptr
std::vector<u32> parked;               // the mode not shown: its entries
std::vector<u32> hub_before;           // the Hub's entries while the job runs
u32 locked_out = 0;                    // (the pass's log: Village quests this save hasn't unlocked, left out)
double counter_seen = 0;               // the counter's last update (the Hub's mode again once it is closed)
std::atomic<int> flip_upto{2};         // (research: xx_online_flip_upto, the counter's states that see a village)
bool in_build = false;                 // the categories are being built (they look every quest of the group up)
u32 build_looked[2], build_found[2];   // (research: the build's lookups, Hub and Village groups, and those found)
std::atomic<bool> count_unlocked{false};  // (research: xx_online_count_unlocked, once in a town)
std::atomic<bool> test_clear{false};      // (tests: xx_online_test_village_clear, Generations: the Village quests'
                                          // bits of the save's per-quest flags set in memory, once in a town)

bool VillageOn() { return hooked_village && Opts().village_in_hub && !Crossplay(); }
bool HubArea(u8 a) { return a == AREA_HUB || a == AREA_HALL; }

/// Village, Village training and Village Prowler quests (the villages' archive of quests' data holds these groups).
bool VillageGroup(u32 q) {
    const u32 group = q / 10000 % 100;
    return q != 0 && q <= 999999 && (group == 0 || group == 3 || group == 10 || group == 13);
}

/// Runs the original with the area type reading a village, in Village mode while the area is the Hub or the hall.
void AsVillage(RCtx* ctx, RFunc original) {
    const u32 a = T != nullptr ? AreaTypeAddr(ctx) : 0;
    const u8 was = a ? static_cast<u8>(rd8(ctx, a)) : 0xff;
    const bool flip = g_village.load(std::memory_order_relaxed) && HubArea(was);
    if (flip) wr8(ctx, a, AREA_VILLAGE);
    original(ctx);
    if (flip) wr8(ctx, a, was);
}

/// A Village quest this save hasn't unlocked: kept out of the Hub's Village list (a village's counter lists it and
/// hides it in its menus; the Hub's Quest Board would let a joiner in).
bool LockedVillageQuest(RCtx* ctx, u32 q) {
    if (!VillageGroup(q) || T->fn_unlocked == 0) return false;
    return (Call(ctx, T->fn_unlocked, {q, 0xff, 0}) & 0xff) == 0;
}

/// A list entry's quest number: XX's entry is the quest's rQuestData (+0x60 how many, +0x68 the quests, +8 a quest's
/// number), Generations' the quest's archive (+0x60 its resources, +0x64 how many, the last its rQuestData).
u32 EntryQuest(RCtx* ctx, u32 e) {
    if (!Sane(e)) return 0;
    u32 res = e;
    if (!T->town_archive) {
        const u32 n = rd32(ctx, e + 0x64), r = rd32(ctx, e + 0x60);
        if (n == 0 || n > 64 || !Sane(r)) return 0;
        res = rd32(ctx, r + 4 * (n - 1));
    }
    if (!Sane(res) || rd32(ctx, res + 0x60) == 0) return 0;
    const u32 d = rd32(ctx, res + 0x68);
    return Sane(d) ? rd32(ctx, d + 8) : 0;
}

/// (XX) The villages' archive of their quests' data in the loader, owned as the area's own quest archives: 0 not asked
/// for in this area.
u32 VillageArchive(RCtx* ctx) {
    const u32 ld = rd32(ctx, T->loader), owner = rd32(ctx, T->arc_owner);
    if (!Sane(ld) || !Sane(owner)) return 0;
    const u32 n = rd32(ctx, ld + LD_COUNT), es = rd32(ctx, ld + LD_ENTRIES);
    for (u32 i = 0; Sane(es) && i < n && i < 0x400; ++i) {
        const u32 e = rd32(ctx, es + 4 * i);
        if (!Sane(e) || !Sane(rd32(ctx, e + 4))) continue;
        const u32 area = rd32(ctx, e + 0x10);
        if (static_cast<s8>(rd8(ctx, e + 8)) == static_cast<s8>(T->quest_kind) && rd32(ctx, e + 0xc) == 2 &&
            area >= 1 && area <= 6 && rd32(ctx, e + 0x14) == owner + T->arc_owner_at) {
            return rd32(ctx, e + 4);
        }
    }
    return 0;
}

std::vector<u32> ReadList(RCtx* ctx, u32 sel) {
    std::vector<u32> v;
    const u32 list = rd32(ctx, sel + SEL_LIST), n = rd32(ctx, sel + SEL_COUNT);
    for (u32 i = 0; Sane(list) && i < n && i < T->list_max; ++i) v.push_back(rd32(ctx, list + 4 * i));
    return v;
}

/// The list's array holds `v` (the rest of its room cleared: the area's end lets go of every entry there).
void WriteList(RCtx* ctx, u32 sel, const std::vector<u32>& v) {
    const u32 list = rd32(ctx, sel + SEL_LIST);
    if (!Sane(list)) return;
    for (u32 i = 0; i < T->list_max; ++i) wr32(ctx, list + 4 * i, i < v.size() ? v[i] : 0);
    wr32(ctx, sel + SEL_COUNT, static_cast<u32>(std::min<std::size_t>(v.size(), T->list_max)));
}

/// The parked entries let go, as the area's end does with the list's (their quests' data stays while its archive does).
void ReleaseParked(RCtx* ctx, const char* why) {
    const u32 ld = rd32(ctx, T->loader), sel = rd32(ctx, T->selector);
    u32 n = 0;
    for (const u32 e : parked) {
        if (!Sane(e)) continue;
        if (T->town_archive) Call(ctx, T->fn_release, {e});
        else if (Sane(ld) && Sane(sel)) Call(ctx, T->fn_release, {ld, e, sel});
        ++n;
    }
    if (n || have_village) Log(fmt::format("xx online: {} entries of the other list let go ({})", n, why));
    parked.clear();
    have_village = false, list_ptr = 0;
}

/// The Village quests loaded into the counter's list: in XX first the villages' archive of quests' data, the one a
/// village asks for as it loads (the loader's own request, owned with the area's quest archives, so the area's end lets
/// it go with them); then the game's list job walks the quest group again for a village (the filter's hook, or
/// Generations' step's, gives it the village type), asking for the listed quests' data on its thread as when an area
/// loads. The job can't be stopped, and is started only once the area's own has finished.
void StartPass(RCtx* ctx, u32 sel, const char* why) {
    if (T->town_archive && VillageArchive(ctx) == 0) {
        const u32 ld = rd32(ctx, T->loader), owner = rd32(ctx, T->arc_owner);
        if (!Sane(ld) || !Sane(owner) || rd8(ctx, owner + T->arc_guard_at) != 0) {
            Log("xx online: the villages' quest archive can't be asked for here");
            g_village.store(false);
            return;
        }
        Call5(ctx, T->fn_arc_request, {ld, T->quest_kind, 2, AREA_VILLAGE}, owner + T->arc_owner_at);
        Log(fmt::format("xx online: the Village quests ({}): the villages' quest archive asked for", why));
        pass = Pass::Archive, pass_since = NowS();
        return;
    }
    hub_before = ReadList(ctx, sel);
    locked_out = 0;
    village_job.store(true);
    const u32 held = rd32(ctx, sel + T->sel_held_arc);  // (kept: the job's start would let it go)
    wr32(ctx, sel + T->sel_held_arc, 0);
    Call(ctx, T->fn_list_load, {sel});
    wr32(ctx, sel + T->sel_held_arc, held);
    pass = Pass::Job, pass_since = NowS();
    Log(fmt::format("xx online: the Village quests ({}): the list job runs for a village ({} of the Hub's kept)", why,
                    hub_before.size()));
}

/// The pass's next step. True once it is over (done or given up).
bool PumpPass(RCtx* ctx) {
    const u32 sel = rd32(ctx, T->selector);
    if (!Sane(sel)) return false;
    if (pass == Pass::Archive) {
        const u32 arc = VillageArchive(ctx);
        const u8 state = Sane(arc) ? static_cast<u8>(rd8(ctx, arc + ARC_STATE)) : 0;
        if (Sane(arc) && (state & 0x01)) {
            Log(fmt::format("xx online: the villages' quest archive loaded in {:.0f} ms", (NowS() - pass_since) * 1000.0));
            StartPass(ctx, sel, "archive loaded");
            return false;
        }
        if (!Sane(arc) || (state & 0x10) || NowS() - pass_since > 30.0) {
            Log(fmt::format("xx online: the villages' quest archive didn't load ({}): the Hub's quests stay",
                            !Sane(arc) ? "not asked" : (state & 0x10) ? "failed" : "30 s"));
            pass = Pass::Idle;
            g_village.store(false);
            return true;
        }
        return false;
    }
    if (pass != Pass::Job) return true;
    if ((Call(ctx, T->fn_list_done, {sel}) & 0xff) == 0) return false;
    village_job.store(false);
    pass = Pass::Idle;
    std::vector<u32> villages = ReadList(ctx, sel);
    const std::size_t nv = villages.size(), nh = hub_before.size();
    if (!T->town_archive) {  // (Generations' job lists them all: the counter's menus hide those not unlocked)
        locked_out = 0;
        for (const u32 e : villages) locked_out += LockedVillageQuest(ctx, EntryQuest(ctx, e)) ? 1 : 0;
    }
    list_ptr = rd32(ctx, sel + SEL_LIST);
    have_village = true;
    if (g_village.load()) {
        parked = std::move(hub_before);
    } else {  // (a joiner's lookup asked: the Hub's list shown again, the Village quests wait)
        parked = std::move(villages);
        WriteList(ctx, sel, hub_before);
    }
    hub_before.clear();
    Log(fmt::format("xx online: the Village quests loaded in {:.0f} ms: {} Village quests{}, {} of the Hub's; the {} shown",
                    (NowS() - pass_since) * 1000.0, nv,
                    locked_out ? fmt::format(" ({} not unlocked in this save{})", locked_out,
                                             T->town_archive ? " left out" : ", hidden in the menus")
                               : std::string(), nh,
                    g_village.load() ? "Village quests" : "Hub's"));
    return true;
}

/// The other mode shown: the list's array and the parked entries change places.
void Swap(RCtx* ctx, u32 sel) {
    std::vector<u32> shown = ReadList(ctx, sel);
    WriteList(ctx, sel, parked);
    parked = std::move(shown);
}

}  // namespace

// The filter (list, quest number, counter type) -> listed: on the QDLoader thread as an area loads, and in the Village
// pass with the village type while the area is the Hub or the hall: then a Village quest this save hasn't unlocked is
// kept out.
void QuestFilter(RCtx* ctx, RFunc original) {
    const u32 q = ctx->r[1];
    u32 type = ctx->r[2] & 0xff;
    const bool walk = village_job.load() && T != nullptr && HubArea(static_cast<u8>(type));
    if (walk) ctx->r[2] = type = AREA_VILLAGE;
    original(ctx);
    if (walk && (ctx->r[0] & 1) && LockedVillageQuest(ctx, q)) ctx->r[0] = 0, ++locked_out;
    if (trace.load(std::memory_order_relaxed) >= 2) {
        static u8 seen[8][14][2];
        const u32 ok = ctx->r[0] & 1, group = std::min<u32>(q / 10000 % 100, 13);
        if (type < 8 && !seen[type][group][ok]) {
            seen[type][group][ok] = 1;
            Log(fmt::format("xx online: filter: counter type {}{}, quest {:07} (group {}): {}", type,
                            walk ? " (the Village quests for the Hub)" : "", q, group, ok ? "listed" : "no"));
        }
    }
}

// (Generations) the list job's step (selector, counter type), its filter in it: the village type in the Village pass.
void ListStep(RCtx* ctx, RFunc original) {
    if (village_job.load() && T != nullptr && HubArea(static_cast<u8>(ctx->r[1]))) ctx->r[1] = AREA_VILLAGE;
    original(ctx);
}

// The categories (quest numbers per star...) are built from the list: in Village mode as a village's.
void Categories(RCtx* ctx, RFunc original) {
    const u32 sel = ctx->r[0];
    in_build = true;
    build_looked[0] = build_looked[1] = build_found[0] = build_found[1] = 0;
    AsVillage(ctx, original);
    in_build = false;
    if (trace.load(std::memory_order_relaxed) >= 2 && T != nullptr && Sane(sel)) {
        const u32 a = AreaTypeAddr(ctx);
        std::string lists;
        for (u32 i = 0; i < 5; ++i) lists += fmt::format(" {}:{}/{}", i, rd16(ctx, sel + 0x1a0 + 2 * i), rd32(ctx, sel + 0x60 + 0x40 * i));
        std::string more;
        for (u32 i = 0; i < 8; ++i) more += fmt::format(" {:x}", rd32(ctx, sel + 0x1b0 + 4 * i));
        Log(fmt::format("xx online: categories built ({} mode, area type {}): lists{}; +1b0{}; looked up {}/{} found, Village "
                        "{}/{}", g_village.load() ? "Village" : "Hub", a ? rd8(ctx, a) : 0xff, lists, more, build_found[0],
                        build_looked[0], build_found[1], build_looked[1]));
    }
}
void CategoryGet(RCtx* ctx, RFunc original) {
    const u32 slot = ctx->r[1], lr = ctx->r[14];
    AsVillage(ctx, original);
    if (trace.load(std::memory_order_relaxed) >= 2 && g_village.load() && T != nullptr) {
        static u32 told[0x20];
        const u32 c = ctx->r[0];
        const u32 key = Sane(c) ? rd32(ctx, c) ^ rd32(ctx, c + 4) ^ c : 1;
        if (slot < 0x20 && told[slot] != key) {
            told[slot] = key;
            Log(fmt::format("xx online: category {} (from {:08X}): {:08X}: {:x} {:x} {:x} {:x}", slot, lr, c, Sane(c) ? rd32(ctx, c) : 0,
                            Sane(c) ? rd32(ctx, c + 4) : 0, Sane(c) ? rd32(ctx, c + 8) : 0, Sane(c) ? rd32(ctx, c + 12) : 0));
        }
    }
}

// A posted quest looked up in the list (selector, quest number): joining says "You do not meet the requirements" when it
// isn't there. In the Hub, a Village quest this save hasn't unlocked isn't let in (a village is never online, so the
// game has no check of its own for joining one); one of the mode not shown is found among the parked entries (XX; a
// Generations lookup finds it in the loader itself); one not loaded yet starts the Village pass, and the board asks
// again each frame.
void QuestLookup(RCtx* ctx, RFunc original) {
    const u32 sel = ctx->r[0], q = ctx->r[1];
    original(ctx);
    if (trace.load(std::memory_order_relaxed) >= 2 && g_village.load() && !in_build)
        Log(fmt::format("xx online: lookup {:07}: {:08X}", q, ctx->r[0]));
    if (in_build) {
        const int v = VillageGroup(q) ? 1 : 0;
        ++build_looked[v];
        build_found[v] += ctx->r[0] != 0 ? 1 : 0;
        return;
    }
    if (T == nullptr || !VillageOn() || !Sane(sel) || q == 0 || q > 9999999) return;
    const u32 a = AreaTypeAddr(ctx);
    if (!a || !HubArea(static_cast<u8>(rd8(ctx, a)))) return;
    if (ctx->r[0] != 0) {
        if (VillageGroup(q) && LockedVillageQuest(ctx, q)) ctx->r[0] = 0;
        return;
    }
    if (!VillageGroup(q)) return;  // (the others the game leaves out on purpose, event quests among them)
    if (T->town_archive && list_ptr == rd32(ctx, sel + SEL_LIST)) {  // (XX: the list's lookup sees its array only)
        for (const u32 e : parked) {
            if ((rd8(ctx, e + ARC_STATE) & 1) && EntryQuest(ctx, e) == q) {
                ctx->r[0] = e;
                return;
            }
        }
    }
    if (LockedVillageQuest(ctx, q)) {
        static u32 said = 0;
        if (said != q) Log(fmt::format("xx online: Village quest {:07} looked up: not unlocked in this save, can't be joined", q));
        said = q;
        return;
    }
    if (pass == Pass::Idle && !(have_village && list_ptr == rd32(ctx, sel + SEL_LIST)) &&
        (Call(ctx, T->fn_list_done, {sel}) & 0xff) != 0) {
        Log(fmt::format("xx online: Village quest {:07} looked up: not in this list yet", q));
        StartPass(ctx, sel, "a posted quest");
    }
}

namespace {

/// The counter's own update and draw see a village only while they lay out and show the rank and star menus (states
/// 0-2). In the quest list and while accepting it stays the Hub's / hall's, which posts the quest to the hub.
void AsVillageMenu(RCtx* ctx, RFunc original) {
    const int st = rd8(ctx, ctx->r[0] + T->ui_state);
    if (trace.load(std::memory_order_relaxed) >= 2) {
        static int told = -1;
        if (st != told) Log(fmt::format("xx online: quest counter state {} ({} quests)", st, g_village.load() ? "Village" : "Hub"));
        told = st;
    }
    if (st <= flip_upto.load(std::memory_order_relaxed)) AsVillage(ctx, original);
    else original(ctx);
}

/// The categories built anew for the mode (emptied, then built through Categories' hook, as an area's start does) and
/// the counter's menu laid out again.
void Rebuild(RCtx* ctx, u32 sel, u32 ui) {
    Call(ctx, T->fn_cat_reset, {sel});
    Call(ctx, T->fn_categories, {sel});
    if (ui) wr8(ctx, ui + T->ui_state, 0);
}

}  // namespace

// The counter's update: L or R in its rank or star menu switches between the Hub's quests and the Village quests (the
// first time in an area they are loaded: the counter waits meanwhile).
void CounterUpdate(RCtx* ctx, RFunc original) {
    if (T == nullptr || !hooked_village || call_return == 0) {
        original(ctx);
        return;
    }
    counter_seen = NowS();
    const u32 ui = ctx->r[0], a = AreaTypeAddr(ctx), pad = rd32(ctx, T->spad);
    const u32 held = Sane(pad) ? rd32(ctx, pad + PAD_HELD) : 0, pressed = held & ~pad_last;
    pad_last = held;
    const u32 sel = rd32(ctx, T->selector);
    const u8 st = static_cast<u8>(rd8(ctx, ui + T->ui_state));
    const bool in_hub = a && HubArea(static_cast<u8>(rd8(ctx, a)));
    if (pass != Pass::Idle) {
        if (PumpPass(ctx) && in_hub && Sane(sel)) Rebuild(ctx, sel, ui);
        rc_hook_return(ctx);  // (the counter waits)
        return;
    }
    const bool switch_back = g_village.load() && !VillageOn();  // (turned off, or crossplay: back to the Hub's)
    if (in_hub && Sane(sel) && (st == 1 || st == 2) &&
        ((VillageOn() && (pressed & (PAD_L | PAD_R)) != 0) || switch_back)) {
        const bool to_village = !g_village.load();
        if (to_village && !(have_village && list_ptr == rd32(ctx, sel + SEL_LIST))) {
            if ((Call(ctx, T->fn_list_done, {sel}) & 0xff) == 0) {  // (the area's own job still runs: not yet)
                Log("xx online: quest counter: the Hub's list is still loading: L / R once it is done");
                AsVillageMenu(ctx, original);
                return;
            }
            ReleaseParked(ctx, "a new list");
            g_village.store(true);
            StartPass(ctx, sel, "L / R");
            rc_hook_return(ctx);
            return;
        }
        g_village.store(to_village);
        Swap(ctx, sel);
        Rebuild(ctx, sel, ui);
        Log(fmt::format("xx online: quest counter: {} quests (L / R; the list holds {}, {} wait)",
                        g_village.load() ? "Village" : "Hub", rd32(ctx, sel + SEL_COUNT), parked.size()));
        rc_hook_return(ctx);
        return;
    }
    AsVillageMenu(ctx, original);
}

void CounterDraw(RCtx* ctx, RFunc original) {
    if (T == nullptr || !hooked_village) {
        original(ctx);
        return;
    }
    AsVillageMenu(ctx, original);
}

namespace {

/// Once a frame: a pass a lookup started goes on outside the counter; the Hub's list shown again once the counter is
/// closed; the parked entries let go once the area ends (leaving the town, or a new list).
void VillageFrame(RCtx* ctx, bool in_town, int area_type) {
    if (!hooked_village) return;
    if (in_town && T == &GEN && test_clear.exchange(false)) {
        // (tests only: Generations' per-quest flags, [0x00daa1a0] +0x26c, a bit per entry of the quest group; a save
        // with no village progress has no Village quest to post)
        const u32 sq = rd32(ctx, T->squest), grp = Sane(sq) ? rd32(ctx, sq + 0x9c) : 0, save = rd32(ctx, 0x00daa1a0);
        const u32 n = Sane(grp) ? rd32(ctx, grp + 0x60) : 0, es = Sane(grp) ? rd32(ctx, grp + 0x68) : 0;
        u32 set = 0;
        for (u32 i = 1; Sane(es) && Sane(save) && i < n && i < 4000; ++i) {
            const u32 q = rd32(ctx, es + 12 * i + 4);
            if (!VillageGroup(q) || q / 10000 % 100 != 0) continue;
            const u32 at = save + 0x26c + (i >> 3);
            wr8(ctx, at, static_cast<u8>(rd8(ctx, at) | (1u << (i & 7))));
            ++set;
        }
        Log(fmt::format("xx online: (test) {} Village quests' flags set in memory", set));
        count_unlocked.store(true);
    }
    if (in_town && count_unlocked.exchange(false)) {  // (research: the save's Village quests, from the quest group)
        const u32 sq = rd32(ctx, T->squest), grp = Sane(sq) ? rd32(ctx, sq + (T->town_archive ? 0xac : 0x9c)) : 0;
        const u32 n = Sane(grp) ? rd32(ctx, grp + 0x60) : 0, es = Sane(grp) ? rd32(ctx, grp + 0x68) : 0;
        u32 village = 0, open = 0, by_group[14][2] = {};
        std::string first;
        for (u32 i = 0; Sane(es) && i < n && i < 4000; ++i) {
            const u32 q = rd32(ctx, es + 12 * i + 4);
            if (!VillageGroup(q)) continue;
            ++village;
            const u32 g = q / 10000 % 100;
            ++by_group[std::min<u32>(g, 13)][0];
            if (!LockedVillageQuest(ctx, q)) {
                ++open;
                ++by_group[std::min<u32>(g, 13)][1];
                if (first.size() < 120) first += fmt::format(" {:07}", q);
            }
        }
        std::string groups;
        for (u32 g = 0; g < 14; ++g)
            if (by_group[g][0]) groups += fmt::format(" group {}: {}/{}", g, by_group[g][1], by_group[g][0]);
        Log(fmt::format("xx online: this save has {} of {} Village quests unlocked ({}):{}", open, village, groups, first));
    }
    const u32 sel = rd32(ctx, T->selector);
    const bool hub = in_town && area_type >= 0 && HubArea(static_cast<u8>(area_type));
    if (pass != Pass::Idle) {
        if (hub) {
            if (NowS() - counter_seen > 0.5 && PumpPass(ctx) && Sane(sel)) Rebuild(ctx, sel, 0);
        } else if (pass == Pass::Archive) {
            Log("xx online: the area ended before the villages' quest archive loaded");
            pass = Pass::Idle;
        } else if (Sane(sel) && (Call(ctx, T->fn_list_done, {sel}) & 0xff) != 0) {  // (the job can't be stopped)
            Log("xx online: the area ended while the Village quests loaded");
            village_job.store(false), pass = Pass::Idle;
            parked = std::move(hub_before);  // (the area's end let go of the job's list; the Hub's are ours to let go)
            hub_before.clear();
            have_village = true;
        }
        if (pass != Pass::Idle) return;
    }
    if (!have_village && parked.empty()) {
        if (!hub) g_village.store(false);
        return;
    }
    if (!hub || !Sane(sel) || rd32(ctx, sel + SEL_LIST) != list_ptr) {
        g_village.store(false);
        ReleaseParked(ctx, !hub ? "the area ended" : "a new list");
        return;
    }
    if (g_village.load() && NowS() - counter_seen > 1.0) {  // (the counter closed: the Hub's own list again)
        g_village.store(false);
        Swap(ctx, sel);
        Rebuild(ctx, sel, 0);
        Log(fmt::format("xx online: the quest counter closed: the Hub's quests again (the list holds {})", rd32(ctx, sel + SEL_COUNT)));
    }
}

}  // namespace

namespace {

// ================================================================ research
/// xx_online_trace: the monsters of the area (their ids, flags, places, health) and the hunters' areas every 3 s in a
/// quest, the town's area type as it changes; 2: the room's messages and the filter's verdicts too.
void TraceFrame(RCtx* ctx, bool in_quest, int area_type) {
    static int told_area = -2, told_slot = -2;
    const int slot = MySlot(ctx);
    if (area_type != told_area || slot != told_slot) {
        Log(fmt::format("xx online: area type {}, player {}", area_type, slot));
        told_area = area_type, told_slot = slot;
    }
    static double last = 0;
    const double now = NowS();
    if (!in_quest || now - last < trace_ms.load(std::memory_order_relaxed) / 1000.0) return;
    last = now;
    const u32 sen = rd32(ctx, T->senemy), spl = rd32(ctx, T->splayer);
    std::string hunters;
    for (int i = 0; Sane(spl) && i < 4; ++i) {
        const u32 p = rd32(ctx, spl + SPLAYER_UNITS + 4u * static_cast<u32>(i));
        hunters += Sane(p) ? fmt::format(" {}:{}", i, rd8(ctx, p + C_AREA)) : "";
    }
    const long long wall = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::system_clock::now().time_since_epoch()).count();
    Log(fmt::format("xx online: quest {}, hunters {}, the hunters' areas{} (at {})", QuestNo(ctx), Hunters(ctx), hunters, wall));
    for (u32 k = 0; Sane(sen) && k < 10; ++k) {
        const u32 en = rd32(ctx, sen + T->slots + 4 * k), info = Sane(en) ? rd32(ctx, en + T->em_status) : 0;
        if (!Sane(info)) continue;
        Log(fmt::format("xx online:  em {} {:08X} id {} kind {:04X} flags {:08X} area {}{} at ({:.0f}, {:.0f}, {:.0f}) "
                        "health {}/{}", k, en, rd16(ctx, info + ST_ID), T->em_small ? rd16(ctx, en + T->em_small - 7) : 0,
                        rd32(ctx, info + ST_FLAGS), rd8(ctx, en + C_AREA),
                        FindMarked(en, info, static_cast<u16>(rd16(ctx, info + ST_ID))) ? " (marked)" : "",
                        F32(rd32(ctx, info + 0x40)), F32(rd32(ctx, info + 0x44)), F32(rd32(ctx, info + 0x48)),
                        static_cast<s32>(rd32(ctx, info + 0x360)), static_cast<s32>(rd32(ctx, info + 0x364))));
    }
}

/// xx_online_dump=<tag>: sQuest, sQuestSelector and sGameControl as they are, into the user folder (research: where
/// the quest played's number and its hunters are).
void DumpFrame(RCtx* ctx) {
    std::string tag;
    {
        std::lock_guard lock(dump_mutex);
        tag.swap(dump_tag);
    }
    if (tag.empty() || platform == nullptr) return;
    const std::pair<const char*, std::pair<u32, u32>> what[] = {
        {"squest", {T->squest, 0x1bb0}}, {"selector", {T->selector, 0xb700}}, {"gamecontrol", {T->sgame_control, 0xa0}}};
    for (const auto& [name, at] : what) {
        const u32 p = at.first ? rd32(ctx, at.first) : 0;
        if (!Sane(p)) continue;
        std::vector<char> bytes(at.second);
        for (u32 i = 0; i < at.second; ++i) bytes[i] = static_cast<char>(rd8(ctx, p + i));
        const std::string path = platform->UserDir() + "xx_online_" + tag + "_" + name + ".bin";
        std::ofstream(path, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        Log(fmt::format("xx online: {} ({:08X}, {} bytes) written to {}", name, p, at.second, path));
    }
}

}  // namespace

void Frame(RCtx* ctx) {
    if (T == nullptr) return;
    const Hooks::GameState st = Xx::State();
    const bool in_quest = st.place == Hooks::GameState::PLACE_QUEST;
    in_quest_now.store(in_quest);
    const u32 a = AreaTypeAddr(ctx);
    const int area_type = a ? static_cast<int>(rd8(ctx, a)) : -1;
    if (st.place == Hooks::GameState::PLACE_TOWN && area_type >= 0 && area_type <= 7) {
        town.store(area_type, std::memory_order_relaxed);
    }
    // the hub host (player 0) tells its monster health to the others every 2 s
    static double told = 0;
    const double now = NowS();
    if (hooked_hp && !Crossplay() && MySlot(ctx) == 0 && now - told >= 2.0) {
        told = now;
        const Options o = Opts();
        float body[5] = {o.hp[0], o.hp[1], o.hp[2], o.hp[3], o.hp_village};
        Send(MSG_SETTINGS, 0, body, sizeof body);
    }
    {
        std::lock_guard lock(net_mutex);
        if (host.at > 0 && !in_quest && now - host.at > HOST_STALE_S) {
            Log("xx online: no word from the hub host: this game's own monster health again");
            host.at = -1e9;
        }
    }
    SyncFrame(ctx, in_quest);
    VillageFrame(ctx, st.place == Hooks::GameState::PLACE_TOWN, area_type);
    if (trace.load(std::memory_order_relaxed) > 0) TraceFrame(ctx, in_quest, area_type);
    DumpFrame(ctx);
}

void Reset() {
    std::lock_guard lock(options_mutex);
    options = Options{};
    trace.store(0);
}

bool SetOption(const std::string& key, const std::string& value) {
    const auto factor = [&value](float* to) {
        char* end = nullptr;
        const float v = std::strtof(value.c_str(), &end);
        if (end != value.c_str() && std::isfinite(v)) *to = std::clamp(v, HP_MIN, HP_MAX);
    };
    const bool on = !(value == "off" || value == "0" || value == "false" || value == "no");
    std::lock_guard lock(options_mutex);
    if (key.size() == 12 && key.compare(0, 11, "monster_hp_") == 0 && key[11] >= '1' && key[11] <= '4') {
        factor(&options.hp[key[11] - '1']);
    } else if (key == "monster_hp_village") {
        factor(&options.hp_village);
    } else if (key == "village_in_hub") {
        options.village_in_hub = on;
    } else if (key == "sync_small_monsters") {
        options.sync_small = on;
    } else if (key == "xx_online_trace") {
        trace.store(std::atoi(value.c_str()));
    } else if (key == "xx_online_test_village_clear") {
        test_clear.store(on);
    } else if (key == "xx_online_test_state") {
        test_state.store(std::atoi(value.c_str()));
    } else if (key == "xx_online_test_old") {
        test_old.store(on);
    } else if (key == "xx_online_trace_ms") {
        trace_ms.store(std::clamp(std::atoi(value.c_str()), 100, 60000));
    } else if (key == "xx_online_count_unlocked") {
        count_unlocked.store(on);
    } else if (key == "xx_online_flip_upto") {
        flip_upto.store(std::atoi(value.c_str()));
    } else if (key == "xx_online_quest_at") {
        quest_at.store(static_cast<u32>(std::strtoul(value.c_str(), nullptr, 0)));
    } else if (key == "xx_online_dump") {
        std::lock_guard dump(dump_mutex);
        dump_tag = value;
    } else {
        return false;
    }
    return true;
}

bool Supports(const std::string& key) {
    if (!Xx::Active()) return true;
    const bool hp = hooked_hp && T != nullptr && (T->quest_data != 0 || T->quest_number != 0 || quest_at.load() != 0);
    if (key == "village_in_hub") return hooked_village;
    if (key == "monster_hp_village") return hooked_village && hp;
    if (key.compare(0, 11, "monster_hp_") == 0) return hp;
    if (key == "sync_small_monsters") return hooked_sync;
    return true;
}

void Install(int version, const RCodeInfo& info, Platform* p, u32 ret, void (*log)(const std::string& line),
             std::vector<std::string>& lines) {
    log_fn = log;
    platform = p;
    call_return = ret;
    T = version == static_cast<int>(Xx::Version::Xx14)   ? &XX14
        : version == static_cast<int>(Xx::Version::Xx10) ? &XX10
        : version == static_cast<int>(Xx::Version::Gen)  ? &GEN
                                                         : nullptr;
    hooked_hp = hooked_sync = hooked_village = false;
    g_village.store(false), village_job.store(false), pass = Pass::Idle, have_village = false, list_ptr = 0;
    parked.clear(), hub_before.clear();
    g_area = -1, g_master = g_claiming = false, g_state = 0, g_master_slot = -1;
    marked.clear(), slot_areas = {};
    town.store(-1);
    {
        std::lock_guard lock(net_mutex);
        host.at = -1e9;
        claims = {};
    }
    if (T == nullptr) return;
    const auto has = [&info](std::string_view name) {
        for (u32 i = 0; info.hook_names && i < info.hook_count; ++i) {
            if (info.hook_names[i] && name == info.hook_names[i]) return true;
        }
        return false;
    };
    hooked_hp = has("uEnemy::nandoRow") && T->senemy_nando != 0;  // (and the quest's number known: HpKnown)
    hooked_sync = has("uEnemy::netReceive") && T->senemy != 0;
    hooked_village = (T->town_archive ? has("sQuestSelector::filter") && has("sQuestSelector::category")
                                      : has("sQuestSelector::listStep")) &&
                     has("sQuestSelector::categories") && has("sQuestSelector::lookup") &&
                     has("uUIQuestCounter::update") && has("uUIQuestCounter::draw") && T->fn_categories != 0 && T->fn_cat_reset != 0 &&
                     T->fn_list_load != 0 && T->fn_list_done != 0 && T->fn_arc_request != 0 && ret != 0;
    if (platform != nullptr) platform->SetPortMessageReceiver(Received);
    const Options o = Opts();
    lines.push_back(fmt::format("online ({}): monster health {} (x{:.2f} / {:.2f} / {:.2f} / {:.2f}, Village quests in the "
                                "Hub x{:.2f}), Village quests in the Hub {}, small monsters synced {}{}", T->name,
                                hooked_hp && (T->quest_data != 0 || T->quest_number != 0 || quest_at.load() != 0) ? "by hunters" : "not on this version",
                                o.hp[0], o.hp[1], o.hp[2], o.hp[3], o.hp_village,
                                !hooked_village ? "not on this version" : o.village_in_hub ? "on" : "off",
                                !hooked_sync ? "not on this version" : o.sync_small ? "on" : "off",
                                Crossplay() ? " (crossplay: all three off)" : ""));
}

}  // namespace Port::XxOnline
