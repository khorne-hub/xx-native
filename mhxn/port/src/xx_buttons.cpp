// MHXX and MH Generations (xx.h): the port's own buttons, as MH4U's and MH3U's ports have them (mh4u.ini kick, target;
// docs/research/mhxx-buttons.md has how each was found, in the three versions).
//
// - kick: what a tap on the touch screen's Kick does (the menu bar's third button in a quest; with the weapon out the
//   weapon's own move there, the game's "special attack"). The button asks the hunter for its command 0x4f, which is
//   what the Kick's tap asks for (cUIOMenuBarPanel's update, XX v1.4 0x00240f38), and only while the game lets that
//   button take a touch (its +0x5c / Generations +0x54, which the game works out each frame: the hunter able to kick).
//   With the game's own Kick option on Type 2 (START kicks and the touch screen has the menu there) the hunter's own
//   rules alone decide, as for START. The hunter turns the command into its pad's kick bit 0x1000 (XX v1.4 0x0025c3ec).
// - target: what the game's own ZL/ZR Control Type 4 does with ZR (uQuestCamera's update, XX v1.4 0x003580b0): the
//   Target Cam on the first large monster, then the second, then off. The button asks for the commands the touch
//   screen's Target Cam panel asks for with its taps (0x49 the first monster's icon, 0x4a the second's), the one that
//   takes the camera where ZR would from where it is. The app's tap on the target camera (Hooks::TapTargetCamera) too.
// - skip_end: the end of the wait after a quest (the carving time before the return), as MH4U's and MH3U's ports have
//   it: the buttons held together skip_end_hold seconds ask for it, and once every port console in the session has
//   asked (Platform::EndSkipAgreed) the wait is cut as running out does. sQuest's update goes to its end state (+0x44 3,
//   Generations +0x40 2: XX v1.4 0x0091c5a4) and on to the next (4, Generations 3) while the quest's area (aQuest, in
//   the roQuest module) counts the wait down in its +0xac, a unit a whole frame of the game's rate (+0xb0 the fraction:
//   XX v1.4 0x20b01114; 600 for a quest complete at 30); 0 there is the end.
// No hook point: written once a frame after the game's frame, where a tap's request waits for the hunter's next update
// (its requests stay set until that update has read them).
#include "xx.h"

#include "platform.h"
#include "xx_game.h"

#include <algorithm>
#include <atomic>

#include <fmt/format.h>

namespace Port::Hooks {
// (hooks.cpp: the state the app reads through hooks.h, MH3U's way: mh3u_qol.cpp)
void Mh3uEndSkip(bool offered, float hold, bool requested);
std::uint32_t Mh3uHostTriggers();
bool Mh3uTakeTargetTap();
}  // namespace Port::Hooks

namespace Port::Xx::Buttons {

namespace {

// A version's addresses and offsets (docs/research/mhxx-buttons.md)
struct Addresses {
    u32 spad;              // sPad*: +0x8c the buttons held, the word sPad::processInput builds (ZL 0x400, ZR 0x800)
    u32 camera_holder;     // the system whose +0x1c is the main view's camera: in a hunt the uQuestCamera
    u32 vt_quest_camera;   // uQuestCamera's vtable
    u32 cam_target;        // u8 of uQuestCamera: the Target Cam's monster, 0 off, 1 the first, 2 the second (3 both,
                           // in the camera's other mode)
    u32 cam_ready;         // u8[4] of uQuestCamera: +0 the first monster may be targeted, +1 the second, +2 that other
                           // mode, +3 which are there (0 none, 1 the first, 2 the second, 3 both)
    u32 hunter_requests;   // u32[3] of the hunter: the commands asked of it, a bit each (the touch screen's panels')
    u32 panel_kind;        // u8 of a cUIOMenuBarPanel: which button it is
    u32 panel_on;          // u8 of a cUIOMenuBarPanel: 1 it takes a touch
    u32 kick_option;       // u8 of sGameControl: the Kick option, 1 Type 2 (START kicks, the touch screen has the menu)
    u8 kick_kinds[4];      // the menu bar's third button in a quest when it is the Kick (one per weapon's move)
    u32 squest;            // sQuest*
    u32 quest_state;       // u32 of sQuest: its update's state
    u32 quest_ended;       // that state once the quest is over (complete or failed), and the next one, the wait before
                           // the return (the update goes on to it at once offline; a hub's host to the one after it)
    u32 quest_complete;    // (tests) sQuest's own "the quest is complete" (sQuest, its +0x14, 1 success)
};

constexpr u32 SPAD_HELD = 0x8c;
constexpr u32 CAMERA = 0x1c;
constexpr u32 KICK_PANEL = 2;
constexpr u32 CMD_KICK = 0x4f, CMD_TARGET_FIRST = 0x49, CMD_TARGET_SECOND = 0x4a;
constexpr u32 HUNTER_ACTION = 0x24c;  // u16 (xx_game.cpp's)

constexpr u32 AREA_WAIT = 0xac;  // s32 of aQuest: the wait before the return, in units (the game's rate a second)

constexpr Addresses XX14 = {0x00d4bf54, 0x00d3a040, 0x00cc8db0, 0x941, 0x960, 0x10b4, 0x81, 0x5c, 0x66, {1, 10, 11, 15},
                            0x00d3d24c, 0x44, 3, 0x009163a8};
constexpr Addresses XX10 = {0x00d3efe0, 0x00d2c170, 0x00cbb978, 0x941, 0x960, 0x10b4, 0x81, 0x5c, 0x66, {1, 10, 11, 15},
                            0x00d2f89c, 0x44, 3, 0x00909a34};
constexpr Addresses GEN = {0x00db7e68, 0x00da2360, 0x00d432d8, 0x7e1, 0x800, 0xfb0, 0x79, 0x54, 0x62, {1, 10, 11, 1},
                           0x00da7134, 0x40, 2, 0x00913e18};

const Addresses* A = nullptr;
Platform* platform = nullptr;
u32 held_last = 0;
std::atomic<u32> taken{0};
int trace_frames = 0;     // trace_state: frames left to log after a press
u32 kinds_logged = ~0u;   // trace_state: the menu bar's buttons as last logged
// the end of the wait (skip_end)
bool waiting = false;          // last frame: the wait after a quest ran
double end_hold_since = 0;     // the game's seconds when the buttons were first held together, 0 not held
bool end_requested = false, end_cut = false;
u32 state_logged = ~0u;        // trace_state: sQuest's state as last logged
std::int32_t left_last = 0;    // the wait last frame (a new one of the end's waits starts higher)

bool KickKind(u32 kind) {
    for (const u8 k : A->kick_kinds) {
        if (k == kind) return true;
    }
    return false;
}

void Request(const Guest& g, u32 hunter, u32 command) {
    const u32 word = hunter + A->hunter_requests + 4 * (command >> 5);
    g.W32(word, g.R32(word) | 1u << (command & 31));
}

/// The uQuestCamera of the hunt, else 0.
u32 QuestCamera(const Guest& g) {
    const u32 holder = g.R32(A->camera_holder);
    const u32 camera = Guest::Heap(holder) ? g.R32(holder + CAMERA) : 0;
    return Guest::Heap(camera) && g.R32(camera) == A->vt_quest_camera ? camera : 0;
}

/// The Target Cam panel's command that takes the camera where the game's own ZR (ZL/ZR Control Type 4) would: off, the
/// first monster, the second, off (in the camera's other mode: the first, both, the second, off). 0: none would.
u32 TargetCommand(u32 target, u32 first, u32 second, u32 mode, u32 which) {
    if (mode != 0) {
        if (!first || !second) return 0;
        return target <= 1 ? CMD_TARGET_FIRST : CMD_TARGET_SECOND;  // (0 -> 1 -> 3 -> 2 -> 0)
    }
    switch (which) {
    case 1: return first ? CMD_TARGET_FIRST : 0;
    case 2: return second ? CMD_TARGET_SECOND : 0;
    case 3:
        if (target == 0) return first ? CMD_TARGET_FIRST : second ? CMD_TARGET_SECOND : 0;
        if (target == 1) return second ? CMD_TARGET_SECOND : CMD_TARGET_FIRST;  // (the first's icon again: off)
        return CMD_TARGET_SECOND;                                               // (the second's again: off)
    default: return 0;
    }
}

const char* Name(u32 bits) {
    switch (bits) {
    case 0x400: return "ZL";
    case 0x800: return "ZR";
    case 0x100: return "L";
    case 0x200: return "R";
    case 0x2000: return "A";
    case 0x4000: return "B";
    case 0x1000: return "X";
    case 0x8000: return "Y";
    case 0x8: return "START";
    default: return "a button";
    }
}

/// The end of the wait after a quest (skip_end): its buttons held together skip_end_hold seconds ask for it; once
/// every port console has, the wait is cut. Hooks::SkipOffered and the hold's progress go to the app.
void EndWaitStep(const Guest& g, const Hooks::GameState& state, const Settings& settings, u32 held, u32 frame) {
    const u32 quest = g.R32(A->squest);
    const u32 quest_state = Guest::Heap(quest) ? g.R32(quest + A->quest_state) : ~0u;
    const u32 area = state.place == Hooks::GameState::PLACE_QUEST ? Game::QuestArea(g) : 0;
    const std::int32_t left = area ? static_cast<std::int32_t>(g.R32(area + AREA_WAIT)) : 0;
    if (settings.trace_state > 0 && quest_state != state_logged) {
        Log(fmt::format("buttons: frame {} sQuest's state {} (the quest's area {:08x}, its wait {})", frame,
                        static_cast<std::int32_t>(quest_state), area, left));
        state_logged = quest_state;
    }
    // (the end state, then the wait's: the next one, or for a hub's host the one after it, which its update takes when
    // sQuest's +0x1556 is 2 (Generations' +0x4b6) and which holds the same wait in the area; two phones in XX 1.4's Hub:
    // the host 1 -> 5, the other 3 -> 4)
    const bool ended = area != 0 && quest_state >= A->quest_ended && quest_state <= A->quest_ended + 2;
    if (!ended || (!waiting && left <= 0)) {
        if (waiting) {  // (the quest's end is over: the next quest anew)
            Log(fmt::format("skip: the wait is over{}", end_cut ? " (cut)" : ""));
            waiting = end_requested = end_cut = false, end_hold_since = 0;
            if (platform) platform->VoteEndSkip(false);
        }
        Hooks::Mh3uEndSkip(false, 0.0f, false);
        return;
    }
    if (left <= 0) {  // (between two of the end's waits: the request stands)
        left_last = 0;
        Hooks::Mh3uEndSkip(false, end_requested ? 1.0f : 0.0f, end_requested);
        return;
    }
    if (!waiting) {
        waiting = true;
        Log(fmt::format("skip: the quest is over, the wait before the return is {} units", left));
    } else if (left > left_last + 1) {
        Log(fmt::format("skip: the next wait of the end, {} units", left));
    }
    left_last = left;
    float hold = end_requested ? 1.0f : 0.0f;
    const u32 combo = settings.skip_end;
    if (combo && !end_requested && (held & combo) == combo) {
        const double now = platform ? platform->GameSeconds() : 0.0;
        if (end_hold_since == 0) end_hold_since = now > 0 ? now : 1e-9;
        hold = std::min(1.0f, static_cast<float>((now - end_hold_since) / std::max(0.2f, settings.skip_end_hold)));
        if (hold >= 1.0f) {
            end_requested = true;
            if (platform) platform->VoteEndSkip(true);
            Log("skip: the buttons held: asking to end the wait");
        }
    } else if (!end_requested) {
        end_hold_since = 0;
    }
    Hooks::Mh3uEndSkip(true, hold, end_requested);
    // (the end has more than one wait in the area's +0xac: the scene of "Quest complete!" and then the stamp's, each set
    // as the one before runs out: once asked and agreed, each is cut as it comes, until the return)
    if (end_requested && (end_cut || !platform || platform->EndSkipAgreed())) {
        g.W32(area + AREA_WAIT, 0);
        Log(fmt::format("skip: {}the wait ended with {} units left", end_cut ? "" : "everyone asked; ", left));
        end_cut = true;
    }
}

}  // namespace

void Reset(Version version, Platform* p) {
    A = version == Version::Xx14 ? &XX14 : version == Version::Xx10 ? &XX10 : version == Version::Gen ? &GEN : nullptr;
    platform = p;
    held_last = 0;
    taken = 0;
    trace_frames = 0;
    kinds_logged = ~0u;
    waiting = end_requested = end_cut = false, end_hold_since = 0;
    state_logged = ~0u;
    left_last = 0;
    Hooks::Mh3uEndSkip(false, 0.0f, false);
}

void Step(const Guest& g, const Hooks::GameState& state, const Settings& settings, u32 frame) {
    if (A == nullptr) return;
    const u32 pad = g.R32(A->spad);
    const u32 held = (Guest::Heap(pad) ? g.R32(pad + SPAD_HELD) : 0) | Hooks::Mh3uHostTriggers();
    const u32 pressed = held & ~held_last;
    held_last = held;
    const bool tapped = Hooks::Mh3uTakeTargetTap();
    const bool hunting = state.place == Hooks::GameState::PLACE_QUEST && state.menu == 0;
    // the app's ZL and ZR these buttons take from the game (Hooks::GameTriggers): in a quest, the hunter played
    taken.store(hunting ? (settings.kick | settings.target) & 0xc00u : 0u, std::memory_order_relaxed);
    const u32 hunter = state.place == Hooks::GameState::PLACE_QUEST ? Game::QuestHunter(g) : 0;
    const u32 panel = hunter ? Game::MenuBarPanel(g, KICK_PANEL) : 0;
    if (settings.trace_state > 0 && state.place == Hooks::GameState::PLACE_QUEST) {
        // (research: the menu bar's buttons, their kind and whether each takes a touch, as they change)
        u32 kinds = 0;
        for (u32 i = 0; i < 4; ++i) {
            const u32 p = Game::MenuBarPanel(g, i);
            const u32 k = p ? (g.R8(p + A->panel_kind) & 0x7fu) | (g.R8(p + A->panel_on) == 1 ? 0x80u : 0u) : 0x7fu;
            kinds = kinds << 8 | k;
        }
        if (kinds != kinds_logged) {
            Log(fmt::format("buttons: frame {} the menu bar's buttons {:08X} (a kind each, 0x80 on)", frame, kinds));
            kinds_logged = kinds;
        }
    }
    // (the wait after a quest: the end's buttons held together are the end, not a kick or the target)
    const bool ending = waiting && settings.skip_end && (held & settings.skip_end) == settings.skip_end;
    if (settings.kick && (pressed & settings.kick) && hunter && !ending) {
        const u32 control = Game::GameControl(g);
        const u32 kind = panel ? g.R8(panel + A->panel_kind) : 0xff;
        const bool start_kicks = control && g.R8(control + A->kick_option) == 1;  // (Type 2: the touch screen's menu)
        if (panel && KickKind(kind) && g.R8(panel + A->panel_on) == 1) {
            Request(g, hunter, CMD_KICK);
            Log(fmt::format("buttons: kick ({}): the touch screen's Kick (kind {}), the hunter's command {:#x}",
                            Name(settings.kick), kind, CMD_KICK));
            trace_frames = 20;
        } else if (start_kicks && state.menu == 0) {
            Request(g, hunter, CMD_KICK);
            Log(fmt::format("buttons: kick ({}): as START with the Kick option on Type 2", Name(settings.kick)));
            trace_frames = 20;
        } else {
            Log(fmt::format("buttons: kick ({}): the touch screen's Kick takes no touch now (kind {}, on {})",
                            Name(settings.kick), kind, panel ? g.R8(panel + A->panel_on) : 0));
        }
    }
    if (((settings.target && (pressed & settings.target) && !ending) || tapped) && hunter && state.menu == 0) {
        const u32 camera = QuestCamera(g);
        if (camera) {
            const u32 now = g.R8(camera + A->cam_target);
            const u32 first = g.R8(camera + A->cam_ready), second = g.R8(camera + A->cam_ready + 1);
            const u32 mode = g.R8(camera + A->cam_ready + 2), which = g.R8(camera + A->cam_ready + 3);
            const u32 command = TargetCommand(now, first, second, mode, which);
            if (command) Request(g, hunter, command);
            Log(fmt::format("buttons: target ({}): the Target Cam on {} (ready {}{}, mode {}, there {}): {}",
                            tapped ? "a tap" : Name(settings.target), now, first, second, mode, which,
                            command ? fmt::format("the panel's command {:#x}", command) : std::string("no monster")));
            trace_frames = 20;
        }
    }
    EndWaitStep(g, state, settings, held, frame);
    if (settings.trace_state > 0 && trace_frames > 0 && hunter) {
        // (research: what the hunter and the camera do in the frames after a press)
        --trace_frames;
        const u32 camera = QuestCamera(g);
        Log(fmt::format("buttons: frame {} hunter action {:04X} requests {:08X} {:08X} {:08X} target {}", frame,
                        g.R16(hunter + HUNTER_ACTION), g.R32(hunter + A->hunter_requests),
                        g.R32(hunter + A->hunter_requests + 4), g.R32(hunter + A->hunter_requests + 8),
                        camera ? g.R8(camera + A->cam_target) : -1));
    }
}

}  // namespace Port::Xx::Buttons

namespace Port::Xx {

std::uint32_t TakenTriggers() {
    return Buttons::taken.load(std::memory_order_relaxed);
}

bool TestComplete(std::uint32_t* function, std::uint32_t* squest) {
    if (Buttons::A == nullptr) return false;
    *function = Buttons::A->quest_complete;
    *squest = Buttons::A->squest;
    return true;
}

}  // namespace Port::Xx
