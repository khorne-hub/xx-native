// MHXX and MH Generations (XX v1.4 and v1.0, 0004000000197100; Generations USA v1.0, 0004000000187000): what the game
// is doing, for the app (Hooks::GameState), from the game's memory once a frame, with no hook point: the runtime's frame
// watcher calls Frame at a safe point after each game frame (the frame counter is each version's port_map.txt
// FRAME_COUNTER). Nothing here runs with MH4U's or MH3U's library. docs/research/mhxx-game-state.md has every address
// and offset of the three versions and how each was found.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "hooks.h"

struct RCodeInfo;

namespace Port {
class Platform;  // (platform.h: the game's clock, the votes to end the wait after a quest)
}

namespace Port::Xx {

enum class Version { None, Xx14, Xx10, Gen };

/// Generations USA v1.0's sApp* (config/gen), which hooks.cpp's game language reads (GenGameControlReadSave): these
/// games' addresses live in their own files (port/src/xx*), not among MH4U's (config/port_addresses.txt)
constexpr std::uint32_t kGenSApp = 0x00db7e08;

/// Which of these games' versions a code library is (by its program id and the size of the code it was made from).
Version Which(const RCodeInfo& info);
const char* VersionName(Version version);

/// The game's own keyboard, MH4U's sSoftwareKeyboard in the roSwkbd module, at a version's addresses (for
/// swkbd_bridge.h's SetGameKeyboard, docs/research/mhxx-keyboard.md): the global the keyboard's pointer is in,
/// nSwkbd::TextManager::setText, nSwkbd::LineManager::findLine, sSoftwareKeyboard::finish and
/// nSwkbd::TextManager::setCursor. All zero for none.
struct KeyboardAddresses {
    std::uint32_t instance = 0, set_text = 0, find_line = 0, finish = 0, set_cursor = 0;
};
KeyboardAddresses KeyboardOf(Version version);

/// The code library loaded last is one of these games' (Install saw it). Any thread.
bool Active();

/// Where the log lines go (hooks.cpp's log).
void SetLog(void (*log)(const std::string& line));

/// From Hooks::Install: notes which version the library is and resets the state. Lines for the log go to `log`. The
/// platform: the game's clock and the votes to end the wait after a quest (skip_end), with the other port consoles.
void Install(const RCodeInfo& info, std::vector<std::string>& log, Platform* platform = nullptr);

/// The options of mh4u.ini this uses (hooks.cpp passes them at Install).
struct Settings {
    int trace_state = 0;  // trace_state: 1 the state as it changes (the area's class, the menu, the hunter), 2 also
                          // the hunter's every action
    // The port's own buttons (xx_buttons.cpp, docs/research/mhxx-buttons.md): mh4u.ini's kick, target, skip and
    // skip_end as the game's pad word has them (hooks.cpp PadBit: ZL 0x400, ZR 0x800, L 0x100...), 0 none
    std::uint32_t kick = 0;      // the touch screen's Kick (with the weapon out, the weapon's own move there)
    std::uint32_t target = 0;    // the Target Cam: the first monster, the second, off
    std::uint32_t skip = 0;      // the touch screen's Skip once a quest is complete
    std::uint32_t skip_end = 0;  // held together skip_end_hold seconds: the wait after a quest ends
    float skip_end_hold = 1.0f;
    // The comforts (xx_comfort.cpp, docs/research/mhxx-comfort.md): mh4u.ini's names, MH4U's defaults
    bool hold_gather = false;       // qol_hold_gather: A held gathers, carves, mines and catches again and again
    bool flex_cancel = false;       // qol_flex_cancel: moving or A, B, X, Y ends the flex after a drink or a meal
    bool sharpen_cancel = false;    // qol_sharpen_cancel: B ends the sharpening with a roll
    bool rewards_no_limit = false;  // qol_rewards_no_limit: the rewards' lists keep their countdown
    bool rewards_send_all = false;  // rewards_send_all: Send to Item Box sends every reward of the list, the Palico's too
    bool supply_box_wait = false;   // supply_box_wait: the supply box keeps the game's wait between items (off: none)
    bool event_skip = true;         // event_skip: A plays the rest of a town's event scene at once (the MHGU port's)
    int eat_fast = 0;               // eat_fast: 0 the game's, 1 drinks and meat as with Speed Eating, 2 drinks faster still
    // (gather_all is gather.cpp's: Gather::On)
};
void Configure(const Settings& settings);

/// The runner's --set (and MH4N_SET_LIVE) keys of these games' own: xx_trace = 0 / 1 / 2 (as trace_state);
/// xx_triggers = ZL, ZR, ZL+ZR or nothing (research: the app's ZL and ZR held, Hooks::SetHostTriggers, for a run of
/// the runner, which has no app). False for any other key. Any thread: taken at the next frame.
bool SetOption(const std::string& key, const std::string& value);

/// Guest memory as the platform has it: `mem` the host address of guest address 0 (flat memory), `mapped(user,
/// address, size)` whether a range is mapped.
struct Memory {
    std::uint8_t* mem = nullptr;
    bool (*mapped)(void* user, std::uint32_t address, std::uint32_t size) = nullptr;
    void* user = nullptr;
};

/// Once a game frame, on the emulation thread: works out the game's state.
void Frame(const Memory& memory, std::uint32_t frame);

/// The state for Hooks::CurrentGameState. Any thread.
Hooks::GameState State();

/// The game's own functions, called on its thread from a hook point (hooks.cpp's): `call` runs `function` with `count`
/// arguments (up to four, r0 to r3) and gives back its r0, every register as it was after. An argument kScratch is the
/// address of 16 bytes of the guest's stack, below the hook's own, that the function may write: read back into `scratch`
/// (when not null) once it returns (kScratch + n: the address of its byte n, for a function with two such outputs).
struct GameCalls {
    std::uint32_t (*call)(void* user, std::uint32_t function, const std::uint32_t* args, int count,
                          std::uint8_t* scratch) = nullptr;
    /// A write of the game's memory (`bytes` 1, 2 or 4) on that thread, as the game's own code would make it.
    void (*write)(void* user, std::uint32_t address, std::uint32_t value, int bytes) = nullptr;
    void* user = nullptr;
    /// As `call`, with `nstack` (up to 4) more arguments on the stack, the fifth first ([sp], then [sp + 4]...); a stack
    /// argument kScratch is the scratch's address too.
    std::uint32_t (*call_stack)(void* user, std::uint32_t function, const std::uint32_t* args, int count,
                                const std::uint32_t* stack, int nstack, std::uint8_t* scratch) = nullptr;
};
constexpr std::uint32_t kScratch = 0xfffffff0u;

/// The comforts that call the game (xx_comfort.cpp, docs/research/mhxx-comfort.md): once a frame from the frame hook on
/// the game's thread (sMain::updateFrameTiming, before the frame's systems and units), over the memory the last frame
/// step read: Send to Item Box sending every reward, the rewards' countdown held, everything from a gathering point, the
/// flex's and the sharpening's end.
void ComfortFrame(const GameCalls& calls);

/// Whether the game running does something with an option of the app's (a key of mh4u.ini): false for what these
/// games don't have or this port doesn't do on the running version yet; true for every key with another game's
/// library, or none. Any thread.
bool Supports(const std::string& key);

/// The Hunter Arts and the Prowler's support moves as the app's buttons (xx_arts.cpp, docs/research/mhxx-arts.md): once a
/// frame from the frame hook on the game's thread (sMain::updateFrameTiming), their state (with the game's own checks,
/// the functions its touch-screen panels call) and the app's requests, made as those panels make them.
void ArtsFrame(const GameCalls& calls);
/// GameState's arts_* (CurrentGameState). Any thread.
void ArtsState(Hooks::GameState& s);
/// Hooks::UseArt. Any thread.
void UseArt(int index);

/// The app's ZL and ZR (0x400, 0x800) the port's own buttons take now (a quest, the hunter played, the button set to
/// one of them): the game doesn't get those, or its ZL/ZR Control Type would act on them too (ZR as R, say). Any thread.
std::uint32_t TakenTriggers();

/// (tests: xx_test_complete, hooks.cpp's MHXX frame point) the version's own "the quest is complete" function, which
/// takes sQuest, its +0x14 and 1, and where sQuest's pointer is. False with no MHXX or Generations library.
bool TestComplete(std::uint32_t* function, std::uint32_t* squest);

}  // namespace Port::Xx
