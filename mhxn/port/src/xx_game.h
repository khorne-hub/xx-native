// MHXX and MH Generations (xx.h): reading the game's memory, and the game's objects as the port knows them
// (xx_game.cpp, docs/research/mhxx-game-state.md).
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>

#include "xx.h"

namespace Port::Xx {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;

void Log(const std::string& line);

/// Guest memory for one frame's reads: an address is read only where it is mapped (a page's answer is kept for the
/// frame), so a stale pointer reads as 0 instead of faulting.
class Guest {
public:
    explicit Guest(const Memory& m) : m_(m) {}
    bool Ok(u32 a, u32 n = 4) const {
        if (a < 0x00100000u || a + n < a) return false;
        const u32 first = a >> 12, last = (a + n - 1) >> 12;
        if (first == last && first == last_page_) return last_ok_;
        for (u32 p = first; p <= last; ++p) {
            auto it = pages_.find(p);
            if (it == pages_.end()) {
                const bool mapped = m_.mapped ? m_.mapped(m_.user, p << 12, 0x1000) : false;
                it = pages_.emplace(p, mapped).first;
            }
            last_page_ = p, last_ok_ = it->second;
            if (!it->second) return false;
        }
        return true;
    }
    u32 R32(u32 a) const {
        u32 v = 0;
        if ((a & 3) == 0 && Ok(a, 4)) std::memcpy(&v, m_.mem + a, 4);
        return v;
    }
    u16 R16(u32 a) const {
        u16 v = 0;
        if ((a & 1) == 0 && Ok(a, 2)) std::memcpy(&v, m_.mem + a, 2);
        return v;
    }
    u8 R8(u32 a) const { return Ok(a, 1) ? m_.mem[a] : 0; }
    /// A write (the port's own buttons, xx_buttons.cpp: what a tap on the touch screen would set), only where mapped
    void W32(u32 a, u32 v) const {
        if ((a & 3) == 0 && Ok(a, 4)) std::memcpy(m_.mem + a, &v, 4);
    }
    void W16(u32 a, u16 v) const {
        if ((a & 1) == 0 && Ok(a, 2)) std::memcpy(m_.mem + a, &v, 2);
    }
    void W8(u32 a, u8 v) const {
        if (Ok(a, 1)) m_.mem[a] = v;
    }
    float F32(u32 a) const {
        const u32 w = R32(a);
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }
    void WF32(u32 a, float f) const {
        u32 w;
        std::memcpy(&w, &f, 4);
        W32(a, w);
    }
    /// A pointer to one of the game's objects: its heap (0x08000000 up) or the linear heap (0x30000000 up, where these
    /// games keep their systems, areas and units)
    static bool Heap(u32 p) {
        return (p & 3) == 0 && ((p >= 0x08000000u && p < 0x10000000u) || (p >= 0x14000000u && p < 0x1c000000u) ||
                                (p >= 0x30000000u && p < 0x40000000u));
    }

private:
    Memory m_;
    mutable std::unordered_map<u32, bool> pages_;
    mutable u32 last_page_ = ~0u;
    mutable bool last_ok_ = false;
};

namespace Game {
/// A new boot of `version`: nothing carries over.
void Reset(Version version);
/// One frame: the state for the app. With `area`, the topmost area's class (for the log).
Hooks::GameState Step(const Guest& g, u32 frame, std::string* area);
/// For the log: what the frame saw beyond the state (the objects it read).
std::string Describe();
/// The local hunter while it is one of a quest (a uPlayerQuestNN; its weapon number in `weapon`, 15 the Prowler), else 0
/// (`weapon` -1).
u32 QuestHunter(const Guest& g, int* weapon);
/// The local hunter in a quest (a uPlayerQuestNN), else 0.
u32 QuestHunter(const Guest& g);
/// The touch screen's menu bar's button `index` (a cUIOMenuBarPanel; in a quest the third, 2, is the Kick), else 0.
u32 MenuBarPanel(const Guest& g, u32 index);
/// sGameControl, else 0.
u32 GameControl(const Guest& g);
/// The quest's own area (aQuest) among the areas alive, else 0.
u32 QuestArea(const Guest& g);
/// (the PC app's Discord Rich Presence, presence.h) where the last Step saw the hunter: the town's aVillage number (0 the
/// Hub, 1 Bherna, 2 Kokoto, 3 Pokke, 4 Yukumo, higher others; -1 not in a town) and the map's aMap number (1 the
/// Jurassic Frontier...; -1 not in a quest's map)
void Place(int* village, int* map);
/// The local hunter's name (UTF-8) and Hunter Rank (0 not known), from its record in sPlayer; false when not found.
bool Hunter(const Guest& g, std::string* name, int* hr);
}  // namespace Game

/// The game's memory as the last frame step had it (Frame's): false before the first one. The emulation thread's.
bool LastMemory(Memory* out);
/// trace_state (xx_trace) as the frame step has it: 1 and up, the arts' changes in the log too. The emulation thread's.
int TraceLevel();
/// The options as the frame step has them (Configure's, taken at a frame). The emulation thread's.
const Settings& CurrentSettings();

namespace Buttons {
/// A new boot of `version`: nothing carries over. The platform: the game's clock, the votes to end the wait.
void Reset(Version version, Platform* platform);
/// One frame, after Game::Step: the port's kick, target and skip buttons (xx_buttons.cpp).
void Step(const Guest& g, const Hooks::GameState& state, const Settings& settings, u32 frame);
}  // namespace Buttons

namespace Comfort {
/// A new boot of `version`: nothing carries over (xx_comfort.cpp).
void Reset(Version version);
/// One frame, after Game::Step, between two frames: the comforts that only write memory (the supply box's wait, A on a
/// town's event scene, A held to gather again).
void Step(const Guest& g, const Hooks::GameState& state, const Settings& settings, u32 frame);
/// (tests: xx_point_here) at the next frame, the nearest gathering point of the hunter's area with gathers left is
/// brought to the hunter's feet.
void PointHere();
/// (tests: xx_point_near) at the next frame, the hunter is brought beside the nearest gathering point of its area with
/// gathers left, the point left where the game has it.
void PointNear();
/// (tests: xx_test_rewards) the rewards' empty lists get three items each when the next rewards screen starts, and
/// the screen goes to the first list (`palico`: to the Palico's items).
void TestRewards(bool palico);
}  // namespace Comfort

}  // namespace Port::Xx
