// MH3U's single screen (game_screen.h).
#include "game_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game_features.h"  // (MHXX's and Generations' versions: game_screen_game)
#include "hooks.h"

namespace {

bool g_on = false;
// the fade: 0 hidden .. 1 shown, toward g_want; a change of the game's must last kSettleMs to count (a menu that closes
// as the next opens doesn't blink)
float g_shown = 0.f;
bool g_want = false;
int g_place = 0;
SDL_FRect g_part{0.f, 0.f, 1.f, 1.f};  // (the part of the touch screen shown at g_place: GameState touch_menu_rect)
bool g_pending = false;
Uint64 g_pending_since = 0, g_last_ms = 0;
constexpr Uint64 kSettleMs = 60;
constexpr float kFadeMs = 130.f;
// A menu of the game's that comes and goes (the pouch full while gathering in MH3U, hiring or scouting a Felyne in MHXX: 45
// times shown and hidden in 130 game frames) is a notice the main screen shows already, not a menu to work: a show within
// kBounceMs of the last hide is a bounce, and after two in a row the touch screen is not brought over the main one until
// the menu has been gone kSteadyHideMs (fix1208 kept it shown then, over the game: still there, Discord
// 1579516336252395644, 3u-native #14). A menu that stays is shown as before, also one that bounced first and then stays
// kSteadyShowMs (the world map's cursor mode changed twice); the touch screen's own button still shows it.
constexpr Uint64 kBounceMs = 1500, kSteadyHideMs = 1000, kSteadyShowMs = 1000;
Uint64 g_hidden_at = 0, g_notice_seen = 0, g_notice_asked_since = 0;
int g_bounces = 0;
bool g_notice = false;
// (post-1.2) game_screen_take_over: the town's large screen handed the touch screen over (its time), and how long the
// game's menu may take to be asked for after it. It came after the large screen's fade out, the settle and its own fade
// in: about 300 ms with neither shown, the main screen moved meanwhile (xx-native #21, the World Map's question)
Uint64 g_take_over_at = 0;
constexpr Uint64 kTakeOverMs = 500;

}  // namespace

bool game_screen_game() {
    const unsigned long long title = content_title();
    return title == kGameScreenTitle || ((title == kTitleXX || title == kTitleGen) && game_features().single_screen);
}

void game_screen_set_on(bool on) {
    if (on != g_on) std::fprintf(stderr, "[screen] single screen %s\n", on ? "on: the touch screen over the main one while it has a menu" : "off");
    g_on = on;
    if (!on) g_shown = 0.f, g_want = g_pending = false;
}

bool game_screen_on() {
    return g_on;
}

static bool g_taps = false;  // (game_screen_taps found a menu only a finger works, the last time it was asked)

bool game_screen_shown() {
    return g_on && (g_want || g_shown > 0.f || g_taps);
}

SDL_FRect game_screen_part() {
    return g_place == 5 || g_place == 6 ? g_part : SDL_FRect{0.f, 0.f, 1.f, 1.f};
}

bool game_screen_band() {  // (the question band and the quest's map: the touch controls keep theirs over it)
    return g_on && (g_place == 5 || g_place == 6) && (g_want || g_shown > 0.f);
}

bool game_screen_talk() { return g_on && g_place == 4 && (g_want || g_shown > 0.f); }

void game_screen_take_over() { g_take_over_at = SDL_GetTicks(); }

bool game_screen_taps(const SDL_FRect& top, SDL_FRect* rect) {
    g_taps = false;
    if (!g_on || top.w <= 0 || top.h <= 0) return false;
    const Port::Hooks::GameState game = Port::Hooks::CurrentGameState();
    if (game.touch_menu != 1 || game.touch_menu_top != 1 || game.touch_menu_taps != 1) return false;
    // (the console's 400 x 240 in the middle of the main screen's picture, at its pixels' size; on a screen narrower
    // than 5:3, the Anbernic's 4:3, the 400 squeezed to its width, android_main.cpp g_top_aspect)
    const float ky = top.h / 240.f, kx = std::min(ky, top.w / 400.f), s = game.touch_menu_block[0];
    *rect = SDL_FRect{top.x + (top.w - 400.f * kx) * .5f + game.touch_menu_block[1] * kx,
                      top.y + game.touch_menu_block[2] * ky, 320.f * s * kx, 240.f * s * ky};
    g_taps = rect->w > 0 && rect->h > 0;  // (the mouse let free for it, game_screen_shown)
    return g_taps;
}

bool game_screen_view(int w, int h, const SDL_FRect& top, bool allowed, SDL_FRect* rect, float* alpha, float* dim,
                      SDL_FRect* top_out) {
    if (!g_on || w <= 0 || h <= 0) return false;
    const Uint64 now = SDL_GetTicks();
    const float dt = g_last_ms ? static_cast<float>(std::min<Uint64>(now - g_last_ms, 100)) : 0.f;
    g_last_ms = now;
    const Port::Hooks::GameState game = Port::Hooks::CurrentGameState();
    // (the game draws the menu on the top screen itself, mh3n mh3u_onescreen.cpp: nothing to bring over it)
    const bool asked = allowed && game.touch_menu == 1 && game.touch_menu_top != 1;
    if (g_notice) {  // (a menu that came and went: left out until it has been gone kSteadyHideMs)
        if (asked) {
            g_notice_seen = now;
            if (!g_notice_asked_since) g_notice_asked_since = now;
            if (now - g_notice_asked_since >= kSteadyShowMs) {
                g_notice = false, g_bounces = 0, g_hidden_at = 0, g_notice_asked_since = 0;
                std::fprintf(stderr, "[screen] the game's menu stays: a menu after all (game frame %u)\n", game.frame);
            }
        } else {
            g_notice_asked_since = 0;
            if (now - g_notice_seen >= kSteadyHideMs) {
                g_notice = false, g_bounces = 0, g_hidden_at = 0;
                std::fprintf(stderr, "[screen] the game's notice is over (game frame %u)\n", game.frame);
            }
        }
    }
    const bool menu = asked && !g_notice;
    if (g_take_over_at && now - g_take_over_at > kTakeOverMs) g_take_over_at = 0;
    if (menu && !g_want && g_take_over_at) {  // (the town's large screen handed it over: at once, already faded in)
        g_take_over_at = 0, g_pending = false, g_want = true, g_shown = 1.f, g_bounces = 0;
        std::fprintf(stderr, "[screen] the touch screen over the main one at once: the town's screen handed it over (game "
                             "frame %u)\n", game.frame);
    }
    if (menu != g_want) {
        if (!g_pending) g_pending = true, g_pending_since = now;
        if (now - g_pending_since >= kSettleMs) {
            g_pending = false;
            if (menu) g_bounces = g_hidden_at && now - g_hidden_at < kBounceMs ? g_bounces + 1 : 0;
            if (menu && g_bounces >= 2) {
                g_notice = true, g_notice_seen = now;
                std::fprintf(stderr, "[screen] the game's menu comes and goes: a notice, the touch screen not brought over the "
                                     "main one until it has been gone %llu ms\n", static_cast<unsigned long long>(kSteadyHideMs));
            } else {
                g_want = menu;
                if (!menu) g_hidden_at = now;
                std::fprintf(stderr, "[screen] the touch screen %s (game frame %u)\n",
                             menu ? "over the main one: a menu of the game's is on it" : "hidden again", game.frame);
            }
        }
    } else {
        g_pending = false;
    }
    if (g_want) {
        g_place = game.touch_menu_place;
        const float* r = game.touch_menu_rect;  // (left, top, right, bottom: fractions of the touch screen)
        g_part = r[2] > r[0] && r[3] > r[1] ? SDL_FRect{r[0], r[1], r[2] - r[0], r[3] - r[1]}
                                            : SDL_FRect{0.f, 0.f, 1.f, 1.f};
    }
    g_shown = std::clamp(g_shown + (g_want ? dt : -dt) / kFadeMs, 0.f, 1.f);
    if (g_shown <= 0.f) return false;
    const float tw = top.w > 0 ? top.w : static_cast<float>(w), th = top.h > 0 ? top.h : static_cast<float>(h);
    const float tx = top.w > 0 ? top.x : 0.f, ty = top.h > 0 ? top.y : 0.f;
    float rh, rw, x, y;
    if (g_place == 3) {
        // the game's list is on the main screen, the chosen item's details beside it, often at both its sides (the item
        // box, a shop, the supply box, the armory, the rewards; the house's box takes the main screen's left half and
        // its Store Items a list at the right): no part of it is free in every one of them, on every phone's shape. So
        // while such a menu lasts both screens are shown whole, beside each other (the touch screen at the main one's
        // right) or one above the other, as on the console: whichever shows them larger (side by side on a wide phone,
        // stacked on a 4:3 handheld)
        const float a = tw / th, tb = 4.f / 3.f;  // (the main screen's shape, wider with the wide render; the touch screen's)
        const float gap = std::min(w, h) * .01f;
        const float side = std::min(static_cast<float>(h), (w - gap) / (a + tb));
        const float stack = std::min((h - gap) * .5f, w / a);
        if (top_out != nullptr) {
            SDL_FRect main_to{};
            if (side >= stack) {
                const float x0 = (w - (a + tb) * side - gap) * .5f, y0 = (h - side) * .5f;
                main_to = SDL_FRect{x0, y0, a * side, side};
                rw = tb * side, rh = side, x = x0 + a * side + gap, y = y0;
            } else {
                const float y0 = (h - 2.f * stack - gap) * .5f;
                main_to = SDL_FRect{(w - a * stack) * .5f, y0, a * stack, stack};
                rw = tb * stack, rh = stack, x = (w - rw) * .5f, y = y0 + stack + gap;
            }
            const float k = g_shown * g_shown * (3.f - 2.f * g_shown);  // (eased)
            *top_out = SDL_FRect{tx + (main_to.x - tx) * k, ty + (main_to.y - ty) * k, tw + (main_to.w - tw) * k,
                                 th + (main_to.h - th) * k};
        } else {
            // (a caller that can't move the main screen: below it, in the middle, a third of the height)
            rh = std::max(h * .33f, std::min(th * .5f, h * .5f)), rw = rh * 4.f / 3.f;
            x = (w - rw) * .5f, y = std::min(ty + th, static_cast<float>(h)) - rh;
        }
        *dim = 0.f;
    } else if (g_place == 5) {
        // (MHXX, Generations) a question of the touch screen's help window ("Use the required materials and craft for
        // 1275z?", Yes and No) over the game's lists on the main screen: the help window and the buttons' bar alone
        // (g_part), in the middle of the main screen as a dialog, the lists a little darker behind it, at the main
        // screen's own pixels' size (the 2D's: on a screen narrower than 5:3 the console's 400 squeezed to its width).
        // The lists reach the main screen's bottom row (a quantity's box is there), so no place under them is free
        const float k = std::min(th / 240.f, tw / 400.f) * 1.1f;
        rw = 320.f * g_part.w * k, rh = 240.f * g_part.h * k;
        x = tx + (tw - rw) * .5f;
        y = ty + (th - rh) * .5f;
        *dim = .35f;
    } else if (g_place == 6) {
        // (MHXX, Generations) the quest's Map panel, while the player's touch panels keep it (so the game draws no map on
        // the main screen): its part of the touch screen (g_part) as the HUD's map, where mhxn gives the map part
        // (GameState::hud[4]: at the main screen's top right, its edge, moved, sized and hidden as the player put the
        // map in the layout editor), not darkening anything; the touch controls keep theirs over it
        const float* m = game.hud[4].rect;
        if (!(m[2] > m[0] && m[3] > m[1])) return false;
        x = tx + m[0] * tw, y = ty + m[1] * th, rw = (m[2] - m[0]) * tw, rh = (m[3] - m[1]) * th;
        *dim = 0.f;
    } else if (g_place == 4) {
        // the game's talk box is at the bottom of the main screen (its name over it: the lowest 30 %, at the left), and
        // an NPC talks there while the touch screen has the menu (the quest counter's card: "Bon voyage!"): the touch
        // screen large above that band, so both are seen; the main screen only a little darker, the talk kept readable
        const float margin = th * .01f;
        rh = std::min(th * .69f - 2.f * margin, static_cast<float>(h) * .80f);
        rw = rh * 4.f / 3.f;
        if (rw > w * .92f) rw = w * .92f, rh = rw * 3.f / 4.f;
        x = (w - rw) * .5f;
        y = ty + margin;
        *dim = .2f;
    } else if (g_place == 1 || g_place == 2) {
        // beside what the main screen shows: at its right (or left) edge, low, about two thirds of its height
        rh = std::min(th * .64f, static_cast<float>(h) * .64f);
        rw = rh * 4.f / 3.f;
        const float margin = th * .02f;
        // (a window not much wider than the main screen's 5:3, a 4:3 handheld's: the game's own list takes the other half
        // of the main screen, so the touch screen keeps to its half)
        if (rw > w * .5f - margin) rw = w * .5f - margin, rh = rw * 3.f / 4.f;
        x = g_place == 1 ? tx + tw - rw - margin : tx + margin;
        y = ty + th - rh - margin;
        *dim = 0.f;
    } else {
        // large in the middle, the main screen a little darker behind it
        rh = std::min(th * .80f, static_cast<float>(h) * .80f);
        rw = rh * 4.f / 3.f;
        if (rw > w * .92f) rw = w * .92f, rh = rw * 3.f / 4.f;
        x = (w - rw) * .5f;
        y = ty + (th - rh) * .5f;
        *dim = .45f;
    }
    const float s = .94f + .06f * g_shown;
    const float cx = x + rw * .5f, cy = y + rh * .5f;
    *rect = SDL_FRect{cx - rw * s * .5f, cy - rh * s * .5f, rw * s, rh * s};
    *alpha = g_shown;
    *dim *= g_shown;
    return true;
}
