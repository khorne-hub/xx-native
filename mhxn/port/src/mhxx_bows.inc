// MHXX and Generations: bows and bowguns (docs/research/mhxx-bows.md). Included by hooks.cpp; run once a frame from
// sMain::updateFrameTiming (MhxxFrameTiming), at the frame's start, so the hunter's update of that frame takes what is
// written here (as MH3U's bow aim from its own updateFrameTiming):
//  - the ammo or the coating, stepped the game's own way without L (Hooks::StepAmmo: the app's ammo arrows and its swipe
//    on the item bar): the step the hunter's own handler takes for L held with X or B;
//  - a bow's shot to the monster (bow_aim, on unless off: MH4U's BowAimStep, MH3U's Mh3uBowStep);
//  - with the lock-on on, a bowgun's shot and a bow's or a bowgun's aim to the monster (MH4U's LockShotStep, the MHGU
//    port's mousecam_lock_shot);
//  - (research) xx_bow_trace = 1 (the runner's --set, MH4N_SET_LIVE): a line at each change of the hunter's action,
//    buttons, aim or ammo, with the monsters' places.
// Nothing here runs with MH4U's or MH3U's library, nor with a version this table doesn't know.

namespace xxbows {

// A version's addresses. The hunter's fields are XX v1.4's offsets (XX v1.0 has the same code); Generations' differ.
struct Table {
    const char* name;
    u32 splayer;            // sPlayer*: +0x14 the players' units, by player number
    u32 sgame_control;      // sGameControl*: +0x28 this console's player number, Bow Controls (bow_controls)
    u32 senemy;             // sEnemy*: +0x14 its large monsters, ENEMY_SLOT_COUNT of them
    u32 scamera;            // sFestaCamera*: +0x1c the camera of the main view (in a quest the uQuestCamera)
    u32 spad;               // sFestaPad*: the game's pad (PAD_HELD)
    u32 vt_quest_camera;    // uQuestCamera's vtable
    u32 vt_bow, vt_heavy, vt_light;  // uPlayerQuest10, 04, 06: the hunter with a bow, a heavy and a light bowgun
    u32 fn_shell_next;      // (hunter, index, mode, list): the next selectable shell's index (mode 0 the next, 1 the one
                            // before, 2 and 3 this one or else the next / the one before; list 0 as with L held: 1, the
                            // handler's other way (commands 0x100000), also wants a bowgun's ammo flag 4), 0xff none
    u32 fn_shell_apply;     // (hunter): the shell at its index made the loaded one (its type, its clip, the HUD's)
    u32 bow_controls;       // u8 of sGameControl: the option Bow Controls (1: R draws, X the aiming mode)
    u32 fn_ui_sound;        // (kind, sound): the interface's sounds; (0, 7) the cursor's, as the shell list's own turn
    // the hunter's fields
    u32 h_facing;           // u32 (a u16 angle, 0x10000 a turn, toward (sin, cos)): the way it faces; written, it turns
    u32 h_facing_copy;      // u32: the character's own copy (the game copies one to the other)
    u32 h_act_set;          // u16: the action's set (1, 2 the common ones; 0x10 the weapon's own moves)
    u32 h_act_no;           // u16: the action in its set
    u32 h_flags;            // u32: bit 8 the weapon out
    u32 h_commands;         // u32: the hunter's commands held (0x100000: L, the shell list)
    u32 h_shell;            // u8: the selected shell's index in sItemPouch's list (0xff none)
    u32 h_shell_type;       // u32: the loaded shell's type
    u32 h_shell_turn;       // u32: bit 3 the list turned to the next, bit 4 to the one before (the HUD's turn)
    u32 h_shell_choosing;   // u8: 1 while the hunter's handler goes through the list (L held)
    u32 h_shell_virtual;    // the hunter's virtual (a byte offset in its vtable), (hunter, 0): nonzero, no step now
    u32 c_area;             // u8 of a character (the hunter, a monster): the area of the map it is in
    u32 h_action;           // u16: the hunter's action, in MH4U's numbers (0x565 a bow's aiming mode...)
    u32 h_aim;              // float: the aim's height, -100 down to 100 up, and a copy after it (0: not known)
    u32 em_small;           // u8 of a monster: 0 a large one (the Target Cam's), 1 a small one
    u32 em_state;           // u8 of a monster: its state, 0xb dead, 0xe captured
    u32 em_info;            // a monster's status block*: its place at +0x40 (x, y, z), the one the game's own virtual for
                            // a monster's place reads (XX +0x468 of a monster's vtable, Generations +0x3bc) and the Target
                            // Cam turns to; the unit's own +0x40 is not a large monster's place (in the runner the
                            // Tetsucabra's read a point in the camp while it stood in area 3)
};

constexpr Table XX14 = {
    "XX v1.4",   0x00d3bca8, 0x00d3e400, 0x00d3a8e0, 0x00d3a040, 0x00d3e2ac, 0x00cc8db0,
    0x00cd30d8,  0x00cd055c, 0x00cd0e0c, 0x00a73700, 0x00301568, 0x64, 0x00182538,
    0x1120, 0xc9c, 0x217e, 0x2182, 0x23a8, 0x23cc, 0x27d0, 0x27c8, 0x21b4, 0x2e9a, 0x5c4, 0xcf4,
    0x24c, 0x1138, 0xa307, 0x6bf0, 0x10a8,
};
constexpr Table XX10 = {
    "XX v1.0",   0x00d2e0f8, 0x00d30ab8, 0x00d2caa0, 0x00d2c170, 0x00d30934, 0x00cbb978,
    0x00cc5ca0,  0x00cc3124, 0x00cc39d4, 0x00a66c00, 0x003014e0, 0x64, 0x001824bc,
    0x1120, 0xc9c, 0x217e, 0x2182, 0x23a8, 0x23cc, 0x27d0, 0x27c8, 0x21b4, 0x2e9a, 0x5c4, 0xcf4,
    0x24c, 0x1138, 0xa307, 0x6bf0, 0x10a8,
};

// Generations: its own code (the same handler, other offsets: mhxx-bows.md); sEnemy's slots not checked in a run yet
constexpr Table GEN = {
    "Generations", 0x00da5588, 0x00da7f80, 0x00da2da8, 0x00da2360, 0x00da7d9c, 0x00d432d8,
    0x00d4ca24,  0x00d4a5d8, 0x00d4ad18, 0x00a92fac, 0x00329f04, 0x60, 0x0018b13c,
    0x1020, 0xc9c, 0x1fe2, 0x1fe6, 0x21ec, 0x2210, 0x25a8, 0x25a0, 0x201c, 0x2c32, 0x52c, 0xcf4,
    0x24c, 0, 0x9e9f, 0x6ac8, 0xfac,
};

constexpr u32 SPLAYER_UNITS = 0x14, GC_PLAYER = 0x28;
constexpr u32 ENEMY_SLOTS = 0x14, ENEMY_SLOT_COUNT = 10;
constexpr u32 SCAMERA_MAIN = 0x1c;
constexpr u32 CAMERA_EYE = 0x40, CAMERA_TARGET = 0x60;  // float[3] each (uCamera)
constexpr u32 CHAR_PLACE = 0x40;                        // float[3]: a character's place (x, y, z)
constexpr u32 PAD_HELD = 0x2a4;                         // u32 of sFestaPad: the buttons held (sPad's bits, below)
constexpr u32 PAD_A = 0x2000, PAD_X = 0x1000, PAD_R = 0x200, PAD_STICK = 0xff0000;
constexpr u32 FLAG_WEAPON_OUT = 0x100;
constexpr u32 COMMAND_SHELL_LIST = 0x100000 | 0x1;  // (L held: bit 0, seen in the runner; 0x100000 the handler's other way)
constexpr u32 SHELL_NONE = 0xff;
constexpr u32 SHELL_TURN_NEXT = 0x8, SHELL_TURN_BEFORE = 0x10;
constexpr u32 UI_SOUND_CURSOR = 7;
constexpr u16 SET_DOWN = 0x100, SET_CARTED = 0x200;     // (the shell handler's own exits: no step in these sets)

const Table* tab = nullptr;
std::atomic<int> trace{0};           // xx_bow_trace
std::atomic<int> ammo_asked{0};      // StepAmmo's steps waiting: > 0 the next ones, < 0 the ones before
std::atomic<s64> ammo_asked_at{0};
constexpr s64 AMMO_KEEP = 600'000'000;  // a step the hunter can't take now (a roll, a reload) waits this long
std::atomic<int> face_test{-1};      // (tests) xx_face_test = <hex angle>: the hunter turned to it a moment
constexpr int FACE_TEST_FRAMES = 20;

/// A pointer into the game's heaps (the application heap at 0x08000000, the linear heap at 0x30000000).
bool XxHeap(u32 p) {
    return (p & 3) == 0 && ((p >= 0x08000000 && p < 0x10000000) || (p >= 0x30000000 && p < 0x38000000));
}

/// The local hunter's unit, its weapon: 1 a bow, 2 a bowgun, 0 another (a quest's hunter of another weapon), or 0
/// (no hunter in a quest: a town's walker, a loading).
u32 Hunter(RCtx* ctx, int* ranged) {
    *ranged = 0;
    const u32 control = rd32(ctx, tab->sgame_control), players = rd32(ctx, tab->splayer);
    if (!XxHeap(control) || !XxHeap(players)) return 0;
    const u32 n = rd32(ctx, control + GC_PLAYER);
    const u32 unit = n < 4 ? rd32(ctx, players + SPLAYER_UNITS + 4 * n) : 0;
    if (!XxHeap(unit)) return 0;
    const u32 vt = rd32(ctx, unit);
    *ranged = vt == tab->vt_bow ? 1 : vt == tab->vt_heavy || vt == tab->vt_light ? 2 : 0;
    return *ranged ? unit : 0;
}

/// A monster's place (em_info's +0x40), false when its status block is not there.
bool MonsterPlace(RCtx* ctx, u32 monster, float place[3]) {
    const u32 info = rd32(ctx, monster + tab->em_info);
    if (!XxHeap(info)) return false;
    for (int i = 0; i < 3; ++i) place[i] = ReadF32(ctx, info + CHAR_PLACE + 4 * i);
    return std::isfinite(place[0] + place[1] + place[2]);
}

bool WeaponOut(RCtx* ctx, u32 hunter) {
    return (rd32(ctx, hunter + tab->h_flags) & FLAG_WEAPON_OUT) != 0;
}

u32 PadHeld(RCtx* ctx) {
    const u32 pad = rd32(ctx, tab->spad);
    return XxHeap(pad) ? rd32(ctx, pad + PAD_HELD) : 0;
}

bool BowControlsR(RCtx* ctx) {
    const u32 control = rd32(ctx, tab->sgame_control);
    return XxHeap(control) && rd8(ctx, control + tab->bow_controls) == 1;
}

/// The way the main camera looks (the facing's units), or -1: the hunt's camera, from its eye to its target.
int CameraLook(RCtx* ctx) {
    const u32 cameras = rd32(ctx, tab->scamera);
    const u32 camera = XxHeap(cameras) ? rd32(ctx, cameras + SCAMERA_MAIN) : 0;
    if (!XxHeap(camera) || rd32(ctx, camera) != tab->vt_quest_camera) return -1;
    const float dx = ReadF32(ctx, camera + CAMERA_TARGET) - ReadF32(ctx, camera + CAMERA_EYE);
    const float dz = ReadF32(ctx, camera + CAMERA_TARGET + 8) - ReadF32(ctx, camera + CAMERA_EYE + 8);
    if (!std::isfinite(dx + dz) || dx * dx + dz * dz < 1.0f) return -1;
    return AngleUnits(dx, dz);
}

void SetFacing(RCtx* ctx, u32 hunter, u16 facing) {
    wr32(ctx, hunter + tab->h_facing, facing);
    wr32(ctx, hunter + tab->h_facing_copy, facing);
}

// ── The ammo by the app (StepAmmo): the hunter's shell handler's own step for L held with X (the next) or B (the one
// before), without L (which the game takes only a while after it is pressed, and which turns the camera):
// fn_shell_next from the selected index with L's list, the index written, fn_shell_apply, and the HUD's turn bit. Taken
// where the handler would take it: a bow or a bowgun in hand, the hunter played, not in the sets the handler leaves
// (down, carted), not where its virtual says no, nor while the player goes through the list with L.
void AmmoStep(RCtx* ctx, u32 hunter) {
    const int asked = ammo_asked.load(std::memory_order_relaxed);
    if (asked == 0) return;
    const bool old = SteadyNs() - ammo_asked_at.load(std::memory_order_relaxed) > AMMO_KEEP;
    const u16 set = hunter ? rd16(ctx, hunter + tab->h_act_set) : 0;
    bool may = hunter != 0 && Xx::State().menu != 1 && set != SET_DOWN && set != SET_CARTED &&
               rd8(ctx, hunter + tab->h_shell_choosing) == 0 &&
               (rd32(ctx, hunter + tab->h_commands) & COMMAND_SHELL_LIST) == 0;
    if (may) {
        const u32 check = rd32(ctx, rd32(ctx, hunter) + tab->h_shell_virtual);
        may = check != 0 && CallGame(ctx, check, {hunter, 0}) == 0;
    }
    if (!may) {
        if (old) ammo_asked = 0;  // (not now: dropped once it has waited a moment)
        return;
    }
    const int dir = asked > 0 ? 1 : -1;
    ammo_asked.fetch_sub(dir, std::memory_order_relaxed);
    const u32 now = rd8(ctx, hunter + tab->h_shell);
    const u32 mode = now == SHELL_NONE ? (dir > 0 ? 2u : 3u) : (dir > 0 ? 0u : 1u);
    const u32 next = CallGame(ctx, tab->fn_shell_next, {hunter, now == SHELL_NONE ? 0u : now, mode, 0}) & 0xff;
    const u32 type_before = rd32(ctx, hunter + tab->h_shell_type);
    if (next != SHELL_NONE && next != now) {
        wr8(ctx, hunter + tab->h_shell, static_cast<u8>(next));
        CallGame(ctx, tab->fn_shell_apply, {hunter});
        wr32(ctx, hunter + tab->h_shell_turn,
             rd32(ctx, hunter + tab->h_shell_turn) | (dir > 0 ? SHELL_TURN_NEXT : SHELL_TURN_BEFORE));
        CallGame(ctx, tab->fn_ui_sound, {0, UI_SOUND_CURSOR});
    }
    if (trace.load(std::memory_order_relaxed) || options.trace_state) {
        LogInfo("bows: ammo {}: index {} -> {}, type {:x} -> {:x}", dir > 0 ? "next" : "before", now, next, type_before,
                rd32(ctx, hunter + tab->h_shell_type));
    }
}

// ── The monsters: sEnemy's ten slots hold the large ones and the small ones alike; the Target Cam's own count
// (uQuestCamera's update, XX v1.4 0x00357b50) takes those whose byte em_small is 0, and its test of a dead one
// (0x008bc24c) is em_state 0xb or 0xe (MH4U's numbers). The area: a character's c_area (the hunter's is
// sGameControl +0x41 too) ──
struct Monster {
    u32 unit = 0;
    float dx = 0, dy = 0, dz = 0, d2 = 0;
    int bearing = 0;  // the facing's units toward it
};

constexpr float RANGE = 6000.0f;
constexpr int VIEW_CONE = 0x2000;  // 45 degrees either way
constexpr u8 EM_DEAD = 0xb, EM_CAPTURED = 0xe;
std::atomic<int> any_monster{0};   // (tests) xx_bow_any = 1: the small ones too
u32 lock_monster = 0;              // the lock-on's monster (the nearest when it came on, kept while it can be)

/// The monster to shoot at from the hunter: the lock-on's (kept while it is alive and in the area), else the nearest
/// large one alive in the hunter's area within `cone` of `look` (-1: any way) and RANGE; none: unit 0.
Monster Target(RCtx* ctx, u32 hunter, int look, int cone, bool locked) {
    Monster best;
    const u32 enemies = rd32(ctx, tab->senemy);
    if (!XxHeap(enemies)) return best;
    const float hx = ReadF32(ctx, hunter + CHAR_PLACE), hy = ReadF32(ctx, hunter + CHAR_PLACE + 4),
                hz = ReadF32(ctx, hunter + CHAR_PLACE + 8);
    if (!std::isfinite(hx + hy + hz)) return best;
    const u8 area = rd8(ctx, hunter + tab->c_area);
    const bool any = any_monster.load(std::memory_order_relaxed) != 0;
    float nearest = RANGE * RANGE;
    Monster kept;
    for (u32 i = 0; i < ENEMY_SLOT_COUNT; ++i) {
        const u32 m = rd32(ctx, enemies + ENEMY_SLOTS + 4 * i);
        if (!XxHeap(m) || rd8(ctx, m + tab->c_area) != area || (!any && rd8(ctx, m + tab->em_small) != 0)) continue;
        const u8 state = rd8(ctx, m + tab->em_state);
        if (state == EM_DEAD || state == EM_CAPTURED) continue;
        Monster c;
        c.unit = m;
        float place[3];
        if (!MonsterPlace(ctx, m, place)) continue;
        c.dx = place[0] - hx, c.dy = place[1] - hy, c.dz = place[2] - hz;
        c.d2 = c.dx * c.dx + c.dz * c.dz;
        if (!std::isfinite(c.d2 + c.dy) || c.d2 < 1.0f || c.d2 >= RANGE * RANGE) continue;
        c.bearing = AngleUnits(c.dx, c.dz);
        if (locked && m == lock_monster) kept = c;
        const int off = std::abs(static_cast<s16>(static_cast<u16>(c.bearing - look)));
        if ((look < 0 || cone < 0 || off <= cone) && c.d2 < nearest) nearest = c.d2, best = c;
    }
    if (locked) {
        if (kept.unit) return kept;
        lock_monster = best.unit;
    }
    return best;
}

/// The aim's height toward the monster (the bow's aiming mode, with the lock-on): its body, not its feet, as the MHGU
/// port's; written to the hunter's aim (h_aim and its copy after it: -100 down to 100 up, the MHGU port's scale of 30
/// degrees down and 45 up; the aiming mode stands at about -16)
constexpr float BODY_HEIGHT = 120.0f, MUZZLE = 110.0f;
void AimHeight(RCtx* ctx, u32 hunter, const Monster& m) {
    if (!tab->h_aim) return;
    const float rise = std::atan2(m.dy + BODY_HEIGHT - MUZZLE, std::sqrt(m.d2));
    const float up = 45.0f * 3.14159265f / 180.0f, down = 30.0f * 3.14159265f / 180.0f;
    const float aim = std::clamp(100.0f * rise / (rise >= 0.0f ? up : down), -100.0f, 100.0f);
    WriteF32(ctx, hunter + tab->h_aim, aim);
    WriteF32(ctx, hunter + tab->h_aim + 4, aim);
}

// ── A bow's shot to the monster (bow_aim, on unless off): MH4U's BowAimStep on these games' actions. The hunter's
// action at h_action holds MH4U's own numbers for the bow (seen in the runner: 0x569 the draw, 0x56c the charged shot as
// the button is let go, 0x565 the aiming mode and a moment after each shot, 0x501 standing, 0x504 walking). The
// arrow leaves the way the hunter faces, so the facing is written toward the monster as the draw's button is let go
// (that frame whatever the stick, after it only with the stick let be) and through the shot's first SHOT_FRAMES
// frames. Never during the draw itself, and not in the aiming mode the player raised (its own aim) unless the lock-on
// is on: then the aim itself follows the monster, its height too. The draw's button: X, or R with the game's Bow
// Controls at R (Type 2). The monster: the lock-on's, else the nearest large one in view of the camera.
// (1.2.1) 0x504 is the hunter's walk with the bow out (set 2 number 0, the common walk), not a walk in the aiming mode:
// counted as the aiming mode, a walk with the lock-on on had its facing written toward the monster every frame, and the
// hunter walked to the monster whatever way the stick went (Discord 1581730796904124526, as MH4U's 4u-native #58 of
// 1.0). Only 0x565 is the aiming mode now; the stick pushed in it is a walk, which ends it.
constexpr u16 BOW_AIMING = 0x565, BOW_DRAW = 0x569, BOW_DRAW_WALK = 0x505, BOW_SHOT = 0x573, BOW_SHOT_CHARGED = 0x56c,
              BOW_SHOT_NEXT = 0x576;
constexpr int SHOT_FRAMES = 10;
bool BowShot(u16 a) { return a == BOW_SHOT || a == BOW_SHOT_CHARGED || a == BOW_SHOT_NEXT; }
bool BowDraw(u16 a) { return a == BOW_DRAW || a == BOW_DRAW_WALK; }
bool BowAim(u16 a) { return a == BOW_AIMING; }

// ── The lock-on with a bowgun (the MHGU port's mousecam_lock_shot, MH4U's LockShotStep): while it is on, the hunter
// turns to the monster as a bowgun fires (A held, and LOCK_SHOT_AFTER frames after it is let go) and while it aims
// (R held), so the shell leaves toward it.
constexpr int LOCK_SHOT_AFTER = 12;

void Face(RCtx* ctx, u32 hunter, const Monster& m, const char* why) {
    const u16 before = static_cast<u16>(rd32(ctx, hunter + tab->h_facing));
    SetFacing(ctx, hunter, static_cast<u16>(m.bearing));
    if (lock_on.load(std::memory_order_relaxed)) lock_followed_at = SteadyNs();
    static u32 said_monster = 0;
    static s64 said_at = 0;
    const s64 now = SteadyNs();
    if (m.unit != said_monster || now - said_at > 1'000'000'000) {
        said_monster = m.unit, said_at = now;
        LogInfo("bows: {}: turned to monster {:08X} (facing {:04x} -> {:04x}, {:.0f} away)", why, m.unit, before,
                m.bearing, std::sqrt(m.d2));
    }
}

void BowStep(RCtx* ctx, u32 hunter, u32 held, bool locked) {
    static u16 last = 0;
    static bool aiming = false, let_go = false, chosen = false;
    static int shot_frames = 0;
    static u32 target = 0;
    if (!hunter) {
        last = 0, aiming = let_go = chosen = false, shot_frames = 0, target = 0;
        return;
    }
    const u16 action = rd16(ctx, hunter + tab->h_action);
    if (action != last) {
        if (BowAim(action) && !BowDraw(last) && !BowShot(last) && !BowAim(last)) {
            aiming = true;  // (raised by the player, not the moment after a shot)
        } else if (!BowAim(action) && !BowDraw(action) && !BowShot(action)) {
            aiming = false;
        }
        if (BowDraw(action) && !BowDraw(last)) let_go = chosen = false, target = 0;
        shot_frames = BowShot(action) ? SHOT_FRAMES : 0;
        if (!BowShot(action) && !BowDraw(action)) let_go = chosen = false, target = 0;
        last = action;
    }
    const int look = CameraLook(ctx);
    if (locked && aiming && !BowDraw(action) && !BowShot(action)) {  // (the lock-on: the aim follows the monster)
        const Monster m = Target(ctx, hunter, look, -1, true);
        if (m.unit) Face(ctx, hunter, m, "the aim (lock-on)"), AimHeight(ctx, hunter, m);
        return;
    }
    if (!options.bow_aim || (aiming && !locked)) return;
    const u32 draw = BowControlsR(ctx) ? PAD_R : PAD_X;
    const bool letting_go = BowDraw(action) && !let_go && !(held & draw);
    if (letting_go) let_go = true;
    const bool facing_now = shot_frames > 0 || (BowDraw(action) && let_go && (letting_go || !(held & PAD_STICK)));
    if (shot_frames > 0) --shot_frames;
    if (!facing_now) return;
    Monster m;
    if (!chosen) {
        chosen = true;
        m = Target(ctx, hunter, look, locked ? -1 : VIEW_CONE, locked);
        target = m.unit;
        if (!target && trace.load(std::memory_order_relaxed)) LogInfo("bows: no monster in view for this shot");
    } else if (target) {
        m = Target(ctx, hunter, -1, -1, locked);
        if (m.unit != target) m = Monster{};
    }
    if (!m.unit) return;
    Face(ctx, hunter, m, BowDraw(action) ? "the draw let go" : "the shot");
    if (locked && aiming) AimHeight(ctx, hunter, m);
}

void GunStep(RCtx* ctx, u32 hunter, u32 held, bool locked) {
    static int fire_frames = 0;
    if (!hunter || !locked) {
        fire_frames = 0;
        return;
    }
    if (held & PAD_A) fire_frames = LOCK_SHOT_AFTER;
    else if (fire_frames > 0) --fire_frames;
    const bool aiming = (held & PAD_R) != 0;
    if (!aiming && fire_frames == 0) return;
    const Monster m = Target(ctx, hunter, CameraLook(ctx), -1, true);
    if (m.unit) Face(ctx, hunter, m, aiming ? "the aim (lock-on)" : "the shot (lock-on)");
}

void AimStep(RCtx* ctx, u32 hunter, int ranged) {
    // (a turn by hand - the app's drag, right stick, mouse or gyro turning the aim, mhxx_camera.inc - makes the aim the
    // player's for a moment, as MH4U's LockShotStep)
    const bool locked = lock_on.load(std::memory_order_relaxed) && SteadyNs() - lock_hand_at >= LOCK_AFTER_TURN;
    const bool played = hunter && WeaponOut(ctx, hunter) && Xx::State().menu != 1;
    const u32 held = played ? PadHeld(ctx) : 0;
    BowStep(ctx, played && ranged == 1 ? hunter : 0, held, locked);
    GunStep(ctx, played && ranged == 2 ? hunter : 0, held, locked);
}

// ── (research) xx_bow_trace ──
void Trace(RCtx* ctx, u32 hunter) {
    static std::string said;
    if (!hunter) return;
    const u32 pad = PadHeld(ctx);
    std::string line = fmt::format(
        "act {:x}:{} v {:04x} out {} pad {:06x}/{:06x} cmd {:08x} face {:04x}/{:04x} shell {} type {:x} turn {:x} choosing {} "
        "area {} aimf {:.1f} {:.1f} {:.1f} {:.1f} u16 {:04x} {:04x}",
        rd16(ctx, hunter + tab->h_act_set), rd16(ctx, hunter + tab->h_act_no), rd16(ctx, hunter + 0x24c),
        WeaponOut(ctx, hunter) ? 1 : 0, pad, XxHeap(rd32(ctx, tab->spad)) ? rd32(ctx, rd32(ctx, tab->spad) + 0x24c) : 0,
        rd32(ctx, hunter + tab->h_commands), rd32(ctx, hunter + tab->h_facing) & 0xffff,
        rd32(ctx, hunter + tab->h_facing_copy) & 0xffff, rd8(ctx, hunter + tab->h_shell), rd32(ctx, hunter + tab->h_shell_type),
        rd32(ctx, hunter + tab->h_shell_turn), rd8(ctx, hunter + tab->h_shell_choosing), rd8(ctx, hunter + tab->c_area),
        ReadF32(ctx, hunter + 0x1130), ReadF32(ctx, hunter + 0x1134), ReadF32(ctx, hunter + 0x1138),
        ReadF32(ctx, hunter + 0x113c), rd16(ctx, hunter + 0x238c), rd16(ctx, hunter + 0x2390));
    if (line == said) return;
    said = line;
    std::string monsters;
    const u32 enemies = rd32(ctx, tab->senemy);
    for (u32 i = 0; XxHeap(enemies) && i < ENEMY_SLOT_COUNT; ++i) {
        const u32 m = rd32(ctx, enemies + ENEMY_SLOTS + 4 * i);
        float place[3];
        if (!XxHeap(m) || !MonsterPlace(ctx, m, place)) continue;
        const float dx = place[0] - ReadF32(ctx, hunter + CHAR_PLACE);
        const float dz = place[2] - ReadF32(ctx, hunter + CHAR_PLACE + 8);
        monsters += fmt::format(" [{} {:08X} area {} bearing {:04x} {:.0f}]", i, m, rd8(ctx, m + tab->c_area),
                                AngleUnits(dx, dz), std::sqrt(dx * dx + dz * dz));
    }
    LogInfo("bows: f{} {} look {:04x} at {:.0f},{:.0f},{:.0f}{}", frames, line, CameraLook(ctx) & 0xffff,
            ReadF32(ctx, hunter + CHAR_PLACE), ReadF32(ctx, hunter + CHAR_PLACE + 4),
            ReadF32(ctx, hunter + CHAR_PLACE + 8), monsters);
}

void Frame(RCtx* ctx) {
    if (!tab) return;
    int ranged = 0;
    const u32 hunter = Hunter(ctx, &ranged);
    if (trace.load(std::memory_order_relaxed)) Trace(ctx, hunter);
    AmmoStep(ctx, hunter);
    if (const int f = face_test.load(std::memory_order_relaxed); f >= 0 && hunter) {
        static int left = 0;
        static int was = -1;
        if (f != was) was = f, left = FACE_TEST_FRAMES;
        if (left > 0) {
            --left;
            SetFacing(ctx, hunter, static_cast<u16>(f));
            if (left == 0) LogInfo("bows: face test {:04x} done (facing now {:04x})", f, rd32(ctx, hunter + tab->h_facing));
        }
    }
    AimStep(ctx, hunter, ranged);
    if (!hunter || !lock_on.load(std::memory_order_relaxed)) lock_monster = 0;
}

void Install(Xx::Version version, std::vector<std::string>& log) {
    tab = version == Xx::Version::Xx14 ? &XX14 : version == Xx::Version::Xx10 ? &XX10 :
          version == Xx::Version::Gen ? &GEN : nullptr;
    ammo_asked = 0;
    lock_monster = 0;
    if (tab) log.push_back(fmt::format("MHXX: bows and bowguns ({}): the ammo by the app, the bow's shot to the monster{}",
                                     tab->name, options.bow_aim ? "" : " (bow_aim off)"));
}

}  // namespace xxbows

void MhxxBowsInstall(const RCodeInfo& info, std::vector<std::string>& log) {
    xxbows::Install(Xx::Which(info), log);
}

void MhxxBowsFrame(RCtx* ctx) {
    xxbows::Frame(ctx);
}

/// For CurrentGameState: StepAmmo changes the ammo in this library (MHXX's bows).
bool MhxxBowsAmmo() {
    return xxbows::tab != nullptr;
}

/// SetOption's keys of these: xx_bow_trace, ammo_step (tests: the app's StepAmmo), xx_face_test (hex: the hunter turned
/// that way a moment).
bool MhxxBowsOption(const std::string& key, const std::string& value) {
    if (key == "xx_bow_trace") {
        xxbows::trace = std::atoi(value.c_str());
        return true;
    }
    if (key == "xx_bow_any") {
        xxbows::any_monster = std::atoi(value.c_str());
        return true;
    }
    if (key == "ammo_step") {
        StepAmmo(std::atoi(value.c_str()));
        return true;
    }
    if (key == "xx_face_test") {
        xxbows::face_test = static_cast<int>(std::strtol(value.c_str(), nullptr, 16) & 0xffff);
        return true;
    }
    return false;
}
