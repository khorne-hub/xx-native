// MHXX and Generations above 30 FPS: the steps the game takes once per update instead of by its frame time
// (mhxx_fps.h; docs/research/mhxx-60fps.md has the addresses of each version and how each was found). The console runs
// these games at 30 updates a second, and the game's delta (sMain +0x5c) is in 1/60 s: 2 a frame at 30 FPS, 1 at 60.
// Most of the game multiplies by it; these did not, so above 30 FPS they ran faster. Each fix advances the step by
// s = delta / 2 of a console update (1 at 30 FPS: the game's own step, untouched), at most 1: below 30 FPS each update
// is still one console update, as on the console when it slows down.
//
// What is fixed (the MHGU port's list for the same game, found again in these games' code):
// - Monster jumps that integrate position, velocity and acceleration once per update without the delta (uEm060_00's
//   hops and body press, four blocks; a uEm057_00 move, one block): instruction hook points before each store
//   (a hooks.txt name with `@`, tools/recompile.py) give the store the value s updates on, by Newton's forward
//   differences, exact for the game's cubic sequence (pos += vel; vel += acc; acc.y += jerk).
// - The two-button window (the player's input update holds a press 2 updates for a second button: 67 ms on the
//   console, 33 ms at 60 FPS): its countdown takes s off instead of 1.
// - Mashing out of a hold (the stun): the updates of one console update give one answer, as the console's one look.
// - The buff icons' turns on the status plates (20 updates each): tunables count them in 1/60 of an update.
// - XX's tutorial pop-up wait (a countdown of 1.0 an update), as the two-button window.
// - Timers counted in updates (monsters' action timers, a touch panel's wait): `@step:` hook points.
// Off (fps_fixes = off): the game's per-update steps at any frame rate.
#include "mhxx_fps.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fmt/format.h>

extern "C" {
#include "recomp.h"
}

namespace Port::MhxxFps {
namespace {

std::atomic<bool> on{true};
std::atomic<float> step{1.0f};  // s: console updates this frame stands for, (0, 1]
std::atomic<bool> units_due{true};  // the buff tunables to be written at the next frame (an option changed)
bool generations = false;  // the library is Generations' (its own registers at some sites)
// How many times each fix changed the game's step since the last line (Frame's line every 1800 frames): jumps, the
// two-button window, mashing, timers (and the tutorial's wait)
std::atomic<u32> ran_jump{0}, ran_combo{0}, ran_mash{0}, ran_step{0};

float Step() {
    return on.load(std::memory_order_relaxed) ? step.load(std::memory_order_relaxed) : 1.0f;
}

float F32(RCtx* ctx, u32 addr) {
    const u32 v = rd32(ctx, addr);
    float f;
    std::memcpy(&f, &v, sizeof(f));
    return f;
}

// ---- monster jumps ---------------------------------------------------------------------------------------------------
// The monster's movement block (*(monster + 0x10a8) in XX, +0xfac in Generations, +0x1428 in MHGU): +0x10 velocity,
// +0x20 acceleration, +0x40 position, three floats each. A site is one store of one block, `vstr s<value>, [r<base>,
// #<offset>]` (the registers differ between XX and Generations, whose modules were compiled apart), with the jerk (the
// acceleration's change per update, y only) in s<jerk> or none.
constexpr u32 kVel = 0x10, kAcc = 0x20, kPos = 0x40;

struct JumpSite {
    const char* name;      // its hook point (config/<folder>/hooks.txt)
    int base, value;       // XX's r<base> (the block) and s<value> (what is stored)
    int gen_base, gen_value;  // Generations'
    u32 offset;            // the field stored
    int jerk;              // s<jerk>: acc.y's step, or -1
};

constexpr JumpSite kJumpSites[] = {
    // uEm060_00 (roEm060): the 3-axis jumps (the MHGU port's Volvidon body press, rising and falling), jerk in s17 (-0.2)
    {"@uEm060::jump_a_pos_x", 2, 0, 0, 0, kPos + 0, 17}, {"@uEm060::jump_a_pos_y", 0, 0, 0, 0, kPos + 4, 17},
    {"@uEm060::jump_a_pos_z", 0, 0, 0, 0, kPos + 8, 17}, {"@uEm060::jump_a_vel_x", 0, 0, 0, 0, kVel + 0, 17},
    {"@uEm060::jump_a_vel_y", 0, 0, 0, 0, kVel + 4, 17}, {"@uEm060::jump_a_vel_z", 0, 0, 0, 0, kVel + 8, 17},
    {"@uEm060::jump_a_acc_y", 0, 0, 0, 0, kAcc + 4, 17},
    {"@uEm060::jump_b_pos_x", 2, 0, 0, 0, kPos + 0, 17}, {"@uEm060::jump_b_pos_y", 0, 0, 0, 0, kPos + 4, 17},
    {"@uEm060::jump_b_pos_z", 0, 0, 0, 0, kPos + 8, 17}, {"@uEm060::jump_b_vel_x", 0, 0, 0, 0, kVel + 0, 17},
    {"@uEm060::jump_b_vel_y", 0, 0, 0, 0, kVel + 4, 17}, {"@uEm060::jump_b_vel_z", 0, 0, 0, 0, kVel + 8, 17},
    {"@uEm060::jump_b_acc_y", 0, 0, 0, 0, kAcc + 4, 17},
    // uEm060_00: the vertical hops (the MHGU port's Arzuros / Lagombi / Volvidon hops)
    {"@uEm060::hop_c_pos_y", 2, 1, 0, 1, kPos + 4, 17}, {"@uEm060::hop_c_vel_y", 0, 1, 0, 1, kVel + 4, 17},
    {"@uEm060::hop_c_acc_y", 0, 1, 0, 1, kAcc + 4, 17},
    {"@uEm060::hop_d_pos_y", 2, 0, 0, 0, kPos + 4, 17}, {"@uEm060::hop_d_vel_y", 0, 0, 0, 0, kVel + 4, 17},
    {"@uEm060::hop_d_acc_y", 0, 0, 0, 0, kAcc + 4, 17},
    // uEm057_00 (roEm057): a 3-axis move with a constant acceleration (the MHGU port's Zinogre move)
    {"@uEm057::jump_pos_x", 1, 0, 0, 0, kPos + 0, -1}, {"@uEm057::jump_pos_y", 1, 0, 0, 0, kPos + 4, -1},
    {"@uEm057::jump_pos_z", 1, 0, 0, 0, kPos + 8, -1}, {"@uEm057::jump_vel_x", 1, 0, 0, 0, kVel + 0, -1},
    {"@uEm057::jump_vel_y", 1, 0, 0, 0, kVel + 4, -1}, {"@uEm057::jump_vel_z", 1, 0, 0, 0, kVel + 8, -1},
};
constexpr int kJumpCount = static_cast<int>(std::size(kJumpSites));

/// The value one store of a jump block writes after s updates instead of one. The stores come in the game's order
/// (positions, then velocities, then the acceleration), so the fields read here are still the update's old ones.
void JumpStore(RCtx* ctx, const JumpSite& site) {
    const float s = Step();
    if (s >= 1.0f) return;  // (the game's own step)
    const u32 block = ctx->r[generations ? site.gen_base : site.base];
    const u32 field = site.offset >= kPos ? site.offset - kPos : site.offset >= kAcc ? site.offset - kAcc
                                                                                      : site.offset - kVel;
    const float p = F32(ctx, block + kPos + field), v = F32(ctx, block + kVel + field);
    const float a = F32(ctx, block + kAcc + field);
    const float j = site.jerk >= 0 && field == 4 ? ctx->f.s[site.jerk] : 0.0f;
    const float c2 = s * (s - 1.0f) * 0.5f, c3 = c2 * (s - 2.0f) / 3.0f;
    float out;
    if (site.offset >= kPos) {
        out = p + s * v + c2 * a + c3 * j;
    } else if (site.offset >= kAcc) {
        out = a + s * j;
    } else {
        out = v + s * a + c2 * j;
    }
    ctx->f.s[generations ? site.gen_value : site.value] = out;
    ran_jump.fetch_add(1, std::memory_order_relaxed);
}

template <int K>
void JumpHook(RCtx* ctx, RFunc) {
    JumpStore(ctx, kJumpSites[K]);
}

template <int... K>
constexpr std::array<RHookFn, sizeof...(K)> JumpHooks(std::integer_sequence<int, K...>) {
    return {&JumpHook<K>...};
}
constexpr auto kJumpHooks = JumpHooks(std::make_integer_sequence<int, kJumpCount>{});

// ---- the two-button window -------------------------------------------------------------------------------------------
// The player's input update (XX v1.4 0x0025c008; MHGU 0x47ca28): a press of one of the buttons that combine is held
// back while a countdown (player +0x10c8, its input block +0x1074 +0x54; MHGU +0x1448) set to 2.0 runs down by 1.0 an
// update, so a second button can join it; at 0 the press goes alone. The hook point is the countdown's store
// (`vstr s0, [r4, #0x54]`, the value `s0 - 1.0`): it stores the countdown less s instead.
void ComboCountdown(RCtx* ctx, RFunc) {
    const float s = Step();
    if (s >= 1.0f) return;
    ctx->f.s[0] = F32(ctx, ctx->r[4] + 0x54) - s;
    ran_combo.fetch_add(1, std::memory_order_relaxed);
}

// The tutorial pop-up's wait (uUITutorial::move, slot 9: XX v1.4 0x002809b0; XX only, Generations' times it by the
// delta): its +0x54 runs down by 1.0 an update (`vstr s1, [r4, #0x54]` at +0x98, the value `s1 = +0x54 - 1.0`).
void TutorialCountdown(RCtx* ctx, RFunc) {
    const float s = Step();
    if (s >= 1.0f) return;
    ctx->f.s[1] = F32(ctx, ctx->r[4] + 0x54) - s;
    ran_step.fetch_add(1, std::memory_order_relaxed);
}

// ---- timers counted in updates ---------------------------------------------------------------------------------------
// A float field that runs down (or up) by 1.0 an update: `vstr s<V>, [r<B>, #<field>]` stores it less (more) 1.0. Each
// such store is a hook point named `@step:r<B>:s<V>:<field, hex>:<dec|inc>:<what>` in the version's hooks.txt (the
// registers and the field are that version's: Generations' modules were compiled apart), and stores the field less
// (more) s instead. Monsters' action timers (their movement block +0x1bc) and a touch panel's wait.
struct StepSite {
    int base = 0, value = 0;
    u32 field = 0;
    float sign = -1.0f;
};
constexpr int kStepSlots = 32;
StepSite step_sites[kStepSlots];

template <int K>
void StepHook(RCtx* ctx, RFunc) {
    const float s = Step();
    if (s >= 1.0f) return;
    const StepSite& site = step_sites[K];
    ctx->f.s[site.value] = F32(ctx, ctx->r[site.base] + site.field) + site.sign * s;
    ran_step.fetch_add(1, std::memory_order_relaxed);
}

template <int... K>
constexpr std::array<RHookFn, sizeof...(K)> StepHooks(std::integer_sequence<int, K...>) {
    return {&StepHook<K>...};
}
constexpr auto kStepHooks = StepHooks(std::make_integer_sequence<int, kStepSlots>{});

/// `@step:r<B>:s<V>:<field>:<dec|inc>:...` -> the site; false for another name or one that doesn't parse.
bool ParseStep(std::string_view name, StepSite* out) {
    constexpr std::string_view kPrefix = "@step:";
    if (name.substr(0, kPrefix.size()) != kPrefix) return false;
    const std::string text(name.substr(kPrefix.size()));
    unsigned base = 99, value = 99, field = 0;
    char dir[4] = {};
    if (std::sscanf(text.c_str(), "r%u:s%u:%x:%3[a-z]", &base, &value, &field, dir) != 4) return false;
    if (base > 14 || value > 31 || field > 0xfffff) return false;
    const std::string_view d = dir;
    if (d != "dec" && d != "inc") return false;
    out->base = static_cast<int>(base), out->value = static_cast<int>(value), out->field = field;
    out->sign = d == "inc" ? 1.0f : -1.0f;
    return true;
}

// ---- mashing out of a hold -----------------------------------------------------------------------------------------
// The player's "mashed this update" (sPlayer::mashed: XX v1.4 0x00a5cffc, Generations 0x00a81060; MHGU 0x47f590, its
// 13 callers the holds mashed out of, the stun first): 1 on the local player (+0x104c bit 0) when this update's new
// presses (+0x1078, the buttons 0x5f0) or new stick turns (+0x1084, bits 16-23) are not 0, each such update one count
// towards the hold's end. The console looks once every 33 ms; at 60 FPS twice as often, so presses and stick turns it
// would have merged into one look (or not seen) count apiece, and the hold ends sooner. Here the answers of the updates
// that make up one console update are put together and given once, at the update that ends it (at the first update of
// a hold at once, as the console's first look).
struct MashSlot {
    u32 who = 0;      // the player
    u32 frame = 0;    // the frame of its last call
    float t = 0;      // the console update's part gone by
    bool seen = false, got = false;
};
MashSlot mash[4];
std::atomic<u32> frame_index{0};

void Mashed(RCtx* ctx, RFunc original) {
    const u32 who = ctx->r[0];
    original(ctx);
    const float s = Step();
    if (s >= 1.0f) return;
    const bool now = ctx->r[0] != 0;
    const u32 frame = frame_index.load(std::memory_order_relaxed);
    int k = 0;
    while (k < 3 && mash[k].who != 0 && mash[k].who != who) ++k;
    MashSlot& m = mash[k];
    if (m.who != who || frame - m.frame > 1) {  // a hold starts (or another player in the slot)
        m = MashSlot{};
        m.who = who, m.frame = frame - 1, m.t = 1.0f - s;
    }
    if (m.frame != frame) {  // (once an update, however many of the callers ask)
        m.frame = frame;
        m.t += s;
        m.seen = m.seen || now;
        m.got = false;
        if (m.t >= 0.999f) {  // a console update ends: its look
            m.got = m.seen;
            m.seen = false;
            m.t = std::max(0.0f, m.t - 1.0f);
        }
    } else {
        m.seen = m.seen || now;
    }
    if (now != m.got) ran_mash.fetch_add(1, std::memory_order_relaxed);
    ctx->r[0] = m.got ? 1 : 0;
}

// ---- the buff icons on the status plates -----------------------------------------------------------------------------
// cUIOStatusPlate's update (XX v1.4 0x004e1fb0; MHGU 0x834d00) turns each of its two icon slots (plate +0xf0, +0xfc:
// {index, countdown, shown}) to the next active buff when the countdown, reloaded with 20, has run down by 1 an
// update. Tunables: the two decrements (`sub r0, r0, #1`) and the reload (`mov fp, #20`) count in 1/60 of an update.
constexpr u32 kBuffUnit = 60;
const char* const kBuffTicks[] = {"uiStatusPlate::buff_tick_a", "uiStatusPlate::buff_tick_b"};
const char* const kBuffReload = "uiStatusPlate::buff_reload";
u32* buff_tick[2] = {nullptr, nullptr};
u32* buff_reload = nullptr;

void BuffUnits(float s) {
    if (!buff_reload || !buff_tick[0] || !buff_tick[1]) return;
    const bool fixed = on.load(std::memory_order_relaxed);
    const u32 tick = fixed ? std::max<u32>(1, static_cast<u32>(std::lround(s * kBuffUnit))) : 1;
    *buff_tick[0] = tick, *buff_tick[1] = tick;
    *buff_reload = fixed ? 20 * kBuffUnit : 20;
}

bool IsOn(const std::string& value) {
    return value == "1" || value == "on" || value == "true" || value == "yes";
}

}  // namespace

bool SetOption(const std::string& key, const std::string& value) {
    if (key != "fps_fixes") return false;
    on.store(IsOn(value), std::memory_order_relaxed);
    units_due.store(true, std::memory_order_relaxed);  // (the tunables at the next frame, on the game's thread)
    return true;
}

void Install(const RCodeInfo& info, std::vector<std::string>& log) {
    step.store(1.0f, std::memory_order_relaxed);
    generations = info.title_id == 0x0004000000187000ull;  // (MH Generations USA; XX v1.0 and v1.4 share 0004000000197100)
    units_due.store(true, std::memory_order_relaxed);
    if (const char* e = std::getenv("MHXX_FPS_FIXES")) on.store(IsOn(e), std::memory_order_relaxed);
    const auto address = [&](std::string_view name) -> u32 {
        for (u32 i = 0; info.hook_names && i < info.hook_count; ++i) {
            if (info.hook_names[i] && name == info.hook_names[i]) return info.hook_addrs[i];
        }
        return 0;
    };
    int jumps = 0, jumps_listed = 0;
    for (int k = 0; k < kJumpCount; ++k) {
        if (const u32 a = address(kJumpSites[k].name)) {
            ++jumps_listed;
            jumps += info.set_hook(a, kJumpHooks[k]) ? 1 : 0;
        }
    }
    bool combo = false, mashed = false;
    if (const u32 a = address("@sPlayer::combo_countdown")) combo = info.set_hook(a, ComboCountdown) != 0;
    bool tutorial = false;
    if (const u32 a = address("@uUITutorial::wait_countdown")) tutorial = info.set_hook(a, TutorialCountdown) != 0;
    int steps = 0, steps_listed = 0;
    for (u32 i = 0; info.hook_names && i < info.hook_count; ++i) {
        StepSite site;
        if (!info.hook_names[i] || !ParseStep(info.hook_names[i], &site)) continue;
        ++steps_listed;
        if (steps >= kStepSlots) continue;  // (more than the handlers: left to the game)
        step_sites[steps] = site;
        if (info.set_hook(info.hook_addrs[i], kStepHooks[steps])) ++steps;
    }
    for (MashSlot& m : mash) m = MashSlot{};
    if (const u32 a = address("sPlayer::mashed")) mashed = info.set_hook(a, Mashed) != 0;
    buff_tick[0] = buff_tick[1] = buff_reload = nullptr;
    for (u32 i = 0; info.tunable_names && i < info.tunable_count; ++i) {
        if (!info.tunable_names[i]) continue;
        const std::string_view n = info.tunable_names[i];
        if (n == kBuffTicks[0]) buff_tick[0] = &info.tunables[i];
        if (n == kBuffTicks[1]) buff_tick[1] = &info.tunables[i];
        if (n == kBuffReload) buff_reload = &info.tunables[i];
    }
    const bool buff = buff_tick[0] && buff_tick[1] && buff_reload;
    BuffUnits(1.0f);
    const auto in = [](bool set) { return set ? "on" : "not in this library"; };
    log.push_back(fmt::format("MHXX above 30 FPS ({}): monster jumps {} of {} stores, two-button window {}, mashing out "
                              "of a hold {}, buff icons {}, tutorial wait {}, timers {} of {}",
                              on.load() ? "fps_fixes on" : "fps_fixes off: the game's per-update steps", jumps,
                              jumps_listed, in(combo), in(mashed), in(buff), in(tutorial), steps, steps_listed));
}

std::string Frame(float delta) {
    const u32 frame = frame_index.fetch_add(1, std::memory_order_relaxed) + 1;
    // s: the console's updates this frame stands for; the console's own 30 (delta about 2) is s = 1 exactly
    float s = delta > 0.0f && std::isfinite(delta) ? delta * 0.5f : 1.0f;
    if (s > 0.95f) s = 1.0f;
    if (s < 0.01f) s = 0.01f;
    if (s != step.load(std::memory_order_relaxed) || units_due.exchange(false, std::memory_order_relaxed)) {
        step.store(s, std::memory_order_relaxed);
        BuffUnits(s);
    }
    if (frame % 1800 != 0) return {};
    const u32 j = ran_jump.exchange(0), c = ran_combo.exchange(0), m = ran_mash.exchange(0), t = ran_step.exchange(0);
    if (j + c + m + t == 0) return {};
    return fmt::format("MHXX above 30 FPS: the last 1800 frames' steps (s {:.2f}): jump stores {}, two-button window {}, "
                       "mash answers changed {}, timers {}", s, j, c, m, t);
}

}  // namespace Port::MhxxFps
