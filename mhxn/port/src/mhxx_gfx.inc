// ---- MHXX and Generations: the picture's options (included by hooks.cpp in its MHXX section, inside its anonymous
// namespace) ---------------------------------------------------------------------------------------------------------
// The screen filters (bloom, motion_blur, depth_of_field, radial_blur, haze), the particle effects (effects) and the
// grass (grass) of the three libraries (XX v1.4, XX v1.0, Generations), with MH4U's and MH3U's options and the MHGU
// port's Grass (docs/research/mhxx-gfx-options.md). Each is a unit class whose draw into one of the scene's passes is
// vtable slot 12 (+0x30, render(this, cDraw*)), as in MH4U and MH3U: here those draws are hook points
// (config/<folder>/hooks.txt, the same names in the three, found by the class's vtable: tools/mt_vtables.py slot <class>
// 12), and a draw whose option is off returns at once. The options are read at every call, so a change applies on the
// next frame; nothing else of the game changes (the units still update: an effect still plays its sound and does what
// it does, only its particles are not drawn).
//   - screen filters: the 7 uFilter classes MH4U's five options cover (uMultiBlurFilter with motion blur, uBokehFilter
//     with depth of field, as MH4U's); the other 7 (colour correction, colour and fade, cross-fade, image plane and its
//     range, outline, TV noise) are the game's fades and screen tints and stay;
//   - effects: uEffect's draw (uEffect, its subclasses uProofEffect and uMHProofEffect, and uCameraEffect, whose draw is
//     a nop that falls into uEffect's), uSimpleEffect's and uGsParticle's: what MH4U's Effects and the MHGU port's leave
//     out. uEffect2D (the HUD's 2D effects) and uProofEffectModel (models used as effects) stay, as in the MHGU port;
//   - grass: uGrass2, a map area's grass field (its rGrass2), drawn into every pass from there (the shadow and depth
//     passes too), as the MHGU port's Grass. The plants that are part of an area's model stay.
// With trace_filters, every 10 s of game time the draws of each class (drawn and left out) and the vtables seen.

enum class MhxxGfxGroup : u8 { Filter, Effects, Grass };
struct MhxxGfxDraw {
    const char* name;  // its hook point's (config/<folder>/hooks.txt)
    MhxxGfxGroup group;
    u32 filter;        // (Filter) the FILTER_* bit that leaves it out
};
constexpr MhxxGfxDraw MHXX_GFX_DRAWS[] = {
    {"uBloomFilter::render", MhxxGfxGroup::Filter, FILTER_BLOOM},
    {"uMotionBlurFilter::render", MhxxGfxGroup::Filter, FILTER_MOTION_BLUR},
    {"uMultiBlurFilter::render", MhxxGfxGroup::Filter, FILTER_MOTION_BLUR},
    {"uDOFFilter::render", MhxxGfxGroup::Filter, FILTER_DEPTH_OF_FIELD},
    {"uBokehFilter::render", MhxxGfxGroup::Filter, FILTER_DEPTH_OF_FIELD},
    {"uRadialBlurFilter::render", MhxxGfxGroup::Filter, FILTER_RADIAL_BLUR},
    {"uHazeFilter::render", MhxxGfxGroup::Filter, FILTER_HAZE},
    {"uEffect::render", MhxxGfxGroup::Effects, 0},
    {"uSimpleEffect::render", MhxxGfxGroup::Effects, 0},
    {"uGsParticle::render", MhxxGfxGroup::Effects, 0},
    {"uGrass2::render", MhxxGfxGroup::Grass, 0},
};
constexpr u32 MHXX_GFX_COUNT = static_cast<u32>(std::size(MHXX_GFX_DRAWS));

bool MhxxGfxOn(const MhxxGfxDraw& d) {
    switch (d.group) {
    case MhxxGfxGroup::Filter: return !(options.filters_off & d.filter);
    case MhxxGfxGroup::Effects: return options.effects;
    case MhxxGfxGroup::Grass: return options.grass;
    }
    return true;
}

// What the log last said: the filters left out (all ones: nothing said yet), effects and grass (1 drawn, 0 left out,
// -1 nothing said yet). Said the first time a draw sees a change, so a line shows the option reached the game's draws.
std::atomic<u32> mhxx_filters_said{0xFFFFFFFF};
std::atomic<int> mhxx_effects_said{-1}, mhxx_grass_said{-1};
bool mhxx_gfx_hooked[MHXX_GFX_COUNT] = {};

std::string MhxxGfxNames(MhxxGfxGroup group) {
    std::string names;
    for (u32 i = 0; i < MHXX_GFX_COUNT; ++i) {
        if (MHXX_GFX_DRAWS[i].group == group && mhxx_gfx_hooked[i]) {
            const std::string_view n = MHXX_GFX_DRAWS[i].name;
            names += (names.empty() ? "" : ", ") + std::string(n.substr(0, n.find("::")));
        }
    }
    return names;
}

void MhxxGfxSay(const MhxxGfxDraw& d, bool on) {
    if (d.group == MhxxGfxGroup::Filter) {
        const u32 off = options.filters_off;
        if (mhxx_filters_said.load(std::memory_order_relaxed) == off) {
            return;  // (every draw comes here: a read, no write, while nothing changes)
        }
        const u32 was = mhxx_filters_said.exchange(off, std::memory_order_relaxed);
        if (was != off && (was != 0xFFFFFFFF || off != 0)) {
            std::string names;
            for (const auto& [name, bit] : FILTER_OPTIONS) {
                if (off & bit) names += (names.empty() ? "" : ", ") + std::string(name);
            }
            LogInfo("screen filters off: {}", names.empty() ? "none" : names);
        }
        return;
    }
    std::atomic<int>& said = d.group == MhxxGfxGroup::Effects ? mhxx_effects_said : mhxx_grass_said;
    if (said.load(std::memory_order_relaxed) == (on ? 1 : 0)) {
        return;
    }
    const int was = said.exchange(on ? 1 : 0, std::memory_order_relaxed);
    if (was == (on ? 1 : 0) || (was == -1 && on)) {
        return;
    }
    if (d.group == MhxxGfxGroup::Effects) {
        LogInfo("effects: the game's particle effects {} ({})", on ? "drawn" : "left out", MhxxGfxNames(d.group));
    } else {
        LogInfo("grass: the maps' grass fields {} ({})", on ? "drawn" : "left out", MhxxGfxNames(d.group));
    }
}

// (trace_filters) draws since the last line, by hook point; the first vtables seen at each (a draw shared by classes)
constexpr u32 MHXX_GFX_VTABLES = 4;
std::atomic<u32> mhxx_gfx_drawn[MHXX_GFX_COUNT], mhxx_gfx_skipped[MHXX_GFX_COUNT];
std::atomic<u32> mhxx_gfx_vtables[MHXX_GFX_COUNT][MHXX_GFX_VTABLES];
std::atomic<double> mhxx_gfx_trace_at{0.0};

void MhxxGfxTrace(RCtx* ctx, u32 i, bool on) {
    (on ? mhxx_gfx_drawn : mhxx_gfx_skipped)[i].fetch_add(1, std::memory_order_relaxed);
    const u32 vtable = rd32(ctx, ctx->r[0]);
    for (std::atomic<u32>& slot : mhxx_gfx_vtables[i]) {
        u32 seen = 0;
        if (slot.compare_exchange_strong(seen, vtable) || seen == vtable) {
            break;  // (written in the first free slot, or already there)
        }
    }
    const double now = EmulatedSeconds();
    double due = mhxx_gfx_trace_at.load(std::memory_order_relaxed);
    if (now < due || !mhxx_gfx_trace_at.compare_exchange_strong(due, now + 10.0)) {
        return;
    }
    std::string line;
    for (u32 k = 0; k < MHXX_GFX_COUNT; ++k) {
        const u32 drawn = mhxx_gfx_drawn[k].exchange(0), skipped = mhxx_gfx_skipped[k].exchange(0);
        if (drawn == 0 && skipped == 0) {
            continue;
        }
        std::string vtables;
        for (const std::atomic<u32>& slot : mhxx_gfx_vtables[k]) {
            if (const u32 v = slot.load(std::memory_order_relaxed)) vtables += fmt::format("{}{:08x}", vtables.empty() ? "" : " ", v);
        }
        line += fmt::format("{}{} {} drawn, {} left out (vtables {})", line.empty() ? "" : "; ", MHXX_GFX_DRAWS[k].name,
                            drawn, skipped, vtables);
    }
    LogInfo("picture at {:.0f} s, the last 10 s's draws: {}", now, line.empty() ? "none" : line);
}

template <u32 I>
void MhxxGfxRender(RCtx* ctx, RFunc original) {
    static_assert(I < MHXX_GFX_COUNT);
    const MhxxGfxDraw& d = MHXX_GFX_DRAWS[I];
    const bool on = MhxxGfxOn(d);
    MhxxGfxSay(d, on);
    if (options.trace_filters) {
        MhxxGfxTrace(ctx, I, on);
    }
    if (!on) {
        rc_hook_return(ctx);  // (render returns nothing)
        return;
    }
    original(ctx);
}
constexpr RHookFn MHXX_GFX_HOOKS[] = {
    MhxxGfxRender<0>, MhxxGfxRender<1>, MhxxGfxRender<2>, MhxxGfxRender<3>, MhxxGfxRender<4>,  MhxxGfxRender<5>,
    MhxxGfxRender<6>, MhxxGfxRender<7>, MhxxGfxRender<8>, MhxxGfxRender<9>, MhxxGfxRender<10>,
};
static_assert(std::size(MHXX_GFX_HOOKS) == MHXX_GFX_COUNT, "one handler a draw");

/// InstallMhxx's part: the draws' hook points, by name (a library built before them has none: the options do nothing
/// there, and the log says so).
std::vector<std::string> MhxxGfxInstall(const RCodeInfo& info, std::vector<std::string> log) {
    mhxx_filters_said.store(0xFFFFFFFF);
    mhxx_effects_said.store(-1), mhxx_grass_said.store(-1);
    mhxx_gfx_trace_at.store(0.0);
    u32 set = 0;
    std::string missing;
    for (u32 i = 0; i < MHXX_GFX_COUNT; ++i) {
        mhxx_gfx_drawn[i].store(0), mhxx_gfx_skipped[i].store(0);
        for (std::atomic<u32>& slot : mhxx_gfx_vtables[i]) slot.store(0);
        u32 addr = 0;
        for (u32 k = 0; info.hook_names && k < info.hook_count; ++k) {
            if (info.hook_names[k] && std::string_view(info.hook_names[k]) == MHXX_GFX_DRAWS[i].name) {
                addr = info.hook_addrs[k];
            }
        }
        mhxx_gfx_hooked[i] = addr != 0 && info.set_hook(addr, MHXX_GFX_HOOKS[i]);
        if (mhxx_gfx_hooked[i]) {
            ++set;
        } else {
            missing += (missing.empty() ? "" : ", ") + std::string(MHXX_GFX_DRAWS[i].name);
        }
    }
    log.push_back(set == MHXX_GFX_COUNT
                      ? fmt::format("MHXX picture: the screen filters', effects' and grass's {} draws hooked", set)
                      : fmt::format("MHXX picture: {} of {} draws hooked (not in this library: {}; rebuild it): the screen "
                                    "filters, Effects and Grass options do nothing for those", set, MHXX_GFX_COUNT, missing));
    if (options.filters_off) {
        std::string names;
        for (const auto& [name, bit] : FILTER_OPTIONS) {
            if (options.filters_off & bit) names += (names.empty() ? "" : ", ") + std::string(name);
        }
        log.push_back("screen filters off: " + names);
    }
    if (!options.effects) log.push_back("the game's particle effects off");
    if (!options.grass) log.push_back("the maps' grass off");
    return log;
}
