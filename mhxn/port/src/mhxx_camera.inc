// MHXX and Generations: the hunt's camera (docs/research/mhxx-camera.md). Included by hooks.cpp; run once a frame from
// sMain::updateFrameTiming (MhxxFrameTiming), at the frame's start, before the camera's update of that frame reads what
// is written here (as mhxx_bows.inc):
//  - the app's turn (Hooks::AddCameraTurn: a drag on the touch screen, the PC's mouse, a controller's right stick, the
//    camera keys, the gyro's aim) goes to the quest camera's own angles, while the game would turn it by its own camera
//    input (Hooks::CameraTurnActive is then true, and the app sends its turns as degrees instead of the C-stick);
//  - the lock-on (Hooks::SetLockOn: the app's Lock-on button, a controller's right stick click): the camera eased toward
//    one large monster every frame, the Target Cam's own when it has one, as MH4U's LockOnStep;
//  - a bowgun's aim and a bow's aiming mode (the special camera, which no input turns: it follows the hunter): the app's
//    turn goes to the hunter's facing and aim height instead (AimTurn, as MH3U's AimStep);
//  - Hooks::TargetCamMonster and the bows' lock-on monster (mhxx_bows.inc) from the same choice.
// Anywhere else (a cutscene, a carve, a mount) the app's turn is dropped. No hook point of its own: the camera's update
// leaves in its +0x98 which of its steps ran (the normal one, or the special camera's), and the turn by input runs in them
// under a gate this code asks the game too.
// Nothing here runs with MH4U's or MH3U's library, nor with a version this table doesn't know.
//
// uQuestCamera (XX v1.4; its update is slot 10, 0x0035b968; XX v1.0 the same code; Generations its own offsets):
//   +0x76c   the unit it follows (the hunter)
//   +0x98    u32, cleared at the update's start: bit 0 the normal step ran (0x00357638), bit 1 the special camera's
//            (+0x968 1: a bowgun's aim among others; its mode +0x96c, 0 and 1 0x0035585c, which may turn by input)
//   +0x8d0 / +0x8d4  pitch / yaw it heads for (u16 angles in u32s, 0x10000 a turn, the pitch within +-0x3f00): the turn
//            by input, uQuestCamera::turnByInput 0x00355240 (camera, invert flags), adds the camera buttons' turn there
//            (the hunter's commands 1 and 2 up and down, 3 and 4 the sides: the D-pad, the Circle Pad Pro)
//   +0x8c8 / +0x8cc  the normal step's eased angles, toward those (0x00a69394, rate 3), copied to +0x8c0 / +0x8c4
//   +0x8c0 / +0x8c4  the angles the eye is placed by (the special step eases these toward +0x8d0 / +0x8d4 itself)
//   +0x941   u8 the Target Cam's monster: 0 off, 1 the first large monster, 2 the second (3 both, in its other mode)
// The normal step turns by input unless the hunter says no (0x00a6f488: two actions of its own); the special step
// unless its gate says no (0x00a73e28: the hunter's virtuals by the mode). The yaw is the way from the camera's target
// to its eye (L puts it at the hunter's facing + 0x8000), as MH4U's.

namespace xxcam {

struct Table {
    const char* name;
    u32 scamera;           // sFestaCamera*: +0x1c the main view's camera (in a quest the uQuestCamera)
    u32 vt_quest_camera;   // uQuestCamera's vtable
    u32 fn_special_gate;   // (camera): 1 the special step's turn by input runs (0: Generations' own, inline: GenGate)
    u32 fn_hunter_holds;   // (hunter): 1 the normal step's turn by input doesn't run
    u32 fn_large;          // (camera, n): the n-th large monster of sEnemy's slots, the Target Cam's count, or 0
    u32 fn_down;           // (monster): 1 dead or captured (the Target Cam's own test)
    u32 c_steps;           // u32: the steps the update ran (bit 0 the normal one, bit 1 the special one)
    u32 c_hunter;          // the unit it follows
    u32 c_now;             // u32 pitch, u32 yaw: the angles it is placed by
    u32 c_mid;             // u32 pitch, u32 yaw: the normal step's eased angles
    u32 c_to;              // u32 pitch, u32 yaw: the angles it heads for
    u32 c_target;          // u8: the Target Cam's monster, 0 off
    u32 c_special;         // u8: 1 the special camera (the aim's, the scope's)
    u32 c_mode;            // u32: the special camera's mode
};

constexpr Table XX14 = {"XX v1.4", 0x00d3a040, 0x00cc8db0, 0x00a73e28, 0x00a6f488, 0x00a73d74, 0x008bc24c,
                        0x98, 0x76c, 0x8c0, 0x8c8, 0x8d0, 0x941, 0x968, 0x96c};
constexpr Table XX10 = {"XX v1.0", 0x00d2c170, 0x00cbb978, 0x00a67328, 0x00a62988, 0x00a67274, 0x008af8d8,
                        0x98, 0x76c, 0x8c0, 0x8c8, 0x8d0, 0x941, 0x968, 0x96c};
// Generations: its own code and offsets (its update 0x0036556c, the normal step 0x00361a0c, the special one 0x0035fc40,
// turnByInput 0x0035f5ec with the yaw at +0x77c and the pitch at +0x778)
constexpr Table GEN = {"Generations", 0x00da2360, 0x00d432d8, 0, 0x00a905f4, 0x00a93614, 0x008bd0fc,
                       0x98, 0x614, 0x768, 0x770, 0x778, 0x7e1, 0x808, 0x80c};

constexpr u32 SCAMERA_MAIN = 0x1c;
constexpr u32 CAMERA_EYE = 0x40, CAMERA_LOOK_AT = 0x60;  // float[3] each (uCamera)
constexpr u32 CHAR_PLACE = 0x40;                         // float[3]: a character's place
constexpr u32 STEP_NORMAL = 1, STEP_SPECIAL = 2;
constexpr int CAM_PITCH_LIMIT = 0x3f00;                  // (turnByInput's own)

const Table* tab = nullptr;
std::atomic<int> trace{0};          // xx_cam_trace = N: a line every N frames in a quest (research), 0 none
std::atomic<int> yaw_sign{-1}, pitch_sign{1};  // xx_cam_sign = "yaw,pitch": the app's turn to the angles' way
std::atomic<int> cpp_test{-1};      // xx_cpp = 0 / 1: (research) sGameControl's Circle Pad Pro option written
std::atomic<int> up_sign{1};        // xx_cam_up = -1: (tests) the pitch's way, + looking up as MH4U's
bool takes = false;                 // the game turns the camera by input now (the last frame's steps, the gates now)
u32 left_yaw = ~0u, left_pitch = ~0u;  // the angles it heads for as this code left them (a turn of the game's since)
u32 camera_was = 0;
u32 followed = 0;                   // the monster the lock-on follows (0 none)
double step_time = 0;               // the game's seconds at the last step
u32 trace_frame = 0;
bool lock_was_on = false;

u32 QuestCamera(RCtx* ctx) {
    const u32 holder = rd32(ctx, tab->scamera);
    const u32 camera = xxbows::XxHeap(holder) ? rd32(ctx, holder + SCAMERA_MAIN) : 0;
    return xxbows::XxHeap(camera) && rd32(ctx, camera) == tab->vt_quest_camera ? camera : 0;
}

int Angle(RCtx* ctx, u32 camera, u32 field, int axis) {  // axis 0 the pitch (signed), 1 the yaw
    const u32 v = rd32(ctx, camera + field + 4 * axis) & 0xffff;
    return axis == 0 ? static_cast<s16>(static_cast<u16>(v)) : static_cast<int>(v);
}

/// The yaw and the pitch added to the camera's angles: where it heads for, the normal step's eased ones and the ones it
/// is placed by, so the turn shows in this frame instead of being eased in (MH4U's input and rig).
void Turn(RCtx* ctx, u32 camera, int yaw, int pitch) {
    for (const u32 field : {tab->c_to, tab->c_mid, tab->c_now}) {
        if (yaw != 0) wr32(ctx, camera + field + 4, static_cast<u16>(rd32(ctx, camera + field + 4) + yaw));
        if (pitch != 0) {
            const int now = static_cast<s16>(static_cast<u16>(rd32(ctx, camera + field)));
            wr32(ctx, camera + field, static_cast<u16>(std::clamp(now + pitch, -CAM_PITCH_LIMIT, CAM_PITCH_LIMIT)));
        }
    }
}

/// Generations' special step's gate (0x0035fe00, in the step itself): its mode 0 turns while the hunter's virtual +0x42c
/// says so or its +0x1ff0 flags have 0x10c0; its mode 1 unless the virtual +0x428 (with the camera's +0x814) says no.
constexpr u32 GEN_MODE_ARG = 0x814, GEN_V_MODE0 = 0x42c, GEN_V_MODE1 = 0x428, GEN_FLAGS = 0x1ff0, GEN_FLAGS_TURN = 0x10c0;
bool GenGate(RCtx* ctx, u32 camera, u32 hunter) {
    if (!xxbows::XxHeap(hunter)) return false;
    const u32 vtable = rd32(ctx, hunter);
    const auto code = [](u32 fn) { return (fn >= 0x00100000 && fn < 0x00c20000) || (fn >= 0x20000000 && fn < 0x30000000); };
    const u32 mode0 = rd32(ctx, vtable + GEN_V_MODE0), mode1 = rd32(ctx, vtable + GEN_V_MODE1);
    if (!code(mode0) || !code(mode1)) return false;  // (not a hunter's vtable: no call)
    switch (rd32(ctx, camera + tab->c_mode)) {
    case 0:
        return CallGame(ctx, mode0, {hunter}) != 0 || ((rd32(ctx, hunter + GEN_FLAGS) & GEN_FLAGS_TURN) != 0);
    case 1:
        return CallGame(ctx, mode1, {hunter, rd8(ctx, camera + GEN_MODE_ARG)}) == 0;
    default:
        return false;
    }
}

/// The app's turn not taken (no camera of the game's turns by input now): dropped, so that none of it comes later.
void DropTurn() {
    camera_turn_yaw.exchange(0.0), camera_turn_pitch.exchange(0.0);
    camera_rest_yaw = camera_rest_pitch = 0.0f;
}

/// A bowgun's aim (R held) and a bow's aiming mode: the quest camera's special step (+0x968 1) follows the hunter (its
/// yaw the hunter's facing + 0x8000; the pitch, in its mode 1, the aim's height) and its gate lets no input turn it (seen
/// in the runner: the light bowgun aimed, the gate closed). So, as MH3U's AimStep, the app's turn (a drag, the right
/// stick, the mouse, the gyro's aim) turns the hunter's facing and raises or lowers its aim's height (-100 down to 100
/// up, the MHGU port's scale: 30 degrees down, 45 up), the fields the bows' lock-on writes (mhxx_bows.inc). The turn is
/// marked as taken (CameraTurnActive), so the app goes on sending it as degrees. A turn by hand pauses the lock-on's aim.
constexpr float AIM_UP_DEGREES = 45.0f, AIM_DOWN_DEGREES = 30.0f;
float aim_rest_yaw = 0.0f;
bool AimTurn(RCtx* ctx, u32 camera, const Hooks::GameState& state) {
    if (rd8(ctx, camera + tab->c_special) != 1 || state.menu == 1) return false;
    int ranged = 0;
    const u32 hunter = xxbows::Hunter(ctx, &ranged);
    if (!hunter || hunter != rd32(ctx, camera + tab->c_hunter) || !xxbows::WeaponOut(ctx, hunter)) return false;
    camera_hook_ran_at.store(SteadyNs(), std::memory_order_relaxed);
    const double yaw_degrees = camera_turn_yaw.exchange(0.0), pitch_degrees = camera_turn_pitch.exchange(0.0);
    if (yaw_degrees == 0 && pitch_degrees == 0) return true;
    lock_hand_at = SteadyNs();
    const float yaw_units = static_cast<float>(yaw_degrees) * UNITS_PER_DEGREE * yaw_sign.load() + aim_rest_yaw;
    const int yaw = static_cast<int>(yaw_units);
    aim_rest_yaw = yaw_units - static_cast<float>(yaw);
    const u16 before = static_cast<u16>(rd32(ctx, hunter + xxbows::tab->h_facing));
    if (yaw != 0) xxbows::SetFacing(ctx, hunter, static_cast<u16>(before + yaw));
    float height = 0;
    if (xxbows::tab->h_aim && pitch_degrees != 0) {
        const float now = ReadF32(ctx, hunter + xxbows::tab->h_aim);
        const float step = static_cast<float>(pitch_degrees) * pitch_sign.load();
        height = std::clamp(now + step * 100.0f / (now + step >= 0 ? AIM_UP_DEGREES : AIM_DOWN_DEGREES), -100.0f, 100.0f);
        if (std::isfinite(now)) {
            WriteF32(ctx, hunter + xxbows::tab->h_aim, height);
            WriteF32(ctx, hunter + xxbows::tab->h_aim + 4, height);
        }
    }
    static s64 said = 0;
    if (trace.load(std::memory_order_relaxed) || SteadyNs() - said > 2'000'000'000) {
        said = SteadyNs();
        LogInfo("camera: the aim turned by {:.1f}, {:.1f} degrees: facing {:04x} -> {:04x}, height {:.1f}", yaw_degrees,
                pitch_degrees, before, rd32(ctx, hunter + xxbows::tab->h_facing) & 0xffff, height);
    }
    return true;
}

bool Down(RCtx* ctx, u32 monster) {
    return CallGame(ctx, tab->fn_down, {monster}) != 0;
}

/// The monster to follow, or 0: the Target Cam's when it has one (that one alone, at any distance in the hunter's area,
/// as MH4U's: the game's Target Cam offers it from farther than the range, ~6300 away in the Hub's 10306, and the follow
/// waited for it to come within the range; in another area, the follow waits for it), else the one followed already
/// while it is alive, in the hunter's area and within the range, else the nearest large one there (another one only
/// once it is clearly nearer, as MH4U's: no back and forth).
u32 LockTarget(RCtx* ctx, u32 camera, u32 hunter, float hx, float hz) {
    const u8 area = rd8(ctx, hunter + xxbows::tab->c_area);
    const auto here = [&](u32 m, float* d2, bool ranged = true) {
        float place[3];
        if (!xxbows::XxHeap(m) || rd8(ctx, m + xxbows::tab->c_area) != area || Down(ctx, m) ||
            !xxbows::MonsterPlace(ctx, m, place)) {
            return false;
        }
        const float dx = place[0] - hx, dz = place[2] - hz;
        *d2 = dx * dx + dz * dz;
        return std::isfinite(*d2) && (!ranged || *d2 < LOCK_RANGE * LOCK_RANGE);
    };
    const u32 chosen = rd8(ctx, camera + tab->c_target);
    float d2 = 0;
    if (chosen == 1 || chosen == 2) {
        const u32 m = CallGame(ctx, tab->fn_large, {camera, chosen - 1});
        return here(m, &d2, false) ? m : 0;
    }
    const u32 enemies = rd32(ctx, xxbows::tab->senemy);
    if (!xxbows::XxHeap(enemies)) return 0;
    const bool any = xxbows::any_monster.load(std::memory_order_relaxed) != 0;
    u32 best = 0;
    float best_d = LOCK_RANGE * LOCK_RANGE, current_d = -1;
    for (u32 i = 0; i < xxbows::ENEMY_SLOT_COUNT; ++i) {
        const u32 m = rd32(ctx, enemies + xxbows::ENEMY_SLOTS + 4 * i);
        if (!xxbows::XxHeap(m) || (!any && rd8(ctx, m + xxbows::tab->em_small) != 0) || !here(m, &d2)) continue;
        if (m == followed) current_d = d2;
        if (d2 < best_d) best_d = d2, best = m;
    }
    if (current_d >= 0 && best != followed && best_d >= current_d * 0.49f) return followed;
    return best;
}

/// One step of the lock-on: the angles it heads for (and the eased ones) a part of the way toward the monster.
void LockStep(RCtx* ctx, u32 camera, float dt) {
    const u32 hunter = rd32(ctx, camera + tab->c_hunter);
    if (!xxbows::XxHeap(hunter)) return;
    const float hx = ReadF32(ctx, hunter + CHAR_PLACE), hy = ReadF32(ctx, hunter + CHAR_PLACE + 4),
                hz = ReadF32(ctx, hunter + CHAR_PLACE + 8);
    if (!std::isfinite(hx + hy + hz)) return;
    const u32 monster = LockTarget(ctx, camera, hunter, hx, hz);
    if (monster != followed) {
        LogInfo("lock-on: {}", monster ? fmt::format("monster {:08X}{}", monster,
                                                     rd8(ctx, camera + tab->c_target) ? " (the Target Cam's)" : "")
                                       : std::string("no monster to follow (still on: it waits for one)"));
        followed = monster;
    }
    if (!monster || dt <= 0) return;
    float place[3];
    if (!xxbows::MonsterPlace(ctx, monster, place)) return;
    const float mx = place[0], my = place[1], mz = place[2];
    const float dx = hx - mx, dz = hz - mz, distance = std::sqrt(dx * dx + dz * dz);
    if (!std::isfinite(distance) || !std::isfinite(my)) return;
    const float near = std::clamp((distance - LOCK_NEAR0) / (LOCK_NEAR1 - LOCK_NEAR0), 0.0f, 1.0f);
    const float k = (1.0f - std::exp(-dt / LOCK_TAU)) * near;
    const int yaw_now = Angle(ctx, camera, tab->c_to, 1);
    const int yaw = static_cast<int>(std::lround(static_cast<s16>(static_cast<u16>(AngleUnits(dx, dz) - yaw_now)) * k));
    const int pitch_now = Angle(ctx, camera, tab->c_to, 0);
    int pitch_to = std::clamp(static_cast<int>(static_cast<s16>(static_cast<u16>(
                                  AngleUnits(-(hy + LOCK_EYE - (my + LOCK_AIM)), distance)))),
                              -CAM_PITCH_LIMIT, CAM_PITCH_LIMIT);
    if (pitch_to > 0) {  // (up: toward the soft limit, never past it)
        pitch_to = static_cast<int>(std::lround(LOCK_UP_SOFT * std::tanh(static_cast<float>(pitch_to) / LOCK_UP_SOFT)));
    }
    const int pitch = static_cast<int>(std::lround((pitch_to - pitch_now * up_sign.load()) * k)) * up_sign.load();
    lock_followed_at.store(SteadyNs(), std::memory_order_relaxed);
    Turn(ctx, camera, yaw, pitch);
}

void Trace(RCtx* ctx, u32 camera, bool normal_gate, bool special_gate) {
    const int every = trace.load(std::memory_order_relaxed);
    if (every <= 0 || ++trace_frame % static_cast<u32>(every) != 0) return;
    const u32 hunter = rd32(ctx, camera + tab->c_hunter);
    const float ex = ReadF32(ctx, camera + CAMERA_EYE), ey = ReadF32(ctx, camera + CAMERA_EYE + 4),
                ez = ReadF32(ctx, camera + CAMERA_EYE + 8);
    const float tx = ReadF32(ctx, camera + CAMERA_LOOK_AT), ty = ReadF32(ctx, camera + CAMERA_LOOK_AT + 4),
                tz = ReadF32(ctx, camera + CAMERA_LOOK_AT + 8);
    const float flat = std::sqrt((ex - tx) * (ex - tx) + (ez - tz) * (ez - tz));
    const u32 pad = xxbows::PadHeld(ctx);
    const u32 control = rd32(ctx, xxbows::tab->sgame_control);
    std::string options;  // (sGameControl's options from +0x5c: the camera's, the Circle Pad Pro's at +0x6a / +0x6b)
    for (u32 i = 0x5c; xxbows::XxHeap(control) && i < 0x6c; ++i) options += fmt::format("{:02x}", rd8(ctx, control + i));
    LogInfo("camera: f{} steps {:x} special {} mode {} 99c {} 400 {} target {} | to {:04x} {:04x} mid {:04x} {:04x} now "
            "{:04x} {:04x} | eye-target yaw {:04x} pitch {:04x} | gates {}{} | hunter {:08X} act {:04x} {:x}:{} facing {:04x} "
            "aim {:.1f} | pad {:06x} options {} | lock {} followed {:08X}",
            frames, rd32(ctx, camera + tab->c_steps), rd8(ctx, camera + tab->c_special), rd32(ctx, camera + tab->c_mode),
            rd8(ctx, camera + 0x99c), rd8(ctx, camera + 0x400), rd8(ctx, camera + tab->c_target),
            rd32(ctx, camera + tab->c_to) & 0xffff, rd32(ctx, camera + tab->c_to + 4) & 0xffff,
            rd32(ctx, camera + tab->c_mid) & 0xffff, rd32(ctx, camera + tab->c_mid + 4) & 0xffff,
            rd32(ctx, camera + tab->c_now) & 0xffff, rd32(ctx, camera + tab->c_now + 4) & 0xffff,
            AngleUnits(ex - tx, ez - tz) & 0xffff, AngleUnits(ey - ty, flat) & 0xffff, normal_gate ? "N" : "-",
            special_gate ? "S" : "-", hunter, xxbows::XxHeap(hunter) ? rd16(ctx, hunter + xxbows::tab->h_action) : 0,
            xxbows::XxHeap(hunter) ? rd16(ctx, hunter + xxbows::tab->h_act_set) : 0,
            xxbows::XxHeap(hunter) ? rd16(ctx, hunter + xxbows::tab->h_act_no) : 0,
            xxbows::XxHeap(hunter) ? rd32(ctx, hunter + xxbows::tab->h_facing) & 0xffff : 0,
            xxbows::XxHeap(hunter) && xxbows::tab->h_aim ? ReadF32(ctx, hunter + xxbows::tab->h_aim) : 0.0f, pad, options,
            lock_on.load(std::memory_order_relaxed) ? "on" : "off", followed);
    if (!lock_on.load(std::memory_order_relaxed) || !xxbows::XxHeap(hunter)) return;
    // (with the lock-on on: sEnemy's slots, each one's size, area, down and distance, as LockTarget sees them)
    const u32 enemies = rd32(ctx, xxbows::tab->senemy);
    std::string slots;
    for (u32 i = 0; xxbows::XxHeap(enemies) && i < xxbows::ENEMY_SLOT_COUNT; ++i) {
        const u32 m = rd32(ctx, enemies + xxbows::ENEMY_SLOTS + 4 * i);
        float place[3];
        if (!xxbows::XxHeap(m) || !xxbows::MonsterPlace(ctx, m, place)) continue;
        const float dx = place[0] - ReadF32(ctx, hunter + CHAR_PLACE);
        const float dz = place[2] - ReadF32(ctx, hunter + CHAR_PLACE + 8);
        slots += fmt::format(" [{} {:08X} vt {:08X} small {} area {} down {} {:.0f} b {:04x} at {:.0f},{:.0f},{:.0f}]", i, m,
                             rd32(ctx, m), rd8(ctx, m + xxbows::tab->em_small), rd8(ctx, m + xxbows::tab->c_area),
                             Down(ctx, m) ? 1 : 0, std::sqrt(dx * dx + dz * dz), AngleUnits(dx, dz) & 0xffff, place[0], place[1],
                             place[2]);
    }
    LogInfo("camera: hunter area {} at {:.0f},{:.0f},{:.0f} (sGameControl {}), ready {} {} there {}; monsters{}",
            rd8(ctx, hunter + xxbows::tab->c_area), ReadF32(ctx, hunter + CHAR_PLACE), ReadF32(ctx, hunter + CHAR_PLACE + 4),
            ReadF32(ctx, hunter + CHAR_PLACE + 8),
            xxbows::XxHeap(control) ? rd8(ctx, control + 0x41) : -1, rd8(ctx, camera + tab->c_target + 0x1f),
            rd8(ctx, camera + tab->c_target + 0x20), rd8(ctx, camera + tab->c_target + 0x22), slots);
}

void Frame(RCtx* ctx) {
    if (!tab || !xxbows::tab) return;
    const Hooks::GameState state = Xx::State();
    if ((state.place == GameState::PLACE_TOWN || state.place == GameState::PLACE_OTHER) && LockOn()) {
        SetLockOn(false);  // (out of a quest, to a town or the title: no lock-on left on for the next hunt, as MH4U's)
        LogInfo("lock-on: off (the quest is over)");
    }
    if (const int c = cpp_test.exchange(-1); c >= 0) {
        const u32 control = rd32(ctx, xxbows::tab->sgame_control);
        const u32 option = tab == &GEN ? 0x66 : 0x6a;  // (mhxx-buttons.md: the Circle Pad Pro, ZL and ZR on)
        if (xxbows::XxHeap(control)) wr8(ctx, control + option, static_cast<u8>(c)), LogInfo("camera: the Circle Pad Pro option {}", c);
    }
    const bool locked = lock_on.load(std::memory_order_relaxed);
    if (locked != lock_was_on) {
        lock_was_on = locked;
        if (!locked) followed = 0;  // (on again, it takes the Target Cam's or the nearest anew)
    }
    const u32 camera = state.place == GameState::PLACE_QUEST ? QuestCamera(ctx) : 0;
    const double time = EmulatedSeconds();
    const float dt = std::clamp(static_cast<float>(time - step_time), 0.0f, 0.1f);
    step_time = time;
    if (!camera) {
        takes = false, camera_was = 0, left_yaw = left_pitch = ~0u;
        target_cam_now.store(-1, std::memory_order_relaxed);
        return;
    }
    target_cam_now.store(rd8(ctx, camera + tab->c_target), std::memory_order_relaxed);
    const u32 hunter = rd32(ctx, camera + tab->c_hunter);
    const u32 steps = rd32(ctx, camera + tab->c_steps);
    const bool normal_gate = (steps & STEP_NORMAL) && xxbows::XxHeap(hunter) &&
                             CallGame(ctx, tab->fn_hunter_holds, {hunter}) == 0;
    const bool special_gate = (steps & STEP_SPECIAL) && (tab->fn_special_gate ? CallGame(ctx, tab->fn_special_gate, {camera}) != 0
                                                                              : GenGate(ctx, camera, hunter));
    Trace(ctx, camera, normal_gate, special_gate);
    const bool was = takes && camera == camera_was;
    takes = normal_gate || special_gate;
    camera_was = camera;
    if (!takes) {
        left_yaw = left_pitch = ~0u;
        // the special camera of a bowgun's aim (R held) or a bow's aiming mode, which turns by no input: the app's turn to
        // the hunter's aim instead; elsewhere (a cutscene, a carve, a menu's camera) the turn is dropped, not kept for later
        if (!AimTurn(ctx, camera, state)) DropTurn();
        return;
    }
    camera_hook_ran_at.store(SteadyNs(), std::memory_order_relaxed);  // (CameraTurnActive: the app's turns as degrees)
    // a turn the game made since this code's last step: its own camera input (the D-pad, the Circle Pad Pro), L, the
    // Target Cam's turn; the lock-on waits a moment after it, as after one by hand (two pulling each its way shake it)
    const u32 yaw_in = rd32(ctx, camera + tab->c_to + 4) & 0xffff, pitch_in = rd32(ctx, camera + tab->c_to) & 0xffff;
    const bool game_turned = was && (yaw_in != left_yaw || ((steps & STEP_NORMAL) && pitch_in != left_pitch));
    // the app's turn since the last step (a menu of the game's open: dropped)
    const float yaw_units = static_cast<float>(camera_turn_yaw.exchange(0.0)) * UNITS_PER_DEGREE * yaw_sign.load() +
                            camera_rest_yaw;
    const float pitch_units = static_cast<float>(camera_turn_pitch.exchange(0.0)) * UNITS_PER_DEGREE *
                                  pitch_sign.load() + camera_rest_pitch;
    int yaw = static_cast<int>(yaw_units), pitch = static_cast<int>(pitch_units);
    camera_rest_yaw = yaw_units - static_cast<float>(yaw);
    camera_rest_pitch = pitch_units - static_cast<float>(pitch);
    if (state.menu == 1) yaw = pitch = 0, camera_rest_yaw = camera_rest_pitch = 0.0f;
    Turn(ctx, camera, yaw, pitch);
    const s64 now = SteadyNs();
    if (game_turned || yaw != 0 || pitch != 0) lock_hand_at = now;
    if (locked && state.menu != 1 && now - lock_hand_at >= LOCK_AFTER_TURN) LockStep(ctx, camera, dt);
    if (locked && followed) xxbows::lock_monster = followed;  // (a bow's and a bowgun's shots and aim to the same one)
    left_yaw = rd32(ctx, camera + tab->c_to + 4) & 0xffff;
    left_pitch = rd32(ctx, camera + tab->c_to) & 0xffff;
}

void Install(Xx::Version version, std::vector<std::string>& log) {
    tab = version == Xx::Version::Xx14 ? &XX14 : version == Xx::Version::Xx10 ? &XX10 :
          version == Xx::Version::Gen ? &GEN : nullptr;
    takes = false, camera_was = 0, left_yaw = left_pitch = ~0u, followed = 0, step_time = 0, lock_was_on = false;
    if (tab) log.push_back(fmt::format("MHXX: the hunt's camera ({}): the app's turn, the lock-on", tab->name));
}

}  // namespace xxcam

void MhxxCameraInstall(const RCodeInfo& info, std::vector<std::string>& log) {
    xxcam::Install(Xx::Which(info), log);
}

void MhxxCameraFrame(RCtx* ctx) {
    xxcam::Frame(ctx);
}

/// SetOption's keys of these: xx_cam_trace (a line every N frames in a quest), xx_cam_sign ("yaw,pitch": -1 or 1 each).
bool MhxxCameraOption(const std::string& key, const std::string& value) {
    if (key == "xx_cam_trace") {
        xxcam::trace = std::atoi(value.c_str());
        return true;
    }
    if (key == "xx_cpp") {
        xxcam::cpp_test = std::atoi(value.c_str());
        return true;
    }
    if (key == "xx_cam_up") {
        xxcam::up_sign = std::atoi(value.c_str()) < 0 ? -1 : 1;
        return true;
    }
    if (key == "xx_cam_sign") {
        char* rest = nullptr;
        const long y = std::strtol(value.c_str(), &rest, 10);
        xxcam::yaw_sign = y < 0 ? -1 : 1;
        if (rest && *rest == ',') xxcam::pitch_sign = std::strtol(rest + 1, nullptr, 10) < 0 ? -1 : 1;
        return true;
    }
    return false;
}
