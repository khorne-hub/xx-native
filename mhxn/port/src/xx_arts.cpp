// MHXX and MH Generations (xx.h): the Hunter Arts and the Prowler's support moves as the app's buttons. On the console
// they are touch-screen panels: an art's panel (cUIOCPanelArtGauge) gives the hunter its command for art 1, 2 or 3 when
// tapped, which the hunter's moves take as the game allows (the art's gauge full, a move that may give way to it); a
// support move's panel (cUIOCPanelSupportUse) asks the Prowler for that move. The app's buttons do the same, from the
// frame hook on the game's thread, and show each one's state by the game's own checks: the functions those panels call.
// Every address and offset is in docs/research/mhxx-arts.md, with how it was found and checked.
#include "xx.h"

#include "xx_game.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include <fmt/format.h>

namespace Port::Xx {

namespace {

struct ArtsAddresses {
    // the game's functions, each called as the touch-screen panels call it
    u32 set_command;     // (hunter, n): sets the hunter's command n for this frame; the art panel's tap sets 0x40 + art
    u32 art_ready;       // (hunter, art) -> nonzero: the art's gauge is full and the art is one of this weapon's
    u32 support_use;     // (hunter, move): the support move panel's tap; 0: the panel writes its two fields itself
    u32 support_id;      // (system, move, hunter) -> the move as the checks take it (one move has two forms); 0 none
    u32 support_check;   // (that move) -> 0 it can be used now; bit 2 the gauge is short; others the Prowler is busy
    u32 support_cost;    // (block, move, &flag, hunter) -> the move's cost in the Prowler's gauge
    u32 support_system;  // a pointer to the system the moves' data is in (support_id's first argument)
    // the hunter's fields (uPlayerQuest)
    u32 equip;           // hunter + this: its equipment's data; + block the arts' and the support moves' block
    u32 block;           // (equip's data + this: u16[3] the arts equipped, + 8 u8[8] the support moves)
    u32 gauges;          // hunter + this: s16[3] the arts' gauges; + 6, s16[3] each one's full value
    u32 flags;           // hunter + this: u32, bit 27 an art being performed (the art's move set it as it began); 0 none
    u32 art_now;         // hunter + this: u8, the art its last command named (0..2), as the hunter's check sets it
    u32 slot_active;     // the hunter's virtual (art id) -> nonzero while the art's effect lasts
    u32 slot_gauge;      // the hunter's virtual -> the Prowler's support gauge
    u32 commands;        // hunter + this: u32, its commands 64 to 95 (set_command's word for the arts: the trace's)
    // (support_use 0) the panel's own writes: the move into a u16 of the hunter's, a bit into a u32 of its
    u32 support_move, support_flags, support_bit;
    // the arts' names: [art_data] + 0x14 its table (+0x60 the count, +0x68 entries of `art_entry` bytes: +4 the art's
    // text group); [messages] the texts (+0x80 the count, +0x90 the strings: the art's name is group * `texts` + 1)
    u32 art_data;
    u32 messages;
    u32 art_entry;
    u32 texts;
    u32 unresolved;      // what a vtable's word holds while the module that fills it isn't loaded (static.crs's)
    // a Prowler's support moves, read as the game's own lookups read them (docs/research/mhxx-weapons.md): [move_data]
    // the system, + move_table its moves' table (+0x60 the count, +0x68 entries of 28 bytes: +4 u32 the move's text,
    // +0xa u16 its cost, times cost_scale in the Prowler's gauge's units); [move_names] the texts (+0x80 the count, +0x90
    // the strings: the move's name is text * 2)
    u32 move_data;
    u32 move_table;
    u32 cost_scale;
    u32 move_names;
    // hunter + this: s32, the Prowler's support gauge now, as its virtual "the gauge holds this cost" reads it (XX v1.4
    // slot 281 0x00a6e818, Gen slot 271 0x00a8fd2c: the support move's check asks it with the move's cost); slot_gauge
    // reads the gauge's capacity (XX +0x2f30, Gen +0x2c94)
    u32 support_now;
    // (research, 1.1) hunter + this: u32, Valor style's gauge, 0 to 1000 (xx_valor_fill); 0 not known
    u32 valor_gauge;
};
constexpr u32 BLOCK_SUPPORT = 8;
constexpr int SUPPORT_SLOTS = 8;
constexpr u32 COMMAND_ART = 0x40;     // the hunter's command for art 1 (+1, +2 for arts 2 and 3)
constexpr u32 FLAG_ART_PERFORMED = 1u << 27;

constexpr ArtsAddresses XX14 = {
    0x0025b1e0, 0x00a6ea78, 0x0031f0f8, 0x00911ca0, 0x0017d658, 0x00ae20c8, 0x00d3bbf8,
    0x1044, 4 + 0x210, 0x23b8, 0x23a8, 0x23b4, 99, 285, 0x10bc,
    0, 0, 0,
    0x00d3f39c, 0x00d3f398, 0x1c, 4, 0x00b86110,
    0x00d3bbf8, 0x2474, 10, 0x00d3bc00, 0x23dc,
    0x23ec,
};
constexpr ArtsAddresses XX10 = {  // (XX v1.4's, carried by tools/version_map.py and checked in the code)
    0x0025b160, 0x00a61f78, 0x0031f068, 0x0090532c, 0x0017d5e4, 0x00ad470c, 0x00d2e030,
    0x1044, 4 + 0x210, 0x23b8, 0x23a8, 0x23b4, 99, 285, 0x10bc,
    0, 0, 0,
    0x00d31e74, 0x00d31e70, 0x1c, 4, 0x00b7b494,
    0x00d2e030, 0x2474, 10, 0x00d2e038, 0x23dc,
    0x23ec,
};
constexpr ArtsAddresses GEN = {  // (from its own panels: cUIOCPanelArtGauge, cUIOCPanelSupportUse, cUIOSupportGauge)
    0x00283430, 0x00a8ff00, 0, 0, 0x00187a30, 0x00af39cc, 0,
    0xf40, 4 + 0x224, 0x21fc, 0, 0x21f8, 101, 275, 0xfb8,
    0x2c3a, 0x1fdc, 0x100,
    0x00da9944, 0x00da9940, 0x18, 5, 0x00ba54cc,
    0x00da53b0, 0x24d4, 1, 0x00da53b8, 0x2220,
    0,
};

const ArtsAddresses* A = nullptr;

// The app's request (Hooks::UseArt): the button's index and until when it stands (a few frames, as a tap held: a move
// that can't give way to the art at once may at its next frame)
std::atomic<int> asked{-1};
std::atomic<std::int64_t> asked_until{0};
constexpr std::int64_t ASK_MS = 150;
std::atomic<bool> fill_asked{false};  // (tests: art_fill, the arts' gauges full at the next frame)
// (research, 1.1: tests only, nothing of it runs unless a test sets one of these options at run time - MH4N_SET_LIVE,
// --set) xx_peek "<hex offset> <words>": the quest's hunter's u32s from that offset in the log at the next frame (up
// to 128); xx_poke "<hex offset> <hex value> [bytes]": one write there; xx_valor_fill "[value]": Valor style's gauge
// set (as hits fill it; empty: full), a hit of the hunter's then reaches Valor State, as on the console. The gauge: a
// u32 of 0 to 1000 (MHGU's at +0x2790 of its hunter, found by comparing its snapshots; XX's at +0x23ec, the same
// neighbours 0x3a4 lower: xx_poke there filled the bar over the hunter's name; Generations' not known)
std::mutex research_mutex;
u32 peek_offset = 0, peek_words = 0, poke_offset = 0, poke_value = 0;
int poke_bytes = 0;
int valor_fill = -1;  // (-1 none asked)
constexpr u32 VALOR_FULL = 1000;

std::mutex mutex;
Hooks::GameState shown;  // (arts_* only, under the mutex)
// (the emulation thread's, for the trace: the Prowler's gauge and its virtual, each move's costs and check)
u32 support_gauge = 0, support_gauge_fn = 0, gauge_fn_logged = 0;
std::int32_t support_now = 0;
u32 support_cost[Hooks::GameState::ARTS_MAX] = {}, support_why[Hooks::GameState::ARTS_MAX] = {};
std::string traced;  // (the emulation thread's: the trace's last line)
// (the emulation thread's) an art just used: its gauge was full and dropped, as the art's move empties it as it begins;
// shown in use for USED_MS, or for as long as the hunter's action stays the one it was in then (the art's own move)
u32 hunter_seen = 0;
bool was_full[3] = {};
std::int64_t used_until[3] = {}, used_cap[3] = {};
int used_action[3] = {-1, -1, -1};
constexpr std::int64_t USED_MS = 1200, USED_MOST_MS = 8000;

std::int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

/// A virtual of the hunter's that can be called: in the code (or a module's slot), its module loaded.
u32 Virtual(const Guest& g, u32 vtable, u32 slot) {
    const u32 f = vtable ? g.R32(vtable + 4 * slot) : 0;
    return f >= 0x00100000u && f != A->unresolved ? f : 0;
}

u32 Call(const GameCalls& c, u32 function, std::initializer_list<u32> args, u8* scratch = nullptr) {
    u32 a[4] = {};
    int n = 0;
    for (u32 v : args) {
        if (n < 4) a[n++] = v;
    }
    return function != 0 ? c.call(c.user, function, a, n, scratch) : 0;
}

/// A NUL-terminated string of the game's (UTF-8) into out, cut to fit.
void ReadText(const Guest& g, u32 at, char* out, std::size_t size) {
    std::size_t n = 0;
    if (at >= 0x00100000u && (at & 0xf0000000u) != 0xf0000000u) {  // (any mapped page: Guest's reads check it)
        bool tag = false;  // (the game's markup, <COL FF0000FF>...</COL>: left out)
        for (u32 i = 0; n + 1 < size && i < 256; ++i) {
            const u8 ch = g.R8(at + i);
            if (ch == 0) break;
            if (ch == '<') tag = true;
            const char c = static_cast<char>(ch < 0x20 ? ' ' : ch);  // (a line break: a space, one between words)
            if (!tag && !(c == ' ' && (n == 0 || out[n - 1] == ' '))) out[n++] = c;
            if (ch == '>') tag = false;
        }
        // (not mid-way through a character: a last one cut short by the size is left out whole)
        std::size_t lead = n, tail = 0;
        while (lead > 0 && (static_cast<u8>(out[lead - 1]) & 0xc0) == 0x80) --lead, ++tail;
        if (lead > 0 && (static_cast<u8>(out[lead - 1]) & 0xc0) == 0xc0) {
            const u8 b = static_cast<u8>(out[lead - 1]);
            const std::size_t want = b >= 0xf0 ? 3 : b >= 0xe0 ? 2 : 1;  // (its continuation bytes)
            if (tail < want) n = lead - 1;
        } else if (tail > 0 && lead == 0) {
            n = 0;
        }
    }
    out[n] = 0;
}

/// The art's name in the game's texts (the art panel's own lookup), "" when not found.
void ArtName(const Guest& g, u32 id, char* out, std::size_t size) {
    out[0] = 0;
    const u32 system = g.R32(A->art_data);
    const u32 table = Guest::Heap(system) ? g.R32(system + 0x14) : 0;
    if (!Guest::Heap(table) || id >= g.R32(table + 0x60)) return;
    const u32 entries = g.R32(table + 0x68);
    if (!Guest::Heap(entries)) return;
    const u32 group = g.R32(entries + id * A->art_entry + 4);
    const u32 texts = g.R32(A->messages);
    if (!Guest::Heap(texts) || group >= 0x10000u) return;
    const u32 index = group * A->texts + 1;
    if (index >= g.R32(texts + 0x80)) return;
    const u32 strings = g.R32(texts + 0x90);
    if (!Guest::Heap(strings)) return;
    ReadText(g, g.R32(strings + 4 * index), out, size);
}

/// A support move's entry in the game's table (XX v1.4 0x006499d4 / Gen 0x00674ba0: the count at +0x60, 28-byte entries
/// at +0x68), 0 when there is none
u32 MoveEntry(const Guest& g, u32 move) {
    const u32 system = g.R32(A->move_data);
    const u32 table = Guest::Heap(system) ? g.R32(system + A->move_table) : 0;
    if (!Guest::Heap(table) || move >= g.R32(table + 0x60)) return 0;
    const u32 entries = g.R32(table + 0x68);
    return Guest::Heap(entries) ? entries + 28 * move : 0;
}

/// A support move's cost in the Prowler's gauge's units, as the game's cost function reads it before a skill's discount
u32 MoveCost(const Guest& g, u32 move) {
    const u32 e = MoveEntry(g, move);
    return e ? g.R16(e + 0xa) * A->cost_scale : 0;
}

/// A support move's name in the game's texts (the support move panel's own lookup: XX v1.4 0x0017d3d0), "" when none
void MoveName(const Guest& g, u32 move, char* out, std::size_t size) {
    out[0] = 0;
    const u32 e = MoveEntry(g, move);
    const u32 texts = g.R32(A->move_names);
    if (!e || !Guest::Heap(texts)) return;
    const u32 index = 2 * g.R32(e + 4);
    if (index >= g.R32(texts + 0x80)) return;
    const u32 strings = g.R32(texts + 0x90);
    if (!Guest::Heap(strings)) return;
    ReadText(g, g.R32(strings + 4 * index), out, size);
}

}  // namespace

void ArtsReset(Version version) {
    A = version == Version::Xx14 ? &XX14 : version == Version::Xx10 ? &XX10 : version == Version::Gen ? &GEN : nullptr;
    asked = -1;
    traced.clear();
    hunter_seen = 0;
    std::lock_guard lock(mutex);
    shown = Hooks::GameState{};
}

void FillArts() {
    fill_asked = true;
}

bool ResearchOption(const std::string& key, const std::string& value) {
    std::lock_guard lock(research_mutex);
    if (key == "xx_peek") {
        unsigned off = 0, n = 0;
        if (std::sscanf(value.c_str(), "%x %u", &off, &n) < 1) return true;
        peek_offset = off & ~3u, peek_words = std::clamp(n, 1u, 128u);
        return true;
    }
    if (key == "xx_poke") {
        unsigned off = 0, v = 0, bytes = 4;
        if (std::sscanf(value.c_str(), "%x %x %u", &off, &v, &bytes) < 2) return true;
        poke_offset = off, poke_value = v, poke_bytes = bytes == 1 || bytes == 2 ? static_cast<int>(bytes) : 4;
        return true;
    }
    if (key == "xx_valor_fill") {
        valor_fill = value.empty() ? static_cast<int>(VALOR_FULL) : std::clamp(std::atoi(value.c_str()), 0, 1000);
        return true;
    }
    return false;
}

void UseArt(int index) {
    if (index < 0 || index >= Hooks::GameState::ARTS_MAX) return;
    asked_until = NowMs() + ASK_MS;
    asked = index;
}

void ArtsState(Hooks::GameState& s) {
    std::lock_guard lock(mutex);
    s.arts_kind = shown.arts_kind;
    s.arts_count = shown.arts_count;
    std::copy(std::begin(shown.arts), std::end(shown.arts), std::begin(s.arts));
}

void ArtsFrame(const GameCalls& calls) {
    if (A == nullptr || calls.call == nullptr) return;
    Memory m;
    if (!LastMemory(&m)) return;
    const Guest g{m};
    Hooks::GameState out;  // (arts_* only)
    const Hooks::GameState now = State();
    int weapon = -1;
    const u32 hunter = now.place == Hooks::GameState::PLACE_QUEST ? Game::QuestHunter(g, &weapon) : 0;
    if (hunter != 0) {  // (research: tests only, above)
        std::lock_guard lock(research_mutex);
        if (peek_words != 0) {
            std::string line = fmt::format("research: hunter {:08x} +{:x}:", hunter, peek_offset);
            for (u32 i = 0; i < peek_words; ++i) line += fmt::format(" {:08x}", g.R32(hunter + peek_offset + 4 * i));
            Log(line);
            peek_words = 0;
        }
        if (poke_bytes != 0 && calls.write != nullptr) {
            calls.write(calls.user, hunter + poke_offset, poke_value, poke_bytes);
            Log(fmt::format("research: hunter {:08x} +{:x} = {:x} ({} bytes)", hunter, poke_offset, poke_value,
                            poke_bytes));
            poke_bytes = 0;
        }
        if (valor_fill >= 0 && calls.write != nullptr) {
            if (A->valor_gauge != 0) {
                calls.write(calls.user, hunter + A->valor_gauge, static_cast<u32>(valor_fill), 4);
                Log(fmt::format("research: the Valor gauge set to {} for a test", valor_fill));
            } else {
                Log("research: the Valor gauge's place is not known in this version");
            }
            valor_fill = -1;
        }
    }
    const u32 equip = hunter ? g.R32(hunter + A->equip) : 0;
    const u32 block = Guest::Heap(equip) ? equip + A->block : 0;
    const u32 vtable = hunter ? g.R32(hunter) : 0;
    int slot_of[Hooks::GameState::ARTS_MAX] = {};
    if (block != 0 && now.menu != 1 && weapon >= 0 && weapon < 15) {
        // a hunter: its arts, 1 to 3 by its style (an empty one's id is 0)
        out.arts_kind = 1;
        const u32 flags = A->flags ? g.R32(hunter + A->flags) : 0;
        const int performing = (flags & FLAG_ART_PERFORMED) ? static_cast<int>(g.R8(hunter + A->art_now)) : -1;
        const u32 active_fn = Virtual(g, vtable, A->slot_active);
        const bool fill = fill_asked.exchange(false) && calls.write != nullptr;
        if (hunter != hunter_seen) {  // (another hunter, another quest: nothing carries over)
            hunter_seen = hunter;
            for (int i = 0; i < 3; ++i) was_full[i] = false, used_until[i] = used_cap[i] = 0, used_action[i] = -1;
        }
        const std::int64_t now_ms = NowMs();
        const int action = g.R16(hunter + 0x24c);  // (GameState's action: the hunter's move)
        for (int i = 0; i < 3; ++i) {
            const u32 id = g.R16(block + 2 * i);
            if (id == 0) continue;
            if (fill) {  // (tests: the gauge full, as hits fill it)
                calls.write(calls.user, hunter + A->gauges + 2 * i, g.R16(hunter + A->gauges + 6 + 2 * i), 2);
                Log(fmt::format("arts: art {} ({}) filled for a test", i + 1, id));
            }
            Hooks::GameState::Art& a = out.arts[out.arts_count];
            slot_of[out.arts_count++] = i;
            a.id = static_cast<int>(id);
            const auto cur = static_cast<std::int16_t>(g.R16(hunter + A->gauges + 2 * i));
            const auto full = static_cast<std::int16_t>(g.R16(hunter + A->gauges + 6 + 2 * i));
            a.gauge = full > 0 ? std::clamp(static_cast<float>(cur) / full, 0.0f, 1.0f) : 0.0f;
            const bool ready = Call(calls, A->art_ready, {hunter, static_cast<u32>(i)}) != 0;
            // (used: the full gauge emptied; in use while the move it began goes on, USED_MS at least)
            if (was_full[i] && cur < full) {
                used_until[i] = now_ms + USED_MS, used_cap[i] = now_ms + USED_MOST_MS, used_action[i] = -2;
            } else if (used_action[i] == -2) {
                used_action[i] = action;  // (the art's move: the hunter's action the frame after its gauge emptied)
            }
            const bool just_used = used_until[i] != 0 && (now_ms < used_until[i] ||
                                                          (action == used_action[i] && now_ms < used_cap[i]));
            if (!just_used) used_until[i] = used_cap[i] = 0, used_action[i] = -1;
            was_full[i] = full > 0 && cur >= full;
            const bool active = just_used || (i == performing) ||
                                (active_fn != 0 && Call(calls, active_fn, {hunter, id}) != 0);
            a.state = active ? Hooks::GameState::ART_IN_USE
                      : ready ? Hooks::GameState::ART_READY
                              : Hooks::GameState::ART_CHARGING;
            ArtName(g, id, a.name, sizeof(a.name));
        }
    } else if (block != 0 && now.menu != 1 && weapon == 15) {
        // the Prowler: its support moves in the order of the game's list, each with the game's own check
        out.arts_kind = 2;
        const u32 gauge_fn = Virtual(g, vtable, A->slot_gauge);
        const u32 gauge = gauge_fn ? Call(calls, gauge_fn, {hunter}) : 0;
        const u32 system = g.R32(A->support_system);
        const auto now_gauge = static_cast<std::int32_t>(g.R32(hunter + A->support_now));
        support_gauge = gauge, support_gauge_fn = gauge_fn, support_now = now_gauge;
        for (int j = 0; j < SUPPORT_SLOTS && out.arts_count < Hooks::GameState::ARTS_MAX; ++j) {
            const u32 raw = g.R8(block + BLOCK_SUPPORT + j);
            if (raw == 0 || raw == 0xff) continue;
            Hooks::GameState::Art& a = out.arts[out.arts_count];
            slot_of[out.arts_count++] = static_cast<int>(raw);
            a.id = static_cast<int>(raw);
            const u32 move = A->support_id ? Call(calls, A->support_id, {system, raw, hunter}) & 0xff : raw;
            const u32 why = Call(calls, A->support_check, {move});
            // the move's cost: the game's cost function (a skill's discount taken off), else its table's
            u8 discount[16] = {};
            const u32 cost_fn = Call(calls, A->support_cost, {equip + 4, move, kScratch, hunter}, discount) & 0xffff;
            const u32 cost_table = MoveCost(g, move);
            const u32 cost = cost_fn > 0 ? cost_fn : cost_table;
            support_cost[out.arts_count - 1] = cost_fn | cost_table << 16;
            support_why[out.arts_count - 1] = why;
            // the ring: the gauge toward the move's cost while the gauge is short, whole once the game lets it be used
            a.gauge = why == 0 ? 1.0f
                      : cost > 0 ? std::clamp(static_cast<float>(now_gauge) / static_cast<float>(cost), 0.0f, 1.0f)
                                 : 0.0f;
            a.state = why == 0 ? Hooks::GameState::ART_READY
                      : (why & 4) ? Hooks::GameState::ART_CHARGING
                                  : Hooks::GameState::ART_BUSY;
            MoveName(g, raw, a.name, sizeof(a.name));
        }
    }
    // the app's request, made as the panel's tap makes it, while the game says the art or the move can be used
    const int want = asked.load();
    if (want >= 0 && NowMs() > asked_until.load()) {
        asked = -1;
    } else if (want >= 0 && want < out.arts_count) {
        const Hooks::GameState::Art& a = out.arts[want];
        if (a.state != Hooks::GameState::ART_READY) {
            if (a.state == Hooks::GameState::ART_IN_USE || out.arts_kind == 2) asked = -1;  // (taken, or not now)
        } else if (out.arts_kind == 1) {
            Call(calls, A->set_command, {hunter, COMMAND_ART + static_cast<u32>(slot_of[want])});
        } else {
            const u32 move = static_cast<u32>(slot_of[want]);
            if (A->support_use != 0) {
                Call(calls, A->support_use, {hunter, move});
            } else if (calls.write != nullptr) {  // (the panel's own two writes)
                calls.write(calls.user, hunter + A->support_move, move, 2);
                calls.write(calls.user, hunter + A->support_flags, g.R32(hunter + A->support_flags) | A->support_bit, 4);
            }
            asked = -1;  // (the Prowler keeps the request: once)
        }
        if (TraceLevel() > 0) {
            Log(fmt::format("arts: button {} ({} {}) asked, {}", want + 1, out.arts_kind == 1 ? "art" : "support move",
                            a.id, a.state == Hooks::GameState::ART_READY ? "ready: sent" : "not ready"));
        }
    } else if (want >= 0) {
        asked = -1;
    }
    if (TraceLevel() > 0) {
        std::string line = fmt::format("arts: kind {} count {}", out.arts_kind, out.arts_count);
        for (int i = 0; i < out.arts_count; ++i) {
            const Hooks::GameState::Art& a = out.arts[i];
            line += fmt::format(" | {} {} {} {:.2f} \"{}\"", slot_of[i], a.id, "CRIB"[a.state], a.gauge, a.name);
            if (out.arts_kind == 2) {  // (the Prowler's: its gauge, the move's cost by the function and by the table)
                line += fmt::format(" (gauge {} of {}, cost {} / {}, check {:x})", support_now, support_gauge,
                                    support_cost[i] & 0xffff, support_cost[i] >> 16, support_why[i]);
            }
        }
        if (out.arts_kind == 2 && support_gauge_fn != gauge_fn_logged) {
            gauge_fn_logged = support_gauge_fn;
            line += fmt::format(" (the gauge's virtual {} at {:08x})", A->slot_gauge, support_gauge_fn);
        }
        if (hunter) {
            line += fmt::format(" (commands {:08x} flags {:08x} art {} action {:04x})", g.R32(hunter + A->commands),
                                A->flags ? g.R32(hunter + A->flags) : 0, g.R8(hunter + A->art_now),
                                g.R16(hunter + 0x24c));
        }
        if (line != traced) {
            Log(line);
            traced = line;
        }
    }
    std::lock_guard lock(mutex);
    shown.arts_kind = out.arts_kind;
    shown.arts_count = out.arts_count;
    std::copy(std::begin(out.arts), std::end(out.arts), std::begin(shown.arts));
}

}  // namespace Port::Xx
