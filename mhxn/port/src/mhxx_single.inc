// ---- MHXX and Generations: the single screen (included by hooks.cpp in its MHXX section, inside its anonymous
// namespace, before mhxx_wide.inc, whose uGUI draw and viewport-region hooks call in here) ---------------------------
// single_screen (mh4u.ini, the app's Single-screen mode, live): while the touch screen holds a menu (the title's main
// menu, the save's choice, a quest counter's card, a yes / no question, the panels' editor...) the app shows the touch
// screen's own picture over the top screen, at a place that leaves what the top screen shows of the same menu readable
// (GameState touch_menu = 1, touch_menu_top = 0, touch_menu_place: the app's game_screen.cpp, as MH3U's places); a finger
// there is the touch screen's, as on the console, and the buttons work the menu too. While the touch screen holds only
// its panels at rest (the village's World Map, the quest's panels) nothing of it is shown: the app's touch-screen
// button brings it. No hook point of its own: the widescreen's uGUI::draw and sCamera::Viewport::updateRegion
// (docs/research/mhxx-single.md).
//
// These games draw their menus with rGUI (uFestaGUI units, docs/research/mhxx-widescreen.md); sUnit's draw loop (XX
// v1.4 0x0088f4d4) draws a unit in the pass of screen n (cDraw + 0x1bc, bits 1 to 5: 0 the top screen, 7 the touch
// screen) when its flags (cUnit + 0x0c) have bit 16 + n. The draw hook notes the units drawn in the touch screen's pass
// (its viewport is 240 x 320) and the path of the rGUI each one draws (uGUI + 0xf0, the resource's path at + 0x08: the
// game's own file names, the same in every language: "GUI\03_title\save"), and the step, once a frame, tells from them
// whether a menu is there and which.
//
// (Drawing the touch screen's units on the top screen by the game itself, as MH4U's and MH3U's single screens do, was
// tried first: given the top screen's bit, a unit is drawn there, with the touch screen's layout when its viewport is
// 240 x 320 for its draw; but its size can't be changed. Each 2D draw takes its projection from the cDraw's viewport at
// that moment (nGUI::Draw 0x00836848 and the like, besides begin's block at [cDraw + 0x400]) and the GPU's viewport
// is sent from the same fields (cDraw + 0x120 .. + 0x157, at [cDraw + 0x1d8] when bit 3 of + 0x128 is set), so a smaller
// viewport cuts the menu instead of shrinking it, and neither the projection blocks, nGUI::Draw's own move and size
// (+ 0x78 .. + 0x84: its scissors') nor the instance's root matrix ([uGUI + 0xf4] + 0x10) change where it is drawn.)

// cUnit's flags and the passes (sUnit's draw loop)
constexpr u32 MHXX_ONE_UNIT_FLAGS = 0x0c;
constexpr int MHXX_ONE_VIEW_SHIFT = 16;
constexpr u32 MHXX_ONE_CDRAW_SCREEN = 0x1bc;     // bits 1 to 5: the screen this pass draws
constexpr u32 MHXX_ONE_CDRAW_VIEWPORT = 0x12c;   // {x0, y0, x1, y1}: the touch screen's pass is 240 x 320
constexpr u32 MHXX_ONE_GUI_RESOURCE = 0xf0;      // uGUI: the rGUI it draws
constexpr u32 MHXX_ONE_RESOURCE_PATH = 0x08;     // cResource: its path
constexpr s32 MHXX_ONE_TOUCH_ROWS = 320;

// The versions' rGUI vtables (a unit's resource is told by it)
struct MhxxOneVersion {
    u64 title;
    u32 text_size;
    u32 rgui_vtable;
    // (research, "depart <quest>") sQuestSelector*, set by its constructor, and its flags byte: bit 0 a quest ordered
    // at a counter, bit 3 "Depart on Quest" (the selector's update, vtable slot 7, turns it into a request that the
    // town's walking-around update takes); the ordered quest's number is the u32 3 bytes after the flags
    u32 selector, selector_flags;
    // The help window's object (the touch screen's help line, cUIOUnderExpWindow): sUI*, its common interface unit
    // (uUICommonUtility, at sUI + `common`, its class `common_vtable`) whose objects' list (+ 0x34) holds it 4th, its
    // class, and where the interface objects' own fields start (XX 0x4c, Generations 0x44: its look's byte there)
    u32 sui, common, common_vtable, help_vtable, ui_field;
};
constexpr MhxxOneVersion MHXX_ONE_VERSIONS[] = {
    // XX v1.4
    {MHXX_PROGRAM, 0x00AF2438, 0x00cf6e24, 0x00d3d568, 0xbad, 0x00d3fd04, 0xa0, 0x00ce41f8, 0x00ceb000, 0x4c},
    // XX v1.4 with the Spanish patch (v1.4's addresses; its text runs on to the patch's own code past .text, so
    // its code size is another)
    {MHXX_PROGRAM, 0x00AF3000, 0x00cf6e24, 0x00d3d568, 0xbad, 0x00d3fd04, 0xa0, 0x00ce41f8, 0x00ceb000, 0x4c},
    // XX v1.0
    {MHXX_PROGRAM, 0x00AE5700, 0x00ce99ec, 0x00d2fbb8, 0xbad, 0x00d3288c, 0xa0, 0x00cd6dc0, 0x00cddbc8, 0x4c},
    // Generations v1.0
    {MHGEN_PROGRAM, 0x00B1EC0C, 0x00d6d414, 0x00da73e8, 0xc3d, 0x00daa54c, 0xa4, 0x00d5b57c, 0x00d61f54, 0x44},
};
const MhxxOneVersion* mhxx_one = nullptr;

// The touch screen's frame, drawn under every menu of it and at rest: its background, the tabs along its top (Help,
// Hunter Search, Menu), the help line's window near its bottom and the buttons' bar under it. Never a menu themselves.
constexpr std::string_view MHXX_ONE_FRAME[] = {
    "GUI\\02_common\\bg_down", "GUI\\02_common\\menu_bar", "GUI\\02_common\\window\\window_mainmap",
    "GUI\\02_common\\assign"};
// The panels at rest: on the touch screen while the hunter is played, never a menu (the village's World Map; in a hub
// with others, the players' list under Keyboard, Chat and Menu: as a menu it kept the touch screen over the game for the
// whole hub, the online group's run x1)
constexpr std::string_view MHXX_ONE_REST[] = {"GUI\\04_lobby\\common\\worldmap", "GUI\\04_lobby\\common\\player_down"};
// (and the quest's panels, its customizable ones: drawn while the hunter is played, not under the START menu or the
// Item Pouch, which keep only the map's)
constexpr std::string_view MHXX_ONE_REST_FOLDERS[] = {"GUI\\01_quest\\custom\\"};
// The touch screen's help window (near its bottom: its help line, or a question with Yes and No) and the buttons' bar
// under it: rows 179 to 239 of the touch screen's 240 (the window's border at 179, the bar from 225)
constexpr std::string_view MHXX_ONE_HELP = "GUI\\02_common\\window\\window_mainmap";
constexpr float MHXX_ONE_HELP_TOP = 178.0f;
// The folders whose units are menus when no rule names them (the title, the towns and their halls, the common windows
// and the panels' editor); a unit of another folder (the quest's panels, whatever else is common) is a menu only by a
// rule, so a panel not known yet never covers a hunt
constexpr std::string_view MHXX_ONE_MENU_FOLDERS[] = {"GUI\\03_title\\", "GUI\\04_lobby\\", "GUI\\05_meeting",
                                                      "GUI\\02_common\\window\\", "GUI\\02_common\\custom\\"};

/// A menu of the touch screen (a unit whose path has `menu`) and where the app shows the touch screen meanwhile
/// (game_screen.cpp's places: 0 large in the middle, 1 at the right, low, 2 at the left, low, 3 beside or below the top
/// screen, both whole, 4 above the top screen's talk box); `leave`: not shown (the touch screen keeps it, its button
/// brings it). The first rule whose menu is drawn wins; a menu no rule names is shown large in the middle.
struct MhxxOneRule {
    std::string_view menu;
    int place;
    bool leave = false;
};
constexpr MhxxOneRule MHXX_ONE_RULES[] = {
    // the START menu: its list is the top screen's (A and B work it); the touch screen's Customize Panels and Panel
    // Schemes, its buttons to them, stay
    {"GUI\\02_common\\menu\\menu_common_button_down", 0, true},
    // the save's choice: its plates, while the top screen shows the hunter and asks "Load this character?" with Yes
    // and No in its middle (at its right, low, the plates covered No: the Anbernic): both screens whole
    {"GUI\\03_title\\save", 3},
    // the title's PRESS A and its main menu: at the top screen's right, low, its "Main Menu" sign and the logo seen
    {"GUI\\03_title\\menu_down", 1},
    // the quest counters' card (the quest's details, Target, Confirm, Back): the list is the top screen's, from its left
    // to its right edge: both screens whole, beside each other or one above the other
    {"GUI\\05_meeting_p\\count\\counter_down", 3},
    // the smithies' and the armories' 3D look at the equipment chosen (zoom in and out, turn it): the lists, the
    // equipment's numbers and the materials take the top screen from edge to edge, so it stays on the touch screen
    // (its button brings it); the help band shows the questions ("Use the required materials and craft for 1275z?")
    {"GUI\\04_lobby\\shop\\shop_preview", 0, true},
    // the item box's Change Style/Arts: the styles' and the Hunter Arts' lists are the top screen's, at its right (and
    // the arts equipped at its top left); the touch screen describes the style or art chosen: at the left, low
    {"GUI\\04_lobby\\home\\item_box\\menu_style_down", 2},
    // the hunter's looks (the item box's Change Appearance; the character's creation): the clothing, hairstyle and
    // feature types, the colours and their palette are the touch screen's alone, the hunter in the top screen's middle:
    // at its right, low
    {"GUI\\02_common\\charamake\\", 1},
    // the START menu's Palicoes > Palico Status: the Palico's numbers are the top screen's, at its right; the touch
    // screen shows the Palicoes deployed (the Prowler, Palico 1 and 2, the one chosen, the mode): at the left, low
    {"GUI\\02_common\\menu\\menu_otomo_down", 2},
    // the canteen (Generations' Bistro in Bherna): the ingredients' list at the top screen's right and the two chosen
    // with the dish at its left, the meal's effects (the hunter's and the Palicoes') on the touch screen: both screens
    // whole, as on the console
    {"GUI\\04_lobby\\shop\\food_down", 3},
    // (1.2, #40) the Palico Scout (Generations' Bherna; the report's "Explorador Felyne"): the touch screen's Scouting
    // Conditions (Scout Method, Coat, Eyes, Ears, Tail, Voice) while the top screen shows the Palicoes it found, to pick
    // from at its right and in its middle: large in the middle (no rule, its folder's) it covered them. Both screens
    // whole. (Its name from the game's own files: GUI\\04_lobby\\otomo\\employ_down in arc/village/common_<lang>.arc,
    // its class cUIOOtomoEmployLow, the lower screen's of cUIOOtomoEmploy with its Appear, Ability and Employ lists)
    {"GUI\\04_lobby\\otomo\\employ_down", 3},
};

struct MhxxOneDrawn {  // a unit drawn lately in the touch screen's pass
    u32 unit;
    u32 tick;  // (the steps done when it was last drawn)
};
// The touch screen is not drawn every frame (a frame's step can see none of its units): a unit counts as drawn while it
// was drawn in the last few steps
constexpr u32 MHXX_ONE_SEEN_STEPS = 4;
struct MhxxOneName {
    u32 unit, vtable, resource;
    std::string name;
};

std::mutex mhxx_one_mutex;  // (the step and the draws run on the emulation thread, the app reads the state)
std::vector<MhxxOneDrawn> mhxx_one_drawn;
std::vector<MhxxOneDrawn> mhxx_one_top_drawn;  // (research, trace 2: the top screen's units, as the touch screen's)
std::vector<MhxxOneName> mhxx_one_names;
int mhxx_one_top_screen = -1, mhxx_one_touch_screen = -1;  // (the passes' screen numbers, seen by the draw hook)
u32 mhxx_one_tick = 0;
u32 mhxx_one_draws = 0;  // (draws since the last step: the step runs once after a frame's draws)
struct MhxxOneShared {
    int menu = -1, place = 0;
};
MhxxOneShared mhxx_one_shared;

// (research) mhxx_one = <command>: the runner's --set, MHXX_ONE at start, MHXX_ONE_LIVE=<file> lines; commands split by
// ';': "trace 0|1|2" (the touch screen's units at each change; 2 the top screen's too, and the quest ordered at a
// counter), "rule <path part> <place>|leave" (before the table's), "rule clear", "rest <part>|<part>..." (more
// panels at rest), "depart <quest>" (MhxxOneDepart), "order <quest>" (the same, ordered only: the player departs)
struct MhxxOneResearchRule {
    std::string menu;
    int place = 0;
    bool leave = false;
};
struct MhxxOneOptions {
    int trace = 0;
    std::vector<std::string> rest;
    std::vector<MhxxOneResearchRule> rules;
    u32 depart = 0;  // "depart <quest>": order that quest and depart, at the next step in a town (0: none)
    bool order_only = false;  // ("order <quest>": ordered as the counter's accept leaves it, the Departure Gate the player's)
};
MhxxOneOptions mhxx_one_options;

std::vector<std::string> MhxxOneSplit(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (const char c : s) {
        if (c == sep) {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool MhxxOneCommand(const std::string& command) {
    std::istringstream in(command);
    std::string what;
    in >> what;
    MhxxOneOptions& o = mhxx_one_options;
    if (what == "trace") {
        int on = 1;
        in >> on;
        o.trace = on;
    } else if (what == "rule") {
        MhxxOneResearchRule r;
        std::string where;
        if (!(in >> r.menu)) return false;
        if (r.menu == "clear") {
            o.rules.clear();
        } else {
            if (!(in >> where)) return false;
            r.leave = where == "leave";
            r.place = r.leave ? 0 : std::atoi(where.c_str());
            o.rules.erase(std::remove_if(o.rules.begin(), o.rules.end(),
                                         [&r](const MhxxOneResearchRule& x) { return x.menu == r.menu; }),
                          o.rules.end());
            o.rules.insert(o.rules.begin(), r);
        }
    } else if (what == "depart" || what == "order") {
        std::string quest;
        if (!(in >> quest)) return false;
        o.depart = static_cast<u32>(std::strtoul(quest.c_str(), nullptr, 10));
        o.order_only = what == "order";
    } else if (what == "rest") {
        std::string list;
        std::getline(in, list);
        while (!list.empty() && list.front() == ' ') list.erase(0, 1);
        o.rest = MhxxOneSplit(list, '|');
    } else {
        return false;
    }
    LogInfo("one screen (MHXX): {}", command);
    return true;
}

bool MhxxOneSetOption(const std::string& key, const std::string& value) {
    if (key != "mhxx_one") return false;
    std::lock_guard lock(mhxx_one_mutex);
    bool ok = true;
    for (const std::string& c : MhxxOneSplit(value, ';')) ok = MhxxOneCommand(c) && ok;
    return ok;
}

/// (research) MHXX_ONE_LIVE=<file>: each line appended to it while the game runs is a command, read every 15 steps
void MhxxOneLive() {
    static const char* path = std::getenv("MHXX_ONE_LIVE");
    static long read = 0;
    if (path == nullptr || mhxx_one_tick % 15 != 0) return;
    std::FILE* f = std::fopen(path, "rb");
    if (f == nullptr) return;
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::string text;
    if (size > read) {
        text.resize(static_cast<std::size_t>(size - read));
        std::fseek(f, read, SEEK_SET);
        text.resize(std::fread(text.data(), 1, text.size(), f));
    }
    std::fclose(f);
    const std::size_t end = text.rfind('\n');
    if (end == std::string::npos) return;
    read += static_cast<long>(end + 1);
    for (std::string line : MhxxOneSplit(text.substr(0, end), '\n')) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty() && !MhxxOneCommand(line)) LogInfo("one screen (MHXX): not a command: {}", line);
    }
}

/// The path of the rGUI a unit draws, "" for none (kept by unit, read again when its resource changes)
const std::string& MhxxOneNameOf(RCtx* ctx, u32 unit) {
    static const std::string none;
    if (mhxx_one == nullptr) return none;
    const u32 vtable = rd32(ctx, unit);
    const u32 res = rd32(ctx, unit + MHXX_ONE_GUI_RESOURCE);
    const auto path = [ctx, res]() {
        std::string s;
        if (!DataPointer(res) || rd32(ctx, res) != mhxx_one->rgui_vtable) return s;
        for (u32 i = 0; i < 0x50; ++i) {
            const u32 c = rd8(ctx, res + MHXX_ONE_RESOURCE_PATH + i);
            if (c == 0) break;
            if (c < 0x20 || c > 0x7e) return std::string();
            s += static_cast<char>(c);
        }
        // (Generations keeps each language's in a folder of its own, "eng\GUI\03_title\save": from GUI on, as XX's)
        const std::size_t gui = s.find("GUI\\");
        return gui == std::string::npos ? s : s.substr(gui);
    };
    for (MhxxOneName& n : mhxx_one_names) {
        if (n.unit != unit) continue;
        if (n.vtable != vtable || n.resource != res) n.vtable = vtable, n.resource = res, n.name = path();
        return n.name;
    }
    if (mhxx_one_names.size() > 512) mhxx_one_names.clear();
    mhxx_one_names.push_back(MhxxOneName{unit, vtable, res, path()});
    return mhxx_one_names.back().name;
}

template <std::size_t N>
bool MhxxOneIn(const std::string& name, const std::string_view (&list)[N], bool prefix = false) {
    for (const std::string_view part : list)
        if (prefix ? name.rfind(part, 0) == 0 : name == part) return true;
    return false;
}

std::string mhxx_one_logged;

/// Whether the touch screen's help window asks a question (Yes and No) now: its object's look, the byte at its fields'
/// start (cUIOUnderExpWindow's set, XX v1.4 0x005e7c38: the low four bits pick the window's sequence, bit 4 its
/// choice, Yes and No with their cursor; seen 0x04 under the smithy's lists, 0x14 at "Use the required materials and
/// craft for 1275z?", 0x01 under the supply box)
bool MhxxOneQuestion(RCtx* ctx) {
    const u32 sui = rd32(ctx, mhxx_one->sui);
    const u32 common = DataPointer(sui) ? rd32(ctx, sui + mhxx_one->common) : 0;
    if (!DataPointer(common) || rd32(ctx, common) != mhxx_one->common_vtable) return false;
    const u32 list = rd32(ctx, common + 0x34);
    const u32 help = DataPointer(list) ? rd32(ctx, list + 4 * 4) : 0;
    if (!DataPointer(help) || rd32(ctx, help) != mhxx_one->help_vtable) return false;
    return (rd8(ctx, help + mhxx_one->ui_field) & 0x10) != 0;
}

/// (research) "depart <quest>": in a town, the quest ordered and "Depart on Quest" chosen, as the counter's accept and
/// the departure point do (the MHGU port's quickhunt.c, the same selector): the town fades out to the quest's map. The
/// save is not changed and no fee is paid. A quest of the town the hunter is in (a village's from a village, the
/// Hub's from the Hub).
void MhxxOneDepart(RCtx* ctx) {
    MhxxOneOptions& o = mhxx_one_options;
    if (mhxx_one == nullptr) return;
    if (o.trace >= 2) {  // (research: the quest ordered at a counter, its number for "depart")
        static u32 told = ~0u;
        const u32 selector = rd32(ctx, mhxx_one->selector);
        const u32 flags = DataPointer(selector) ? selector + mhxx_one->selector_flags : 0;
        const u32 now = flags ? (static_cast<u32>(rd8(ctx, flags)) << 24 | (rd32(ctx, flags + 3) & 0xffffff)) : 0;
        if (now != told) {
            told = now;
            LogInfo("one screen (MHXX): the quest selector's flags {:02x}, quest {}", now >> 24, now & 0xffffff);
        }
    }
    if (o.depart == 0) return;
    if (Xx::State().place != GameState::PLACE_TOWN) return;
    const u32 selector = rd32(ctx, mhxx_one->selector);
    if (!DataPointer(selector)) return;
    const u32 flags = selector + mhxx_one->selector_flags;
    wr32(ctx, flags + 3, o.depart);
    wr8(ctx, flags, static_cast<u8>(rd8(ctx, flags) | 0x01 | (o.order_only ? 0x00 : 0x08)));
    LogInfo("one screen (MHXX): quest {} ordered{} (sQuestSelector {:08x})", o.depart, o.order_only ? "" : " and departing",
            selector);
    o.depart = 0;
}

/// Once a frame, after its draws: whether the touch screen holds a menu, and where the app shows it.
void MhxxOneStep(RCtx* ctx) {
    std::lock_guard lock(mhxx_one_mutex);
    ++mhxx_one_tick;
    MhxxOneLive();
    MhxxOneDepart(ctx);
    const MhxxOneOptions& o = mhxx_one_options;
    const auto old = [](const MhxxOneDrawn& d) { return d.tick + MHXX_ONE_SEEN_STEPS < mhxx_one_tick; };
    mhxx_one_drawn.erase(std::remove_if(mhxx_one_drawn.begin(), mhxx_one_drawn.end(), old), mhxx_one_drawn.end());
    mhxx_one_top_drawn.erase(std::remove_if(mhxx_one_top_drawn.begin(), mhxx_one_top_drawn.end(), old),
                             mhxx_one_top_drawn.end());
    std::vector<std::string> names;
    bool menu = false;
    for (const MhxxOneDrawn& d : mhxx_one_drawn) {
        const std::string& name = MhxxOneNameOf(ctx, d.unit);
        names.push_back(name.empty() ? fmt::format("?{:08x}", rd32(ctx, d.unit)) : name);
        if (name.empty() || MhxxOneIn(name, MHXX_ONE_FRAME) || MhxxOneIn(name, MHXX_ONE_REST)) continue;
        bool rest = false;
        for (const std::string& part : o.rest) rest |= name.find(part) != std::string::npos;
        if (!rest && MhxxOneIn(name, MHXX_ONE_MENU_FOLDERS, true)) menu = true;
    }
    // the menu's rule: the first (the research ones, then the table's) whose menu is drawn
    int place = 0;
    bool leave = false, ruled = false;
    for (const MhxxOneResearchRule& r : o.rules) {
        for (const std::string& n : names) {
            if (!ruled && n.find(r.menu) != std::string::npos) place = r.place, leave = r.leave, ruled = true;
        }
    }
    for (const MhxxOneRule& r : MHXX_ONE_RULES) {
        for (const std::string& n : names) {
            if (!ruled && n.find(r.menu) != std::string::npos) place = r.place, leave = r.leave, ruled = true;
        }
    }
    if (ruled && !leave) menu = true;  // (a rule names a unit of a folder of panels: a menu all the same)
    // The question (place 5): no menu of the touch screen's own to show, but its help window asks a question with Yes
    // and No ("Use the required materials and craft for 1275z?", "Trade this item for Scraps?", "Equip now?") over a
    // menu of the top screen's: the help window and the buttons' bar under it alone are shown, in the middle of the top
    // screen. (Its help line alone isn't: the top screen's lists and their quantities reach its bottom row.)
    bool band = false;
    if (!(menu && !leave)) {
        bool help = false, at_rest = false;
        for (const std::string& n : names) {
            help |= n == MHXX_ONE_HELP;
            at_rest |= MhxxOneIn(n, MHXX_ONE_REST) || MhxxOneIn(n, MHXX_ONE_REST_FOLDERS, true);
        }
        band = help && !at_rest && MhxxOneQuestion(ctx);
        if (band) place = 5;
    }
    const bool can = mhxx_one != nullptr && mhxx_one_touch_screen >= 0;
    mhxx_one_shared.menu = can ? ((menu && !leave) || band ? 1 : 0) : -1;
    mhxx_one_shared.place = place;
    if (o.trace || options.trace_state) {
        std::sort(names.begin(), names.end());
        std::string line;
        for (const std::string& n : names) line += " " + n;
        if (o.trace >= 2) {  // (the top screen's units too)
            std::vector<std::string> top;
            for (const MhxxOneDrawn& d : mhxx_one_top_drawn) {
                const std::string& name = MhxxOneNameOf(ctx, d.unit);
                top.push_back(name.empty() ? fmt::format("?{:08x}", rd32(ctx, d.unit)) : name);
            }
            std::sort(top.begin(), top.end());
            top.erase(std::unique(top.begin(), top.end()), top.end());
            line += " | top:";
            for (const std::string& n : top) line += " " + n;
        }
        line = fmt::format("{}{}", mhxx_one_shared.menu == 1 ? fmt::format("a menu, place {}:", place)
                                                             : std::string(leave ? "a menu left on it:" : "at rest:"),
                           line);
        if (line != mhxx_one_logged) {
            mhxx_one_logged = line;
            LogInfo("one screen (MHXX): step {} (the touch screen, screen {}): {}", mhxx_one_tick, mhxx_one_touch_screen,
                    line);
        }
    }
}

/// (sCamera::Viewport::updateRegion's hook, each viewport once a frame) the step, once a frame: at the update of the
/// first viewport (sCamera's lowest), after the frame's draws
u32 mhxx_one_first_viewport = 0;
void MhxxOneTick(RCtx* ctx, u32 viewport) {
    if (mhxx_one_first_viewport == 0 || viewport < mhxx_one_first_viewport) mhxx_one_first_viewport = viewport;
    if (viewport != mhxx_one_first_viewport || mhxx_one_draws == 0) return;
    mhxx_one_draws = 0;
    MhxxOneStep(ctx);
}

/// uGUI::draw's hook (MhxxGuiDraw, first): notes a unit drawn in the touch screen's pass. Draws nothing itself.
void MhxxOneGuiDraw(RCtx* ctx) {
    const u32 unit = ctx->r[0];
    const u32 cdraw = ctx->r[1];
    if (mhxx_one == nullptr || cdraw == 0) return;
    const u32 vp = cdraw + MHXX_ONE_CDRAW_VIEWPORT;
    const s32 cols = static_cast<s32>(rd32(ctx, vp + 8)) - static_cast<s32>(rd32(ctx, vp));
    const s32 rows = static_cast<s32>(rd32(ctx, vp + 12)) - static_cast<s32>(rd32(ctx, vp + 4));
    const int screen = static_cast<int>((rd32(ctx, cdraw + MHXX_ONE_CDRAW_SCREEN) >> 1) & 0x1f);
    if (cols != static_cast<s32>(LCD_COLUMNS)) return;  // (a sub-view's)
    ++mhxx_one_draws;
    if (rows != MHXX_ONE_TOUCH_ROWS) {
        mhxx_one_top_screen = screen;
        if (mhxx_one_options.trace >= 2) {  // (research: the top screen's units, for the trace)
            std::lock_guard lock(mhxx_one_mutex);
            for (MhxxOneDrawn& d : mhxx_one_top_drawn) {
                if (d.unit == unit) {
                    d.tick = mhxx_one_tick;
                    return;
                }
            }
            if (mhxx_one_top_drawn.size() < 256) mhxx_one_top_drawn.push_back({unit, mhxx_one_tick});
        }
        return;
    }
    mhxx_one_touch_screen = screen;
    // (drawn on both screens, as the top screen's: not the touch screen's own)
    if (mhxx_one_top_screen >= 0 && mhxx_one_top_screen != screen &&
        ((rd32(ctx, unit + MHXX_ONE_UNIT_FLAGS) >> (MHXX_ONE_VIEW_SHIFT + mhxx_one_top_screen)) & 1) != 0) {
        return;
    }
    std::lock_guard lock(mhxx_one_mutex);
    for (MhxxOneDrawn& d : mhxx_one_drawn) {
        if (d.unit == unit) {
            d.tick = mhxx_one_tick;
            return;
        }
    }
    if (mhxx_one_drawn.size() < 256) mhxx_one_drawn.push_back({unit, mhxx_one_tick});
}

/// GameState's single-screen fields (CurrentGameState, any thread): the touch screen's menu, shown by the app as the
/// touch screen's picture (touch_menu_top 0) at its place, while single_screen is on
void MhxxOneState(GameState& s) {
    if (mhxx_one == nullptr) return;
    std::lock_guard lock(mhxx_one_mutex);
    s.touch_menu = options.single_screen ? mhxx_one_shared.menu : -1;
    s.touch_menu_top = 0;
    s.touch_menu_taps = 0;
    s.touch_menu_place = mhxx_one_shared.place;
    // (the part of the touch screen the app shows: the help band's rows, or all of it)
    const bool band = mhxx_one_shared.menu == 1 && mhxx_one_shared.place == 5;
    s.touch_menu_rect[0] = 0.0f;
    s.touch_menu_rect[1] = band ? MHXX_ONE_HELP_TOP / 240.0f : 0.0f;
    s.touch_menu_rect[2] = 1.0f;
    s.touch_menu_rect[3] = 1.0f;
    // The quest's Map panel (the player's panels keep it, so the game draws no map on the top screen): its part of the
    // touch screen over the main one as the HUD's map (place 6: at the map part's place, GameState::hud, which
    // mhxx_hud.inc gives the panel's shape; moved, sized and hidden as the map, the app's map button too), while the
    // hunter is played and no menu is on the touch screen. A finger on it is the touch screen's (the panel's own taps).
    constexpr int MAP_PART = 4;  // (Hooks::HudPartKey's order: the area's map)
    if (options.single_screen && s.touch_menu != 1 && s.map_shown == 1 && s.place == GameState::PLACE_QUEST &&
        s.menu == 0 && !options.hud_hidden[MAP_PART]) {
        s.touch_menu = 1;
        s.touch_menu_place = 6;
        for (int i = 0; i < 4; ++i) s.touch_menu_rect[i] = s.map_rect[i];
    }
}

/// InstallMhxx's part: this library's version (its rGUI's class), the research options from MHXX_ONE.
void MhxxOneInstall(const RCodeInfo& info, std::vector<std::string>& log) {
    std::lock_guard lock(mhxx_one_mutex);
    mhxx_one = nullptr;
    for (const MhxxOneVersion& v : MHXX_ONE_VERSIONS)
        if (v.title == info.title_id && v.text_size == info.text_size) mhxx_one = &v;
    mhxx_one_names.clear();
    mhxx_one_drawn.clear();
    mhxx_one_top_drawn.clear();
    mhxx_one_shared = MhxxOneShared{};
    mhxx_one_top_screen = mhxx_one_touch_screen = -1;
    mhxx_one_first_viewport = 0;
    if (const char* env = std::getenv("MHXX_ONE")) {
        for (const std::string& c : MhxxOneSplit(env, ';')) MhxxOneCommand(c);
    }
    log.push_back(mhxx_one ? std::string("one screen (MHXX): the touch screen's menus over the top one (single_screen)")
                           : std::string("one screen (MHXX): not for this version"));
}
