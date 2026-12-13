// ---- MHXX and Generations: the item bar by touch, and the quick items (included by hooks.cpp in its MHXX section, inside
// its anonymous namespace, after mhxx_wide.inc, whose 2D place it uses) ----------------------------------------------
// The app's touch controls work the item bar without the d-pad (a tap on it uses the item: Y; a swipe or the arrows
// beside it turn it: ScrollItemBar; its touch area: the bar's place, GameState item_bar) and show the touch screen's Item
// Shortcuts panel on the main screen (quick_items: GameState items_slot and items_rect, the panel found by xx_game.cpp).
// docs/research/mhxx-itembar.md has every address and how each was found.
//
// The turn is the game's own step for the touch screen's Item Bar panel (cUIOCPanelItemSelector, its arrows and its
// swipe: vtable slot 32, XX v1.4 0x00664ed4): it presses the hunter's action 0x44 (the item to the right, as L+A's 0x0a)
// or 0x43 (to the left, as L+Y's 0x09) for this frame (XX v1.4 0x0025b1e0: a bit of the hunter's actions at +0x10b4)
// and plays the interface's sound 7; the hunter's item bar handler (0x002efd1c) then takes the next pouch slot that holds
// an item (0x00a5cfb0) into its selected slot (u16 at +0x2e98) and sets the bar's turn (bits 1 and 2 of +0x21b4). No L:
// L held also opens the bar the game's way and turns the camera behind the hunter. The press is made only when the
// panel itself would take a touch: the interface lets it (XX v1.4 0x00a56280 on [0x00d3b2c8]) and the hunter may pick
// an item now (its virtual at +0x224, which the handler and the panel ask), and the bar is on the screen (GameState:
// in a quest, the hunter played). The step runs once a frame from sMain::updateFrameTiming (MhxxFrameTiming), before
// the hunter's update, so no hook point of its own: any library with the frame rate's hook points has it.
struct MhxxItemsVersion {
    u64 title;
    u32 text_size;
    u32 splayer;        // [ ]: sPlayer*
    u32 local_player;   // (sPlayer): this console's hunter (sPlayer's getter, the panel's)
    u32 press_action;   // (hunter, action): the action pressed for this frame
    u32 ui_check;       // [ ]: the object the panel asks...
    u32 ui_allows;      // (it): ...whether the interface lets a panel act now (nonzero)
    u32 play_sound;     // (kind, sound): the interface's sounds (kind 0)
    u32 may_pick;       // the hunter's virtual (a byte offset in its vtable): (hunter, 1) nonzero, it may pick an item
    u32 item_slot;      // u16 of the hunter: its selected pouch slot (for the log)
    // (1.2, the item wheel) the pouch's object is ui_check's: its slots from +0x12, 4 bytes each (u16 the item, s16 how
    // many; 0x28 the bar's empty place); the next slot the bar stops on (hunter, slot, 0 to the right / 1 to the left:
    // the bar's own step's 0x00a5cfb0), the hunter's u32 whose bits 1 and 2 are the bar's turn, the pouch's slots
    u32 next_slot;
    u32 turn;
    int slots;
};
constexpr MhxxItemsVersion MHXX_ITEMS_VERSIONS[] = {
    // XX v1.4
    {MHXX_PROGRAM, 0x00AF2438, 0x00d3bca8, 0x00aefb84, 0x0025b1e0, 0x00d3b2c8, 0x00a56280, 0x00182538, 0x224, 0x2e98,
     0x00a5cfb0, 0x21b4, 50},
    // XX v1.4 with the Spanish patch (v1.4's addresses; its code size is another: its text runs on to the patch's own
    // code past .text)
    {MHXX_PROGRAM, 0x00AF3000, 0x00d3bca8, 0x00aefb84, 0x0025b1e0, 0x00d3b2c8, 0x00a56280, 0x00182538, 0x224, 0x2e98,
     0x00a5cfb0, 0x21b4, 50},
    // XX v1.0
    {MHXX_PROGRAM, 0x00AE5700, 0x00d2e0f8, 0x00ae223c, 0x0025b160, 0x00d2d640, 0x00a49780, 0x001824bc, 0x224, 0x2e98,
     0x00a504b0, 0x21b4, 50},
    // Generations v1.0
    {MHGEN_PROGRAM, 0x00B1EC0C, 0x00da5588, 0x00afeb30, 0x00283430, 0x00da4458, 0x00a79bbc, 0x0018b13c, 0x228, 0x2c30,
     0x00a81014, 0x201c, 48},
};
constexpr u32 MHXX_ACTION_ITEM_LEFT = 0x43, MHXX_ACTION_ITEM_RIGHT = 0x44;
constexpr u32 MHXX_SOUND_ITEM_TURN = 7;
const MhxxItemsVersion* mhxx_items = nullptr;
// (trace_state: the step's slot, logged once the hunter's handler has taken it, the next frame)
u32 mhxx_item_traced_hunter = 0;
int mhxx_item_traced_slot = -1;
int mhxx_item_traced_dir = 0;

/// A pointer to one of these games' objects (their heap from 0x08000000, the linear heap from 0x30000000, where they
/// keep their systems and units: xx_game.h's Guest::Heap).
bool MhxxHeap(u32 p) {
    return (p & 3) == 0 && ((p >= 0x08000000u && p < 0x10000000u) || (p >= 0x14000000u && p < 0x1c000000u) ||
                            (p >= 0x30000000u && p < 0x40000000u));
}

/// This console's hunter, when it is a hunter in a quest that may pick an item now, else 0.
u32 MhxxItemHunter(RCtx* ctx) {
    const MhxxItemsVersion& v = *mhxx_items;
    const u32 players = rd32(ctx, v.splayer);
    if (!MhxxHeap(players)) return 0;
    const u32 hunter = CallGame(ctx, v.local_player, {players});
    if (!MhxxHeap(hunter)) return 0;
    const u32 vtable = rd32(ctx, hunter);
    const u32 may_pick = vtable >= 0x00100000 ? rd32(ctx, vtable + v.may_pick) : 0;
    if (may_pick < 0x00100000 || CallGame(ctx, may_pick, {hunter, 1}) == 0) return 0;
    return hunter;
}

/// Once a frame (MhxxFrameTiming, after the limiter): one step of the item bar the app asked for (ScrollItemBar, or
/// the runner's --set item_step), if the bar is on the screen and the hunter can take it now.
void MhxxItemBarStep(RCtx* ctx) {
    if (mhxx_items == nullptr) {
        return;
    }
    if (mhxx_item_traced_hunter != 0) {  // (the last step, as the hunter's handler took it)
        const int now = static_cast<int>(rd16(ctx, mhxx_item_traced_hunter + mhxx_items->item_slot));
        LogInfo("item bar: frame {} pouch slot {} -> {} ({})", frames, mhxx_item_traced_slot, now,
                mhxx_item_traced_dir > 0 ? "right" : "left");
        mhxx_item_traced_hunter = 0;
    }
    if (item_test_steps != 0) {
        item_steps_asked += item_test_steps;
        item_steps_at = SteadyNs();
        item_test_steps = 0;
    }
    const int asked = item_steps_asked.load(std::memory_order_relaxed);
    if (asked == 0) {
        return;
    }
    const bool old = SteadyNs() - item_steps_at.load(std::memory_order_relaxed) > ITEM_STEP_KEEP;
    const MhxxItemsVersion& v = *mhxx_items;
    const bool shown = Xx::State().item_bar_shown == 1;
    const u32 check = rd32(ctx, v.ui_check);
    const bool allowed = shown && MhxxHeap(check) && CallGame(ctx, v.ui_allows, {check}) != 0;
    const u32 hunter = allowed ? MhxxItemHunter(ctx) : 0;
    if (hunter == 0) {
        if (old) {
            item_steps_asked = 0;  // (not now: dropped once it has waited a moment)
        }
        return;
    }
    const int dir = asked > 0 ? 1 : -1;
    item_steps_asked.fetch_sub(dir, std::memory_order_relaxed);
    if (options.trace_state) {
        mhxx_item_traced_hunter = hunter;
        mhxx_item_traced_slot = static_cast<int>(rd16(ctx, hunter + v.item_slot));
        mhxx_item_traced_dir = dir;
    }
    CallGame(ctx, v.press_action, {hunter, dir > 0 ? MHXX_ACTION_ITEM_RIGHT : MHXX_ACTION_ITEM_LEFT});
    CallGame(ctx, v.play_sound, {0, MHXX_SOUND_ITEM_TURN});
}

/// (1.2) Once a frame (MhxxFrameTiming, after the bar's step): the app's item wheel's (hooks.cpp WheelFrame), while the
/// bar is on the screen: the pouch read, a pick put on the bar as the bar's own step puts a turn (its slot, its turn's
/// bit, the interface's sound), under the same questions the panel and the handler ask.
void MhxxItemWheelStep(RCtx* ctx) {
    if (mhxx_items == nullptr || Xx::State().item_bar_shown != 1) return;
    const MhxxItemsVersion& v = *mhxx_items;
    const u32 players = rd32(ctx, v.splayer);
    const u32 hunter = MhxxHeap(players) ? CallGame(ctx, v.local_player, {players}) : 0;
    const u32 pouch = rd32(ctx, v.ui_check);
    if (!MhxxHeap(hunter) || !MhxxHeap(pouch)) return;
    WheelSide g;
    g.slots = v.slots, g.empty = 0x28, g.selected = static_cast<int>(rd16(ctx, hunter + v.item_slot));
    g.read = [&](int i, u16* id, s16* n) {
        *id = rd16(ctx, pouch + 0x12 + 4 * static_cast<u32>(i));
        *n = static_cast<s16>(rd16(ctx, pouch + 0x14 + 4 * static_cast<u32>(i)));
    };
    g.next = [&](int i) { return static_cast<int>(CallGame(ctx, v.next_slot, {hunter, static_cast<u32>(i), 0}) & 0xffff); };
    g.may = [&]() {
        const u32 check = rd32(ctx, v.ui_check);
        return MhxxHeap(check) && CallGame(ctx, v.ui_allows, {check}) != 0 && MhxxItemHunter(ctx) == hunter;
    };
    g.language = [&]() { return HuntAids::LanguageNow(ctx); };
    g.write = [&](int i, bool right) {
        wr16(ctx, hunter + v.item_slot, static_cast<u16>(i));
        wr32(ctx, hunter + v.turn, rd32(ctx, hunter + v.turn) | (right ? 2u : 4u));
        CallGame(ctx, v.play_sound, {0, MHXX_SOUND_ITEM_TURN});
    };
    WheelFrame(g);
}

/// CurrentGameState's part (the app's thread): whether the hooks turn the bar, and the quick items as the option says.
/// (The item bar's place in the top screen's picture, where the widescreen and the HUD's options draw it, is
/// MhxxHudState's, mhxx_hud.inc: the item bar part's place, so the app's touch box, arrows and quick items follow it.)
void MhxxItemsState(GameState& s) {
    s.item_scroll = mhxx_items != nullptr ? 1 : 0;  // (no step for this version: the app's L with Y or A)
    s.items_slot = options.quick_items ? s.touch_items_slot : -1;
    s.items_wide = options.quick_items ? s.touch_items_wide : 0;
}

void MhxxItemsInstall(const RCodeInfo& info, std::vector<std::string>& log) {
    mhxx_items = nullptr;
    mhxx_item_traced_hunter = 0;
    for (const MhxxItemsVersion& v : MHXX_ITEMS_VERSIONS) {
        if (v.title == info.title_id && v.text_size == info.text_size) {
            mhxx_items = &v;
        }
    }
    item_steps_asked = 0;
    log.push_back(mhxx_items ? "item bar: turned by touch with the game's own step (its touch panel's)"
                             : "item bar: no addresses for this version: turned by L with Y or A");
}
