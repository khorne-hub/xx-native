// MHXX and MH Generations (xx.h): the frame step and the state the app takes. No hook point: the runtime's frame
// watcher calls Frame at a safe point after each game frame, and everything here only reads guest memory (the port's
// own buttons, xx_buttons.cpp, write what a tap on the touch screen would).
#include "xx.h"

#include "xx_game.h"

#include <atomic>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>

#include <fmt/format.h>

#ifndef __ANDROID__
#include "presence.h"  // (the PC app's Discord Rich Presence: Info game 5 XX, 6 Generations)
#endif

extern "C" {
#include "recomp.h"  // (RCodeInfo)
}

namespace Port::Xx {

namespace {

constexpr std::uint64_t kXxProgram = 0x0004000000197100ull;   // XX v1.0 and v1.4
constexpr std::uint64_t kGenProgram = 0x0004000000187000ull;  // Generations USA v1.0

std::atomic<Version> version{Version::None};
void (*log_line)(const std::string&) = nullptr;
std::mutex state_mutex;
Hooks::GameState state;         // State(), under the mutex
Hooks::GameState state_logged;  // trace_state: the last one logged
std::string area_logged;
Settings settings;              // (the emulation thread's)
std::mutex settings_mutex;
Settings settings_next;         // Configure's and SetOption's, taken by the next Frame
bool settings_changed = false;
Memory last_memory;             // (the emulation thread's: Frame's, for the arts' frame hook)
bool memory_known = false;

}  // namespace

void ArtsReset(Version version);  // (xx_arts.cpp)
void FillArts();
bool ResearchOption(const std::string& key, const std::string& value);  // (xx_arts.cpp: tests only)

void Log(const std::string& line) {
    if (log_line) log_line("xx: " + line);
}

Version Which(const RCodeInfo& info) {
    // (the code library's text: XX v1.4 0xaf2438 bytes, XX v1.0 0xae5700, Generations 0xb1ec0c, docs/MHXX.md; XX v1.4
    // with the Spanish patch 0xaf3000, its text running on to the patch's own code past .text, with v1.4's addresses)
    if (info.title_id == kXxProgram) {
        if (info.text_size == 0xaf2438u || info.text_size == 0xaf3000u) return Version::Xx14;
        return info.text_size == 0xae5700u ? Version::Xx10 : Version::None;
    }
    if (info.title_id == kGenProgram) {
        return info.text_size == 0xb1ec0cu ? Version::Gen : Version::None;
    }
    return Version::None;
}

const char* VersionName(Version v) {
    switch (v) {
    case Version::Xx14: return "XX v1.4";
    case Version::Xx10: return "XX v1.0";
    case Version::Gen: return "Generations v1.0";
    default: return "none";
    }
}

KeyboardAddresses KeyboardOf(Version v) {
    // (docs/research/mhxx-keyboard.md: the pointer sUI's keyboard requests (XX v1.4 0x008293c4) make the keyboard into
    // and clear; the functions in roSwkbd, at its slot, the same in XX v1.4 and v1.0; v1.4's Spanish patch keeps them)
    switch (v) {
    case Version::Xx14: return {0x00d3fb70, 0x20b3a850, 0x20b38658, 0x20b3d168, 0x20b3a7c8};
    case Version::Xx10: return {0x00d326a8, 0x20b3a850, 0x20b38658, 0x20b3d168, 0x20b3a7c8};
    case Version::Gen: return {0x00daa1f0, 0x208da35c, 0x208d83bc, 0x208dccf4, 0x208da2d4};
    default: return {};
    }
}

bool Active() {
    return version.load(std::memory_order_relaxed) != Version::None;
}

void SetLog(void (*log)(const std::string& line)) {
    log_line = log;
}

void Install(const RCodeInfo& info, std::vector<std::string>& log, Platform* platform) {
    const Version v = Which(info);
    version = v;
    {
        std::lock_guard lock(state_mutex);
        state = state_logged = Hooks::GameState{};
        area_logged.clear();
    }
    Game::Reset(v);
    ArtsReset(v);
    memory_known = false;
    Buttons::Reset(v, platform);
    Comfort::Reset(v);
    if (v != Version::None) {
        log.push_back(fmt::format("MHXX: the game's state from its memory once a frame ({}, xx_*.cpp)", VersionName(v)));
    } else if (info.title_id == kXxProgram || info.title_id == kGenProgram) {
        log.push_back(fmt::format("MHXX: a version of the code ({:x} bytes) the game's state doesn't know: not read",
                                  info.text_size));
    }
}

void Configure(const Settings& s) {
    std::lock_guard lock(settings_mutex);
    settings_next = s;
    settings_changed = true;
}

bool SetOption(const std::string& key, const std::string& value) {
    if (key == "art_use") {  // (tests: the app's button for art or support move n, 1 the first: Hooks::UseArt)
        UseArt(std::atoi(value.c_str()) - 1);
        return true;
    }
    if (key == "art_fill") {  // (tests: the hunter's arts' gauges full at the next frame, as hits fill them)
        FillArts();
        return true;
    }
    if (ResearchOption(key, value)) return true;  // (research: xx_peek, xx_poke, xx_valor_fill; tests only)
    if (key == "xx_point_here") {  // (tests: a gathering point brought to the hunter, xx_comfort.cpp)
        Comfort::PointHere();
        return true;
    }
    if (key == "xx_point_near") {  // (tests: the hunter brought beside a gathering point, xx_comfort.cpp)
        Comfort::PointNear();
        return true;
    }
    if (key == "xx_test_rewards") {  // (tests: items in the rewards' empty lists, xx_comfort.cpp)
        Comfort::TestRewards(value == "palico");
        return true;
    }
    if (key == "xx_trace") {
        std::lock_guard lock(settings_mutex);
        if (!settings_changed) settings_next = settings;
        settings_next.trace_state = std::atoi(value.c_str());
        settings_changed = true;
        return true;
    }
    if (key == "xx_triggers") {  // (research: the app's ZL and ZR, for the runner)
        Hooks::SetHostTriggers(value.find("ZL") != std::string::npos, value.find("ZR") != std::string::npos);
        return true;
    }
    return false;
}

void Frame(const Memory& memory, std::uint32_t frame) {
    const Version v = version.load(std::memory_order_relaxed);
    if (v == Version::None || memory.mem == nullptr) return;
    {
        std::lock_guard lock(settings_mutex);
        if (settings_changed) settings = settings_next, settings_changed = false;
    }
    last_memory = memory, memory_known = true;
    const Guest g{memory};
    std::string area;
    Hooks::GameState s = Game::Step(g, frame, settings.trace_state > 0 ? &area : nullptr);
    if (settings.trace_state > 0) {
        const Hooks::GameState& l = state_logged;
        if (area != area_logged || s.place != l.place || s.menu != l.menu || s.front_end != l.front_end ||
            s.weapon != l.weapon || s.weapon_drawn != l.weapon_drawn || s.ranged != l.ranged ||
            s.bow_type != l.bow_type || s.item_bar_shown != l.item_bar_shown || s.touch_menu != l.touch_menu ||
            s.town_panel != l.town_panel || s.touch_items_slot != l.touch_items_slot ||
            (settings.trace_state > 1 && s.action != l.action)) {
            constexpr const char* places[] = {"other", "town", "quest"};
            Log(fmt::format("state: frame {} place {}{} menu {} weapon {} drawn {} action {:04X} ranged {} bow type {} "
                            "item bar {} touch menu {} town panel {} ({}; {})",
                            frame, s.place < 0 ? "-" : places[s.place], s.front_end == 1 ? " (the front end)" : "",
                            s.menu, s.weapon, s.weapon_drawn, static_cast<std::uint16_t>(s.action), s.ranged,
                            s.bow_type, s.item_bar_shown, s.touch_menu, s.town_panel, area, Game::Describe()));
            state_logged = s;
            area_logged = area;
        }
    }
    Buttons::Step(g, s, settings, frame);
    Comfort::Step(g, s, settings, frame);
#ifndef __ANDROID__  // (presence.cpp is the PC app's only: native/src/platform/CMakeLists.txt, as mh3u_qol.cpp's)
    // where the hunter is, for the PC app's Discord Rich Presence (while it wants the readings: the Android app never asks),
    // a few times a second: the town or the quest's map, the hunter's name, Hunter Rank and weapon (presence.h)
    if (Presence::Wanted() && frame % 20 == 0) {
        Presence::Info info;
        info.game = v == Version::Gen ? 6 : 5;
        info.menus = s.front_end == 1;
        info.quest = s.place == Hooks::GameState::PLACE_QUEST;
        info.hunter = !info.menus && (info.quest || s.place == Hooks::GameState::PLACE_TOWN);
        int village = -1, map = -1;
        Game::Place(&village, &map);
        info.town = s.place == Hooks::GameState::PLACE_TOWN ? village : -1;
        info.stage = info.quest ? map : -1;
        info.weapon = info.quest ? s.weapon : -1;
        if (info.hunter) Game::Hunter(g, &info.name, &info.hr);
        Presence::Publish(std::move(info));
    }
#endif
    std::lock_guard lock(state_mutex);
    state = s;
}

Hooks::GameState State() {
    Hooks::GameState s;
    {
        std::lock_guard lock(state_mutex);
        s = state;
    }
    ArtsState(s);
    return s;
}

bool LastMemory(Memory* out) {
    if (!memory_known) return false;
    *out = last_memory;
    return true;
}

int TraceLevel() {
    return settings.trace_state;
}

const Settings& CurrentSettings() {
    return settings;
}

}  // namespace Port::Xx
