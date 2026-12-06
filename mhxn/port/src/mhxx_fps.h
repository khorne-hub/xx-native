// MHXX and Generations above 30 FPS: what the game counts once per update instead of by its frame time (mhxx_fps.cpp,
// docs/research/mhxx-60fps.md). The console runs these games at 30 updates a second; at 60 a step of the game's that
// is not scaled by its delta runs twice as fast. Each fix here makes one such step count in the frame's time instead:
// at 30 FPS and below the game's own step, unchanged. The frame-rate cap itself is hooks.cpp's (MhxxFrameTiming).
#pragma once

#include <string>
#include <vector>

struct RCtx;
struct RCodeInfo;

namespace Port::MhxxFps {

/// The options (mh4u.ini, the runner's --set): fps_fixes (on/off, on unless set: off gives the game's per-update steps
/// at any frame rate, to compare). False for another key.
bool SetOption(const std::string& key, const std::string& value);

/// hooks.cpp's InstallMhxx: this library's hook points of the fixes, by name (config/<folder>/hooks.txt); a line for
/// the log each.
void Install(const RCodeInfo& info, std::vector<std::string>& log);

/// hooks.cpp's sMain::updateFrameTiming, after the game's limiter: the delta of the frame that now runs, in 1/60 s
/// (sMain +0x5c: 2 at the game's 30 FPS, 1 at 60). Every 1800 frames a line for the log when a fix changed something
/// (how many times each), else "".
std::string Frame(float delta);

}  // namespace Port::MhxxFps
