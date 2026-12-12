// ---- MHXX and Generations: the hunting HUD's parts moved, sized and hidden (included by hooks.cpp in its MHXX section,
// inside its anonymous namespace, after mhxx_wide.inc, whose uGUI draw asks MhxxHudPasses for each top-screen unit) ----
// What MH4U's and MH3U's HUD options give (hud_edges, hud_size, hud_<part> = dx dy size hidden: the app's settings and
// its layout editor), on these games' own HUD. In a quest the top screen's HUD is a set of 2D units (uGUI, rGUI), each
// drawing one GUI file of the quest's (GUI\01_quest\hud\hud0, hud1_item...; Generations has its language's folder
// first), the same names in every version and language: a unit is told by that name (as the single screen tells the
// touch screen's menus, mhxx_single.inc), and its part by a table. The widescreen's uGUI draw (mhxx_wide.inc) lays every
// top-screen unit out in the console's 240 x 400 and draws it in a viewport of the picture where those are to go (the
// physical one, MhxxGuiPhysical: centred, at the 2D's size); a part's units get a physical viewport of their own instead:
// at their side's edge of the picture (hud_edges), moved by the player's offset, and sized toward the part's corner
// (hud_size times the part's own size), or are not drawn at all (hidden). What the game places inside a unit (the
// gauges, the counts, the names, the map's icons) follows, as it is all one projection.
//
// hud0 holds four parts (the clock, the health and stamina bars, the sharpness, the hunter's own name plate): its GUI
// instance's groups (the tree under uGUI + 0xf4: a cGUIInstRoot, one cGUIInstNull, and its children, each a group or an
// animation with its place at + 0x98, + 0x9c) are told apart by their place, and while those parts are placed apart the
// unit is drawn once per place, the groups of the other parts hidden for that draw (bit 0 of a node's + 0x54: the tree's
// draw, 0x0029f958 in XX v1.4, leaves a node without it out, with its children). docs/research/mhxx-hud.md.
//
// hud_touch (the app's "Move the HUD for touch", while its touch controls are on the screen): the MHGU port's touch
// arrangement, the item bar (and a bow's coatings or a bowgun's ammo with it) out of the right thumb's way, at the bottom
// middle, the party's plates right of the app's column of buttons at the left edge, and on a screen wide enough (20:9,
// 19.5:9) the map left of the right thumb's buttons at the top right, as the MHGU port keeps its buttons off the game's
// windows there; the player's offsets still apply on top.

// The parts (Hooks::HudPartKey's order) and where they grow and shrink toward (their corner, in the console's 400 x 240:
// gx to the right, gy down), the side hud_edges takes them to (-1 the left, 1 the right, 0 none), and the box of their art
// at the game's place (the console's 400 x 240), which the app's editor frames
constexpr int MHXX_HUD_CLOCK = 0, MHXX_HUD_BARS = 1, MHXX_HUD_SHARPNESS = 2, MHXX_HUD_PARTY = 3, MHXX_HUD_MAP = 4,
              MHXX_HUD_TARGET = 5, MHXX_HUD_ITEMS = 6;
struct MhxxHudPartDef {
    float anchor[2];
    int side;
    float box[4];  // x0, y0, x1, y1 (0 0 0 0: no such part in these games' top-screen HUD)
};
// (measured on the runner's shots of XX v1.4, each unit drawn and not: docs/research/mhxx-hud.md)
MhxxHudPartDef mhxx_hud_parts[HUD_PART_COUNT] = {
    {{0, 0}, -1, {2, 1, 49, 49}},           // the clock (hud0)
    {{0, 0}, -1, {46, 1, 285, 16}},         // health and stamina (hud0)
    {{0, 0}, -1, {46, 13, 126, 26}},        // the sharpness and a weapon's gauges under it (hud0, hud4..hud17)
    {{0, 0}, -1, {2, 49, 102, 122}},        // the party's plates: the hunter's own (hud0), the others' (hud16)
    {{400, 0}, 1, {267, 17, 395, 145}},     // the area's map, on the top screen while the touch screen's panels have none
    {{400, 0}, 1, {0, 0, 0, 0}},            // the target camera (on the touch screen's panels in these games)
    {{400, 240}, 1, {254, 176, 397, 240}},  // the item bar (hud1_item), a bow's coatings or a bowgun's ammo
};
// The map's square (MHXX_HUD_MAP's box) is the map unit's own: its group's place (+ 0x98, + 0x9c: the square's middle,
// the console's 400 x 240) the square's side about it, as the game moves it from stage to stage
constexpr float MHXX_HUD_MAP_SIDE = 128.0f;
std::atomic<float> mhxx_map_x{331.0f}, mhxx_map_y{81.0f};

// The quest's top-screen units by their GUI file's path after "GUI\01_quest\" (a path ending with `path`, or starting
// with it for a folder: "map\"), and their part
constexpr int MHXX_HUD_OTHER = -1;  // not a part: the game's other HUD (hud_size alone, toward `anchor`)
constexpr int MHXX_HUD_LEAVE = -2;  // left as the game draws it
constexpr int MHXX_HUD_SPLIT = -4;  // hud0: its groups' parts (MhxxHud0Groups)
struct MhxxHudUnit {
    std::string_view path;
    int part;
    float anchor[2];
};
constexpr MhxxHudUnit MHXX_HUD_UNITS[] = {
    {"hud\\hud0", MHXX_HUD_SPLIT, {}},          // the clock, health, stamina, sharpness, the hunter's plate
    {"hud\\hud16", MHXX_HUD_PARTY, {}},         // the other hunters' and the Palicoes' plates
    {"hud\\hud1_item", MHXX_HUD_ITEMS, {}},     // the item bar
    {"hud\\hud2_bullet", MHXX_HUD_ITEMS, {}},   // a bowgun's ammo, a bow's coatings (above the item bar)
    {"hud\\hud8_bow", MHXX_HUD_ITEMS, {}},
    // the weapons' own gauges, under the sharpness (a Long Sword's spirit, a Gunlance's shells, a Switch Axe's phial, the
    // Insect Glaive's extracts, the Hunting Horn's notes, a Charge Blade's phials...)
    {"hud\\hud7_bowgun", MHXX_HUD_SHARPNESS, {}},  // (a bowgun's clip and RELOAD, under the bars: run r12)
    {"hud\\hud4_t_sword", MHXX_HUD_SHARPNESS, {}},
    {"hud\\hud5_l_sword", MHXX_HUD_SHARPNESS, {}},
    {"hud\\hud9_g_lance", MHXX_HUD_SHARPNESS, {}},
    {"hud\\hud11_s_axe", MHXX_HUD_SHARPNESS, {}},
    {"hud\\hud12_i_club", MHXX_HUD_SHARPNESS, {}},
    {"hud\\hud13_flute", MHXX_HUD_SHARPNESS, {}},
    {"hud\\hud14_chargeAx", MHXX_HUD_SHARPNESS, {}},
    {"hud\\hud17_barrel", MHXX_HUD_SHARPNESS, {}},
    // a Prowler's: its acorns beside the clock (hud_ny0, nodes at 52, 9 and 68, 9) with the bars; its support moves'
    // bar (hud_ny1, the selector with L and Y over "(No Move)" and the gauge, nodes from 274, 187 to 366, 233) where a
    // hunter's item bar is, with the items (1.1, Discord 1580388774251331626 and 1580473167892451390: with the bars it
    // left the place the player gave the item bar, and at 80 % it went toward the bars' top left, not to its corner)
    {"hud\\hud_ny0", MHXX_HUD_BARS, {}},
    {"hud\\hud_ny1", MHXX_HUD_ITEMS, {}},
    // the area's map and its icons (a stage's map01dn, an area's m01a03dn...), on the top screen while the touch screen's
    // panels have no Map
    {"map\\", MHXX_HUD_MAP, {}},
    // left as they are: the names over the hunters and the Palicoes (placed over their heads in the world), a
    // bowgun's crosshair (at the whole picture's middle): both drawn in the wide picture (mhxx_wide.inc MHXX_OVER_WORLD);
    // a bowgun's scope view (R tapped) as the 2D is, in the middle (MhxxScopeView)
    {"hud\\hud15_name", MHXX_HUD_LEAVE, {}},
    {"hud\\hud6_scope", MHXX_HUD_LEAVE, {}},
    // the game's other HUD (hud_size alone): the pop-ups in the middle
    {"hud\\hud3_popup", MHXX_HUD_OTHER, {200, 120}},
    // (fix1208) the quest's "other gauges" (cUIOQuestOtherGauge's: the mount's, a monster's bind's, the fishing's, the fire
    // dragon's), where the game puts them: no weapon's gauge (every weapon with one has its own file above), and taken for
    // one they went to the edge with the sharpness at its size, the mount's and the bind's bars away from the hunter (3
    // players' reports, a 16:9 shot with the bar 40 to 70 pixels left of its place and smaller)
    {"hud\\hud10_other_g", MHXX_HUD_OTHER, {200, 120}},
};

/// A unit's index in MHXX_HUD_UNITS, or -1 (not a quest HUD unit). `path`: its GUI file's path.
int MhxxHudUnitOf(const std::string& path) {
    static constexpr std::string_view quest = "GUI\\01_quest\\";
    const std::size_t at = path.find(quest);
    if (at == std::string::npos) return -1;
    const std::string_view rest = std::string_view(path).substr(at + quest.size());
    for (std::size_t i = 0; i < std::size(MHXX_HUD_UNITS); ++i) {
        const std::string_view p = MHXX_HUD_UNITS[i].path;
        if (p.back() == '\\' ? rest.substr(0, p.size()) == p : rest == p) return static_cast<int>(i);
    }
    return -1;
}

// (research) mhxx_hud = <command>: the runner's --set, MHXX_HUD at start, MH4N_SET_LIVE lines; commands split by ';':
// "trace 0|1" (each quest unit of the top screen once, with its place; hud0's groups; the app's view as it changes),
// "hide <part of a path>" (its units not drawn; "hide" alone: none), "axes <rows from the left 0|1> <columns from the
// top 0|1>" (the viewport's axes on the screen), "box <part> x0 y0 x1 y1" (a part's art, the console's 400 x 240),
// "part <part of a path> <part>" (a unit's part), "nodes <hex mask>" (hud0's groups hidden, bit i the i-th), "group <i>
// <part>" (hud0's group i in that part; -1: by its place), "split 0|1" (hud0 drawn whole, as the bars' part, or apart),
// "tree <part of a path>" (that unit's GUI tree logged as its nodes' flags or places change: MhxxHudTreeTrace)
struct MhxxHudResearch {
    int trace = 0;
    std::string hide;
    std::vector<std::pair<std::string, int>> parts;
    u32 nodes = 0;
    int groups[32];
    bool split = true;
    std::string tree;
    MhxxHudResearch() { std::fill(std::begin(groups), std::end(groups), -1); }
};
MhxxHudResearch mhxx_hud_research;
std::mutex mhxx_hud_mutex;  // (the draw and the commands on the emulation thread; the state on the app's)
// Which way the viewport's fields run on the screen: its rows (+0x2c, +0x34, the 400 or the wide picture's) from the
// screen's right, its columns (+0x28, +0x30, the 240) from the screen's bottom (the runner's shots: docs/research)
bool mhxx_rows_left = false, mhxx_columns_top = false;
std::vector<std::string> mhxx_hud_traced;
u32 mhxx_hud0_traced = 0;  // (the hud0 whose groups were logged)

bool MhxxHudCommand(const std::string& command) {
    std::istringstream in(command);
    std::string what;
    in >> what;
    MhxxHudResearch& r = mhxx_hud_research;
    if (what == "trace") {
        int on = 1;
        in >> on;
        r.trace = on;
        mhxx_hud_traced.clear();
        mhxx_hud0_traced = 0;
    } else if (what == "hide") {
        r.hide.clear();
        in >> r.hide;
    } else if (what == "axes") {
        int a = 0, b = 0;
        if (!(in >> a >> b)) return false;
        mhxx_rows_left = a != 0, mhxx_columns_top = b != 0;
    } else if (what == "box") {
        int k = -1;
        float b[4];
        if (!(in >> k >> b[0] >> b[1] >> b[2] >> b[3]) || k < 0 || k >= HUD_PART_COUNT) return false;
        std::copy(b, b + 4, mhxx_hud_parts[k].box);
    } else if (what == "part") {
        std::string name;
        int k = -1;
        if (!(in >> name >> k)) return false;
        r.parts.insert(r.parts.begin(), {name, k});
    } else if (what == "nodes") {
        std::string mask;
        in >> mask;
        r.nodes = static_cast<u32>(std::strtoul(mask.c_str(), nullptr, 16));
    } else if (what == "group") {
        int i = -1, k = -1;
        if (!(in >> i >> k) || i < 0 || i >= 32) return false;
        r.groups[i] = k;
    } else if (what == "split") {
        int on = 1;
        in >> on;
        r.split = on != 0;
    } else if (what == "tree") {
        r.tree.clear();
        in >> r.tree;
    } else {
        return false;
    }
    LogInfo("HUD (MHXX): {}", command);
    return true;
}

bool MhxxHudSetOption(const std::string& key, const std::string& value) {
    if (key != "mhxx_hud") return false;
    std::lock_guard lock(mhxx_hud_mutex);
    bool ok = true;
    for (const std::string& c : MhxxOneSplit(value, ';')) ok = MhxxHudCommand(c) && ok;
    return ok;
}

// The frames each part was last drawn on the top screen (0 never), for the app's editor (shown, seen)
std::atomic<u64> mhxx_hud_drawn[HUD_PART_COUNT];
constexpr u64 MHXX_HUD_SHOWN_FRAMES = 6;  // (drawn within this many frames: shown; the HUD may skip a frame or two)

// The touch screen's Map panel shown as the map (the single screen's place 6, mhxx_single.inc: the panels keep the Map):
// its 160 x 144 at the top screen's map's place, 128 wide
constexpr float MHXX_HUD_MAP_PANEL[4] = {267.0f, 17.0f, 395.0f, 132.2f};

/// The box of a part's art (the console's 400 x 240): the table's, the map's square where the game has it now (or the
/// touch screen's Map panel's box, `panel`).
void MhxxHudBox(int part, float (&b)[4], bool panel = false) {
    std::copy(mhxx_hud_parts[part].box, mhxx_hud_parts[part].box + 4, b);
    if (part == MHXX_HUD_MAP && panel) {
        std::copy(std::begin(MHXX_HUD_MAP_PANEL), std::end(MHXX_HUD_MAP_PANEL), b);
    } else if (part == MHXX_HUD_MAP) {
        const float x = mhxx_map_x.load(std::memory_order_relaxed), y = mhxx_map_y.load(std::memory_order_relaxed);
        const float h = MHXX_HUD_MAP_SIDE * 0.5f;
        b[0] = x - h, b[1] = y - h, b[2] = x + h, b[3] = y + h;
    }
}

/// A part's place on the top screen's picture (`rows` wide, 240 high; x to the right, y down): the 2D's place `whole`
/// (MhxxGuiPhysical's, as x0, y0, x1, y1 of the picture) at its side's edge (hud_edges), moved by the player's offset
/// and by the touch arrangement's, and sized toward the part's corner. Its scale and its corner out.
void MhxxHudRect(int part, u32 rows, const float (&whole)[4], float (&out)[4], float* scale, float anchor[2]) {
    std::copy(whole, whole + 4, out);
    const MhxxHudPartDef& d = mhxx_hud_parts[part];
    const float w = whole[2] - whole[0], h = whole[3] - whole[1];  // (the 2D's 400 x 240, as drawn)
    int side = d.side;
    float dx = options.hud_dx[part], dy = options.hud_dy[part];
    if (options.hud_touch && part == MHXX_HUD_ITEMS && d.box[2] > d.box[0]) {
        // (the touch arrangement: the bar's middle at the 2D's middle, its bottom where the game has it)
        side = 0;
        dx += (200.0f - (d.box[0] + d.box[2]) * 0.5f) * w / 400.0f;
    }
    if (options.hud_edges) {
        // (a wide picture: the sides to its edges, or as far as EdgeRows says; a narrow one, 4:3, where the 2D is drawn
        // lower than the picture: the top's parts to its top, the bottom's to its bottom)
        const u32 edge = EdgeRows();
        if (edge != 0 && side != 0) {
            const float margin = (static_cast<float>(rows) - static_cast<float>(edge)) * 0.5f;
            const float shift = side < 0 ? margin - whole[0] : static_cast<float>(rows) - margin - whole[2];
            if ((side < 0 && shift < 0) || (side > 0 && shift > 0)) out[0] += shift, out[2] += shift;
        }
        if (h < static_cast<float>(LCD_COLUMNS) - 1.0f) {
            const float shift = d.anchor[1] < 120.0f ? -whole[1] : static_cast<float>(LCD_COLUMNS) - whole[3];
            out[1] += shift, out[3] += shift;
        }
    }
    if (options.hud_touch && part == MHXX_HUD_PARTY && d.box[2] > d.box[0]) {
        // (the touch arrangement: the party's plates right of the app's column at the left edge - the settings, START and
        // the touch screen's buttons, 0.111 of the screen's height wide -, which lay over the names at 4:3 and wherever
        // the HUD goes to the picture's edges; the picture is the screen's height)
        // (fix1208: that is the plates' own place there, and the player's offset moves them from it, as the item bar's and
        // the map's: measured with the offset, the push undid it and the hunter's name never reached the corner)
        const float column = 0.12f * static_cast<float>(LCD_COLUMNS);
        const float left = out[0] + d.box[0] * w / 400.0f;
        if (left < column) dx += column - left;
    }
    const float k = options.hud_size * options.hud_k[part];
    if (options.hud_touch && part == MHXX_HUD_MAP && d.box[2] > d.box[0] && options.widescreen > 0.0f) {
        // (the touch arrangement on a wide screen: the map left of the right thumb's buttons at the top right - ZL, ZR, the
        // camera's L, the Hunter Arts, the Lock-on and Y, the app's places, out to 0.49 of the screen's height from its
        // right edge and from 0.15 to 0.51 of it down - while it fits in the picture's right half (the 20:9 and 19.5:9
        // phones); a narrower screen keeps it at the edge, the buttons over it. The picture is the screen: one of the
        // screen's heights is rows / widescreen of its columns. That is the map's own place there; the player's offset
        // moves it from it, as the item bar's.)
        const float R = static_cast<float>(rows), C = static_cast<float>(LCD_COLUMNS);
        const float column = 0.49f * R / options.widescreen;
        const float ax = out[0] + d.anchor[0] * w / 400.0f, ay = out[1] + d.anchor[1] * h / 240.0f;
        const float right = ax + (out[0] + d.box[2] * w / 400.0f - ax) * k;
        const float left = ax + (out[0] + d.box[0] * w / 400.0f - ax) * k;
        const float top = ay + (out[1] + d.box[1] * h / 240.0f - ay) * k;
        const float bottom = ay + (out[1] + d.box[3] * h / 240.0f - ay) * k;
        const float need = right - (R - column);
        if (need > 0.0f && top < 0.51f * C && bottom > 0.15f * C && left - need >= 0.5f * R) dx -= need;
    }
    out[0] += dx, out[2] += dx, out[1] += dy, out[3] += dy;
    const float ax = out[0] + d.anchor[0] * w / 400.0f, ay = out[1] + d.anchor[1] * h / 240.0f;
    for (int i = 0; i < 4; i += 2) {
        out[i] = ax + (out[i] - ax) * k;
        out[i + 1] = ay + (out[i + 1] - ay) * k;
    }
    if (scale) *scale = k;
    if (anchor) anchor[0] = ax, anchor[1] = ay;
}

/// The 2D's place in the picture (x0, y0, x1, y1: x to the right, y down) from a viewport's fields `p` in the picture `v`.
void MhxxHudFromViewport(const s32 (&v)[4], u32 rows, const s32 (&p)[4], float (&out)[4]) {
    const float r0 = static_cast<float>(p[1] - v[1]), r1 = static_cast<float>(p[3] - v[1]);
    const float c0 = static_cast<float>(p[0] - v[0]), c1 = static_cast<float>(p[2] - v[0]);
    const float R = static_cast<float>(rows), C = static_cast<float>(LCD_COLUMNS);
    out[0] = mhxx_rows_left ? r0 : R - r1, out[2] = mhxx_rows_left ? r1 : R - r0;
    out[1] = mhxx_columns_top ? c0 : C - c1, out[3] = mhxx_columns_top ? c1 : C - c0;
}
void MhxxHudToViewport(const s32 (&v)[4], u32 rows, const float (&in)[4], s32 (&p)[4]) {
    const float R = static_cast<float>(rows), C = static_cast<float>(LCD_COLUMNS);
    const float r0 = mhxx_rows_left ? in[0] : R - in[2], r1 = mhxx_rows_left ? in[2] : R - in[0];
    const float c0 = mhxx_columns_top ? in[1] : C - in[3], c1 = mhxx_columns_top ? in[3] : C - in[1];
    p[1] = v[1] + static_cast<s32>(std::lround(r0)), p[3] = v[1] + static_cast<s32>(std::lround(r1));
    p[0] = v[0] + static_cast<s32>(std::lround(c0)), p[2] = v[0] + static_cast<s32>(std::lround(c1));
}

// A GUI instance's tree (uGUI + 0xf4: its cGUIInstRoot): a node's first child at + 0x60, its next at + 0x64, its flags
// at + 0x54 (bit 0 shown, bit 3 on: the tree's draw takes a node with both, and its children), its place (floats, the
// console's 400 x 240, from its parent's) at + 0x98 and + 0x9c
constexpr u32 MHXX_GUI_INSTANCE = 0xf4;
constexpr u32 MHXX_NODE_CHILD = 0x60, MHXX_NODE_NEXT = 0x64, MHXX_NODE_FLAGS = 0x54, MHXX_NODE_X = 0x98,
              MHXX_NODE_Y = 0x9c;
constexpr u32 MHXX_NODE_SHOWN = 1;
constexpr int MHXX_HUD0_GROUPS = 32;

/// hud0's groups (its root's one child's children: up to MHXX_HUD0_GROUPS) and each one's part, by its place: under the
/// clock's 48 columns the clock (its group at 2, 2) or, from row 40 down, the hunter's plate (its frame at 9, 55, its
/// name at 16, 43, the icons beside it), right of it the bars (health from row 4, stamina from row 9 or 11) or, from row
/// 13 down, the sharpness (50, 14). A group placed at 0, 0 (a cGUIInstNull holding its animations) by its first child's
/// place. (XX v1.4's groups hidden one by one on the runner: docs/research/mhxx-hud.md)
int MhxxHud0Groups(RCtx* ctx, u32 unit, u32 (&nodes)[MHXX_HUD0_GROUPS], int (&part)[MHXX_HUD0_GROUPS]) {
    const u32 root = rd32(ctx, unit + MHXX_GUI_INSTANCE);
    const u32 top = MhxxHeap(root) ? rd32(ctx, root + MHXX_NODE_CHILD) : 0;
    u32 n = MhxxHeap(top) ? rd32(ctx, top + MHXX_NODE_CHILD) : 0;
    int count = 0;
    for (; MhxxHeap(n) && count < MHXX_HUD0_GROUPS; n = rd32(ctx, n + MHXX_NODE_NEXT)) {
        float x = ReadF32(ctx, n + MHXX_NODE_X), y = ReadF32(ctx, n + MHXX_NODE_Y);
        const u32 child = rd32(ctx, n + MHXX_NODE_CHILD);
        if (x == 0.0f && y == 0.0f && MhxxHeap(child)) x = ReadF32(ctx, child + MHXX_NODE_X), y = ReadF32(ctx, child + MHXX_NODE_Y);
        int k = x < 40.0f ? (y >= 40.0f ? MHXX_HUD_PARTY : MHXX_HUD_CLOCK) : (y < 13.0f ? MHXX_HUD_BARS : MHXX_HUD_SHARPNESS);
        if (mhxx_hud_research.groups[count] >= 0) k = mhxx_hud_research.groups[count];
        nodes[count] = n, part[count] = k;
        if (mhxx_hud_research.trace && mhxx_hud0_traced != unit) {
            LogInfo("HUD (MHXX): hud0's group {} at {:08x} (vtable {:08x}), flags {:08x}, at {:.0f}, {:.0f}: part {}", count, n,
                    rd32(ctx, n), rd32(ctx, n + MHXX_NODE_FLAGS), x, y, k);
        }
        ++count;
    }
    mhxx_hud0_traced = unit;
    return count;
}

/// (research, mhxx_hud = "tree <part of a path>") the GUI tree of a top-screen unit whose path has that part, logged when
/// its nodes' shown flags (bits 0 and 3) or places (whole pixels) change, at most once every 10 frames a unit and 400
/// times in all: each node depth first (96 at most) with its depth, its vtable, its flags and its place from its parent
void MhxxHudTreeTrace(RCtx* ctx, u32 unit, const std::string& path) {
    std::string want;
    {
        std::lock_guard lock(mhxx_hud_mutex);
        want = mhxx_hud_research.tree;
    }
    if (want.empty() || path.find(want) == std::string::npos) return;
    static std::vector<std::pair<u32, std::string>> last;  // (each unit's last logged look)
    static std::vector<std::pair<u32, u64>> when;
    static int logged = 0;
    if (logged >= 400) return;
    const u32 root = rd32(ctx, unit + MHXX_GUI_INSTANCE);
    if (!MhxxHeap(root)) return;
    struct Node {
        u32 at;
        int depth;
    };
    std::vector<Node> stack{{root, 0}};
    std::string look, nodes;
    for (int count = 0; !stack.empty() && count < 96; ++count) {
        const Node e = stack.back();
        stack.pop_back();
        const u32 f = rd32(ctx, e.at + MHXX_NODE_FLAGS);
        const float x = ReadF32(ctx, e.at + MHXX_NODE_X), y = ReadF32(ctx, e.at + MHXX_NODE_Y);
        look += fmt::format("{}:{:x}:{:.0f},{:.0f};", count, f & 9u, x, y);
        nodes += fmt::format(" [{} d{} {:08x} vt {:08x} f {:08x} at {:.1f},{:.1f}]", count, e.depth, e.at, rd32(ctx, e.at), f,
                             x, y);
        const u32 next = rd32(ctx, e.at + MHXX_NODE_NEXT), child = rd32(ctx, e.at + MHXX_NODE_CHILD);
        if (e.depth > 0 && MhxxHeap(next)) stack.push_back({next, e.depth});
        if (MhxxHeap(child)) stack.push_back({child, e.depth + 1});
    }
    auto seen = std::find_if(last.begin(), last.end(), [&](const auto& p) { return p.first == unit; });
    auto at = std::find_if(when.begin(), when.end(), [&](const auto& p) { return p.first == unit; });
    if (seen != last.end() && seen->second == look) return;
    if (at != when.end() && frames - at->second < 10) return;
    if (seen == last.end()) last.push_back({unit, look}), seen = last.end() - 1;
    if (at == when.end()) when.push_back({unit, frames}), at = when.end() - 1;
    seen->second = look, at->second = frames;
    ++logged;
    LogInfo("HUD (MHXX): frame {} tree of {:08x} {}:{}", frames, unit, path, nodes);
}

/// Whether a path ends with `tail` after a folder's '\' (or is it)
bool MhxxPathEnds(const std::string& path, std::string_view tail) {
    return path.size() >= tail.size() && std::string_view(path).substr(path.size() - tail.size()) == tail &&
           (path.size() == tail.size() || path[path.size() - tail.size() - 1] == '\\');
}

// (1.1, Discord 1580621591094624286: the scope's ring left of the middle at 20:9, a Spreadtrum phone at 1600 x 720 with
// a light bowgun) A bowgun's hud6_scope holds both of its aims: the quick aim's crosshair (R held), a node the game
// places where it aims, at the viewport's middle (the wide picture's: fix1208 drew the unit there), and the scope view's
// ring and lines (R tapped: Generations' and XX's manual, "Scope (Press)"), a node at the console's middle, 200, 120,
// laid out in its 400 as the rest of the 2D: drawn in the wide picture it came at 200 of 520, left of the middle by the
// picture's extra width (PC, the LBG save at 1600 x 720: the ring's middle at 615 of 1600, as the player's shot). The
// tree (mhxx_hud = tree, XX v1.4): the scope's node at 200, 120 has its flags' bit 3 only while the scope view is up
// (0x11b, else 0x113), the crosshair's node, at 262, 134 there, only in the quick aim. While the scope's node is drawn,
// the unit is drawn as the 2D is, its 400 in the middle.
constexpr float MHXX_SCOPE_X = 200.0f, MHXX_SCOPE_Y = 120.0f;
bool MhxxScopeView(RCtx* ctx, u32 unit, const std::string& path) {
    if (!MhxxPathEnds(path, "hud\\hud6_scope")) return false;
    const u32 root = rd32(ctx, unit + MHXX_GUI_INSTANCE);
    if (!MhxxHeap(root) || (rd32(ctx, root + MHXX_NODE_FLAGS) & 9u) != 9u) return false;
    // (the root's groups and their nodes: two levels, as the runs' trees)
    int seen = 0;
    for (u32 g = rd32(ctx, root + MHXX_NODE_CHILD); MhxxHeap(g) && seen < 16; g = rd32(ctx, g + MHXX_NODE_NEXT), ++seen) {
        if ((rd32(ctx, g + MHXX_NODE_FLAGS) & 9u) != 9u) continue;
        int k = 0;
        for (u32 n = rd32(ctx, g + MHXX_NODE_CHILD); MhxxHeap(n) && k < 16; n = rd32(ctx, n + MHXX_NODE_NEXT), ++k) {
            if ((rd32(ctx, n + MHXX_NODE_FLAGS) & 9u) == 9u && std::fabs(ReadF32(ctx, n + MHXX_NODE_X) - MHXX_SCOPE_X) < 0.5f &&
                std::fabs(ReadF32(ctx, n + MHXX_NODE_Y) - MHXX_SCOPE_Y) < 0.5f) {
                return true;
            }
        }
    }
    return false;
}

// (1.1, Discord 1579410793773137970: the NPCs' talk bubbles beside them, a player with fov 1.35, still with 1.0.2.7)
// The marks the game places over the world without a camera of their own (mhxx_wide.inc MHXX_OVER_WORLD) are worked out
// from the top screen's camera as the game has it, without the port's own changes to the 3D drawn (its fov, and the
// widening past the picture rendered: MhxxProjMatrix): with fov 1.35 the names over the Palicoes came out from them away
// from the middle by a third more (PC, the LBG save at 1600 x 720). Each mark, the first node of its branch with a place
// of its own, is moved toward the picture's middle as those changes move the 3D (mhxx_view_kx, _ky) for the draw, and put
// back after: the marks keep their size. Not the scope's crosshair (it stays at the middle).
// (1.1, the phone group: the Hub's Prep Area, the Armory's and the Smithy Felyne's talk bubbles, which are pl_name's:
// with fov changed while the hunter stood still they stayed where they were) A node's picture is worked out again from
// its place only when the game moves it, which sets its flags' bits 16 and 17 (0x0003011b on the Palicoes' names as they
// move, 0x0000011b on a bubble over a person standing still: mhxx_hud = tree): a bubble kept the place of the fov it
// first came with. So a moved node gets those bits for the draw too, and its flags as they were after.
// Not destination's banner either (a facility's or a way out's name with the A button, "Armory & Smithy" in the Prep
// Area): its nodes are at places of its own layout (0,5, 0,26, 242,5...: mhxx_hud = tree destination), the picture's
// top-left corner, not worked out from the world: moved, fov 1.35 took it from the corner toward the middle (PC).
constexpr u32 MHXX_NODE_MOVED = 0x30000;
void MhxxOverWorldDraw(RCtx* ctx, RFunc original, u32 unit, const s32 (&v)[4], const std::string& path) {
    const float rendered = WideRows() ? WideRows() / static_cast<float>(LCD_COLUMNS) : NATIVE_ASPECT;
    const bool widened = options.widescreen > 0.0f && std::fabs(options.widescreen - rendered) > 0.001f;
    const float kx = mhxx_view_kx.load(std::memory_order_relaxed), ky = mhxx_view_ky.load(std::memory_order_relaxed);
    const u32 root = rd32(ctx, unit + MHXX_GUI_INSTANCE);
    if ((options.fov == 1.0f && !widened) || (kx == 1.0f && ky == 1.0f) || !(kx > 0.0f) || !(ky > 0.0f) ||
        MhxxPathEnds(path, "hud\\hud6_scope") || MhxxPathEnds(path, "common\\destination") || !MhxxHeap(root) ||
        MhxxFix1208Off()) {
        original(ctx);
        return;
    }
    // (the GUI's x runs along the viewport's rows, its y along its columns: the picture's middle)
    const float cx = static_cast<float>(v[3] - v[1]) * 0.5f, cy = static_cast<float>(v[2] - v[0]) * 0.5f;
    struct Moved {
        u32 node;
        u32 x, y, flags;  // (as they were, bits)
    };
    Moved moved[64];
    int count = 0;
    struct Branch {
        u32 node;
        float ax, ay;  // (its parent's place in the picture)
    };
    Branch stack[64];
    int depth = 0;
    stack[depth++] = {root, 0.0f, 0.0f};
    for (int visits = 0; depth > 0 && visits < 256 && count < 64; ++visits) {
        const Branch b = stack[--depth];
        for (u32 n = b.node == root ? rd32(ctx, root + MHXX_NODE_CHILD) : b.node; MhxxHeap(n) && count < 64;
             n = rd32(ctx, n + MHXX_NODE_NEXT)) {
            const float x = ReadF32(ctx, n + MHXX_NODE_X), y = ReadF32(ctx, n + MHXX_NODE_Y);
            if (!std::isfinite(x) || !std::isfinite(y)) continue;
            if (x == 0.0f && y == 0.0f) {  // (a group: its nodes)
                const u32 child = rd32(ctx, n + MHXX_NODE_CHILD);
                if (MhxxHeap(child) && depth < 64) stack[depth++] = {child, b.ax, b.ay};
                continue;
            }
            const float px = b.ax + x, py = b.ay + y;  // (the mark's place in the picture)
            const u32 flags = rd32(ctx, n + MHXX_NODE_FLAGS);
            moved[count++] = {n, rd32(ctx, n + MHXX_NODE_X), rd32(ctx, n + MHXX_NODE_Y), flags};
            WriteF32(ctx, n + MHXX_NODE_X, cx + (px - cx) * kx - b.ax);
            WriteF32(ctx, n + MHXX_NODE_Y, cy + (py - cy) * ky - b.ay);
            wr32(ctx, n + MHXX_NODE_FLAGS, flags | MHXX_NODE_MOVED);
        }
    }
    original(ctx);
    for (int i = 0; i < count; ++i) {
        wr32(ctx, moved[i].node + MHXX_NODE_X, moved[i].x);
        wr32(ctx, moved[i].node + MHXX_NODE_Y, moved[i].y);
        wr32(ctx, moved[i].node + MHXX_NODE_FLAGS, moved[i].flags);
    }
}

/// A unit's draws on the top screen: each in its viewport's fields `physical`, with hud0's groups of `hide` (bit i: the
/// i-th) left out of it
struct MhxxHudPass {
    s32 physical[4];
    u32 hide = 0;
};
constexpr int MHXX_HUD_PASSES = MHXX_HUD_PASSES_MAX;
u32 mhxx_hud0_nodes[MHXX_HUD0_GROUPS];  // (the unit being drawn's groups, for MhxxHudHideGroups)
int mhxx_hud0_count = 0;

/// hud0's groups of `hide` hidden (their flags' bit 0 cleared), and shown again as they were (`was`): around a draw
void MhxxHudHideGroups(RCtx* ctx, u32 hide, u32 (&was)[MHXX_HUD0_GROUPS]) {
    for (int i = 0; i < mhxx_hud0_count; ++i) {
        const u32 f = rd32(ctx, mhxx_hud0_nodes[i] + MHXX_NODE_FLAGS);
        was[i] = f;
        if ((hide >> i) & 1) wr32(ctx, mhxx_hud0_nodes[i] + MHXX_NODE_FLAGS, f & ~MHXX_NODE_SHOWN);
    }
}
void MhxxHudShowGroups(RCtx* ctx, u32 hide, const u32 (&was)[MHXX_HUD0_GROUPS]) {
    for (int i = 0; i < mhxx_hud0_count; ++i) {
        if ((hide >> i) & 1) wr32(ctx, mhxx_hud0_nodes[i] + MHXX_NODE_FLAGS, was[i]);
    }
}

/// (MhxxGuiDraw, for a top-screen unit placed as the 2D is) a quest HUD unit's draws: `base` (the 2D's place, its
/// viewport's fields) moved and sized as its part says; hud0 once per place of its parts. 0: not drawn (hidden).
int MhxxHudPasses(RCtx* ctx, u32 unit, const std::string& path, const s32 (&v)[4], u32 rows, const s32 (&base)[4],
                  MhxxHudPass (&out)[MHXX_HUD_PASSES]) {
    std::copy(std::begin(base), std::end(base), out[0].physical);
    out[0].hide = 0;
    mhxx_hud0_count = 0;
    const int unit_index = path.empty() ? -1 : MhxxHudUnitOf(path);
    int part = unit_index >= 0 ? MHXX_HUD_UNITS[unit_index].part : -3;
    std::lock_guard lock(mhxx_hud_mutex);
    const MhxxHudResearch& r = mhxx_hud_research;
    for (const auto& [name, k] : r.parts) {
        if (path.find(name) != std::string::npos) part = k;
    }
    if (!r.hide.empty() && path.find(r.hide) != std::string::npos) return 0;
    if (r.trace && path.find("GUI\\01_quest\\") != std::string::npos && mhxx_hud_traced.size() < 128 &&
        std::find(mhxx_hud_traced.begin(), mhxx_hud_traced.end(), path) == mhxx_hud_traced.end()) {
        mhxx_hud_traced.push_back(path);
        LogInfo("HUD (MHXX): frame {} the top screen's {} (part {}), drawn in {},{} - {},{} of the {} x 240 picture",
                frames, path, part, base[0], base[1], base[2], base[3], rows);
    }
    float whole[4], place[4];
    MhxxHudFromViewport(v, rows, base, whole);
    if (part == MHXX_HUD_OTHER && unit_index >= 0 && options.hud_size != 1.0f) {  // (the game's other HUD: its size)
        const float ax = whole[0] + MHXX_HUD_UNITS[unit_index].anchor[0] * (whole[2] - whole[0]) / 400.0f;
        const float ay = whole[1] + MHXX_HUD_UNITS[unit_index].anchor[1] * (whole[3] - whole[1]) / 240.0f;
        for (int i = 0; i < 4; i += 2) {
            place[i] = ax + (whole[i] - ax) * options.hud_size;
            place[i + 1] = ay + (whole[i + 1] - ay) * options.hud_size;
        }
        MhxxHudToViewport(v, rows, place, out[0].physical);
        return 1;
    }
    if (part == MHXX_HUD_MAP && MhxxLoadingUp()) {
        return 1;  // (fix1208: the map on the loading picture's parchment, where the game draws it: not the HUD's)
    }
    if (part == MHXX_HUD_MAP) {  // (the map's square where the game has it now: its group's place)
        const u32 root = rd32(ctx, unit + MHXX_GUI_INSTANCE);
        const u32 top = MhxxHeap(root) ? rd32(ctx, root + MHXX_NODE_CHILD) : 0;
        const float x = MhxxHeap(top) ? ReadF32(ctx, top + MHXX_NODE_X) : 0.0f;
        const float y = MhxxHeap(top) ? ReadF32(ctx, top + MHXX_NODE_Y) : 0.0f;
        if (x > 0.0f && x < 400.0f && y > 0.0f && y < 240.0f) {
            mhxx_map_x.store(x, std::memory_order_relaxed), mhxx_map_y.store(y, std::memory_order_relaxed);
        }
    }
    if (part == MHXX_HUD_SPLIT) {
        // hud0: its groups by part; one draw for each place its parts have (all four together while they are placed alike)
        int group_part[MHXX_HUD0_GROUPS];
        mhxx_hud0_count = r.split ? MhxxHud0Groups(ctx, unit, mhxx_hud0_nodes, group_part) : 0;
        if (mhxx_hud0_count == 0) {  // (no tree as expected, or the research's "split 0": the whole unit, the bars')
            part = MHXX_HUD_BARS;
        } else {
            constexpr int SPLIT[] = {MHXX_HUD_CLOCK, MHXX_HUD_BARS, MHXX_HUD_SHARPNESS, MHXX_HUD_PARTY};
            const u32 all = mhxx_hud0_count >= 32 ? ~0u : (1u << mhxx_hud0_count) - 1u;
            u32 hidden = r.nodes, orphans = 0;
            for (int i = 0; i < mhxx_hud0_count; ++i) {
                const int k = group_part[i];
                if (k >= 0 && k < HUD_PART_COUNT) {
                    mhxx_hud_drawn[k].store(frames, std::memory_order_relaxed);
                    if (options.hud_hidden[k]) hidden |= 1u << i;
                } else {
                    orphans |= 1u << i;  // (a group of no part: with the first draw)
                }
            }
            float placed[HUD_PART_COUNT][4];
            bool done[HUD_PART_COUNT] = {};
            for (const int k : SPLIT) MhxxHudRect(k, rows, whole, placed[k], nullptr, nullptr);
            int count = 0;
            for (const int k : SPLIT) {
                if (done[k] || options.hud_hidden[k] || count >= MHXX_HUD_PASSES) continue;
                u32 shown = 0;  // (the groups drawn at this place: of every part placed alike)
                for (const int j : SPLIT) {
                    if (done[j] || options.hud_hidden[j] || !std::equal(placed[k], placed[k] + 4, placed[j])) continue;
                    done[j] = true;
                    for (int i = 0; i < mhxx_hud0_count; ++i) {
                        if (group_part[i] == j) shown |= 1u << i;
                    }
                }
                if (shown == 0) continue;
                MhxxHudToViewport(v, rows, placed[k], out[count].physical);
                out[count].hide = (all & ~shown & ~(count == 0 ? orphans : 0u)) | hidden;
                ++count;
            }
            return count;
        }
    }
    if (part < 0 || part >= HUD_PART_COUNT) return 1;
    mhxx_hud_drawn[part].store(frames, std::memory_order_relaxed);
    if (options.hud_hidden[part]) return 0;
    MhxxHudRect(part, rows, whole, place, nullptr, nullptr);
    MhxxHudToViewport(v, rows, place, out[0].physical);
    return 1;
}

/// (MhxxGuiDraw) MhxxHudPasses' draws as arrays: each one's viewport and the hud0 groups it leaves out
int MhxxHudDraws(RCtx* ctx, u32 unit, const std::string& path, const s32 (&v)[4], u32 rows, const s32 (&base)[4],
                 s32 (&physical)[MHXX_HUD_PASSES_MAX][4], u32 (&hide)[MHXX_HUD_PASSES_MAX]) {
    MhxxHudPass passes[MHXX_HUD_PASSES];
    const int count = MhxxHudPasses(ctx, unit, path, v, rows, base, passes);
    for (int i = 0; i < count; ++i) {
        std::copy(std::begin(passes[i].physical), std::end(passes[i].physical), physical[i]);
        hide[i] = passes[i].hide;
    }
    return count;
}

/// CurrentGameState's part (the app's thread): each part where it is drawn (or would be), for the layout editor, and the
/// item bar's touch box where the bar is drawn (the app's item bar zone, its arrows and the quick items follow it).
void MhxxHudState(GameState& s) {
    if (mhxx_wide == nullptr) return;
    const bool wide = options.widescreen > 0.0f;
    const u32 rows = wide && WideRows() ? WideRows() : TOP_ROWS;
    const s32 v[4] = {0, 0, static_cast<s32>(LCD_COLUMNS), static_cast<s32>(rows)};
    s32 p[4] = {0, 0, static_cast<s32>(LCD_COLUMNS), static_cast<s32>(TOP_ROWS)};
    if (wide) MhxxGuiPhysical(v, rows, p);
    float whole[4];
    std::lock_guard lock(mhxx_hud_mutex);
    MhxxHudFromViewport(v, rows, p, whole);
    const float width = static_cast<float>(rows);
    s.top_width = static_cast<int>(rows);
    const bool quest = s.place == GameState::PLACE_QUEST;
    for (int k = 0; k < HUD_PART_COUNT; ++k) {
        GameState::HudPart& out = s.hud[k];
        // (the map: the touch screen's Map panel while the player's panels have it, which the single screen shows there)
        const bool panel = k == MHXX_HUD_MAP && s.map_shown == 1 && options.single_screen;
        float box[4];
        MhxxHudBox(k, box, panel);
        if (!(box[2] > box[0])) {
            out.absent = 1;  // (no such part in these games' top-screen HUD: the editor doesn't offer it)
            continue;
        }
        const u64 at = mhxx_hud_drawn[k].load(std::memory_order_relaxed);
        out.seen = at != 0 ? 1 : 0;
        out.hidden = options.hud_hidden[k] ? 1 : 0;
        out.shown = quest && !out.hidden && at != 0 && frames - at <= MHXX_HUD_SHOWN_FRAMES ? 1 : 0;
        if (panel) out.seen = 1, out.shown = quest && !out.hidden && s.menu == 0 ? 1 : 0;
        out.offset[0] = options.hud_dx[k], out.offset[1] = options.hud_dy[k];
        float place[4], anchor[2];
        MhxxHudRect(k, rows, whole, place, &out.scale, anchor);
        const float sx = (place[2] - place[0]) / 400.0f, sy = (place[3] - place[1]) / 240.0f;
        out.rect[0] = (place[0] + box[0] * sx) / width;
        out.rect[1] = (place[1] + box[1] * sy) / LCD_COLUMNS;
        out.rect[2] = (place[0] + box[2] * sx) / width;
        out.rect[3] = (place[1] + box[3] * sy) / LCD_COLUMNS;
        out.anchor[0] = anchor[0] / width, out.anchor[1] = anchor[1] / LCD_COLUMNS;
        if (k == MHXX_HUD_ITEMS && s.item_bar_shown == 1) {
            // (the bar's touch box, GameState::item_bar's fractions of the console's 400 x 240, where the part is drawn)
            float b[4];
            std::copy(s.item_bar, s.item_bar + 4, b);
            s.item_bar[0] = std::clamp((place[0] + b[0] * 400.0f * sx) / width, 0.0f, 1.0f);
            s.item_bar[1] = std::clamp((place[1] + b[1] * 240.0f * sy) / LCD_COLUMNS, 0.0f, 1.0f);
            s.item_bar[2] = std::clamp((place[0] + b[2] * 400.0f * sx) / width, 0.0f, 1.0f);
            s.item_bar[3] = std::clamp((place[1] + b[3] * 240.0f * sy) / LCD_COLUMNS, 0.0f, 1.0f);
            if (options.hud_hidden[k]) s.item_bar_shown = 0;  // (hidden: no bar to tap)
        }
    }
}

/// (research, mhxx_hud = trace 1) once a frame (MhxxUpdateRegion): the app's view of the parts and of the item bar's touch
/// box, as CurrentGameState gives it, logged as it changes (the runner has no app to ask for it)
void MhxxHudFrame() {
    if (!mhxx_hud_research.trace || frames % 15 != 0) return;
    static std::string logged;
    const GameState s = CurrentGameState();
    std::string line = fmt::format("HUD (MHXX): the app's view, picture {} wide:", s.top_width);
    for (int k = 0; k < HUD_PART_COUNT; ++k) {
        const GameState::HudPart& p = s.hud[k];
        if (p.absent) continue;
        line += fmt::format(" {} {}{} {:.3f},{:.3f},{:.3f},{:.3f} x{:.2f};", HudPartKey(k), p.shown, p.hidden ? " hidden" : "",
                            p.rect[0], p.rect[1], p.rect[2], p.rect[3], p.scale);
    }
    line += fmt::format(" item bar {} {:.3f},{:.3f},{:.3f},{:.3f}", s.item_bar_shown, s.item_bar[0], s.item_bar[1],
                        s.item_bar[2], s.item_bar[3]);
    if (line != logged) {
        logged = line;
        LogInfo("{} (frame {})", line, frames);
    }
}

void MhxxHudInstall(std::vector<std::string>& log) {
    std::lock_guard lock(mhxx_hud_mutex);
    for (std::atomic<u64>& a : mhxx_hud_drawn) a.store(0, std::memory_order_relaxed);
    mhxx_hud_traced.clear();
    mhxx_hud0_traced = 0;
    if (const char* env = std::getenv("MHXX_HUD")) {
        for (const std::string& c : MhxxOneSplit(env, ';')) MhxxHudCommand(c);
    }
    if (mhxx_wide != nullptr) {
        log.push_back(fmt::format("HUD (MHXX): its parts placed (edges {}, size {:.0f} %{})", options.hud_edges ? "on" : "off",
                                  options.hud_size * 100.0f, options.hud_touch ? ", the touch arrangement" : ""));
    }
}
