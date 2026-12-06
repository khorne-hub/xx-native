// The MHXX app's colours, all in one place: crimson and gold, as the app's icon (res/drawable/ic_launcher_*.xml: a
// crimson field, #14050a at its corners to #74182a at its heart, a gold-rimmed crimson shield with two gold claws
// crossed on it, #e2b65c). The settings menu, the touch controls and their editor, the chat, the FPS counter, the
// notices, the town's and the weapon tree's panels, the PC's own screens: dark wine plates with a bronze rim and the
// icon's gold, the picked row lit crimson (bright on the left, deep on the right), the windows' frame a crimson line with
// a pale gold one inside it. Text is warm ivory: 15:1 on a window, 7:1 or more on the picked row. What only says
// something stays as it was everywhere: on / online green, a warning's coral, an unread mark's red (with its gold ring),
// the game's elements, rarities and sharpness, a chat channel's or a name's colour, and a player's own button pictures.
// (Some names are the MH3U's, kept so every file reads the same: SEA, TIDE, FOAM. Java has the same values:
// android/.../Look.java; and res/values/colors.xml)
#pragma once
#include "imgui.h"

namespace pal {
// c with its alpha set to a (0..255): pal::alpha(pal::PANEL, 230)
constexpr ImU32 alpha(ImU32 c, int a) { return (c & ~IM_COL32_A_MASK) | ((ImU32)a << IM_COL32_A_SHIFT); }
// its parts, for SDL's own drawing: SDL_SetRenderDrawColor(r, pal::red(c), pal::green(c), pal::blue(c), 255)
constexpr unsigned char red(ImU32 c) { return (unsigned char)((c >> IM_COL32_R_SHIFT) & 0xff); }
constexpr unsigned char green(ImU32 c) { return (unsigned char)((c >> IM_COL32_G_SHIFT) & 0xff); }
constexpr unsigned char blue(ImU32 c) { return (unsigned char)((c >> IM_COL32_B_SHIFT) & 0xff); }

// ---- the icon's own
constexpr ImU32 ABYSS = IM_COL32(20, 5, 10, 255);     // #14050a (its corners)
constexpr ImU32 SEA = IM_COL32(60, 13, 24, 255);      // #3c0d18 (between)
constexpr ImU32 TIDE = IM_COL32(116, 24, 42, 255);    // #74182a (its heart; the PC launcher's header band)
constexpr ImU32 GOLD = IM_COL32(226, 182, 92, 255);   // #e2b65c (the rim and the claws): rules, rims' inner rings, titles, studs

// ---- windows: the menu, its pop-ups and notices, the counters, the town's, the keyboard's, the PC's screens
constexpr ImU32 PANEL = IM_COL32(42, 10, 18, 255);    // #2a0a12 a window (dark wine)
constexpr ImU32 BAND = IM_COL32(68, 18, 30, 255);     // #44121e its header band; the keyboard's main keys
constexpr ImU32 POPUP = IM_COL32(51, 16, 26, 255);    // #33101a a pop-up over a window
constexpr ImU32 HELP = IM_COL32(58, 18, 28, 255);     // #3a121c a row's help, opened under it
constexpr ImU32 DIVIDER = IM_COL32(106, 42, 54, 255); // #6a2a36 the lines between a list's rows
constexpr ImU32 RULE_OUT = IM_COL32(168, 30, 46, 255);   // #a81e2e a window's frame: its outer line, crimson (MH4U: red)
constexpr ImU32 RULE_IN = IM_COL32(232, 196, 112, 255);  // #e8c470 and the thin one inside it, pale gold (MH4U: green)

// ---- plates: the touch controls, the menu's buttons, the editor's tags
constexpr ImU32 PLATE = IM_COL32(26, 6, 12, 255);       // #1a060c a control's face
constexpr ImU32 PLATE_LIT = IM_COL32(106, 26, 42, 255); // #6a1a2a held, pressed
constexpr ImU32 RIM = IM_COL32(154, 106, 52, 255);      // #9a6a34 its rim (bronze, as the MH4U's)
constexpr ImU32 FACE = IM_COL32(58, 16, 24, 255);       // #3a1018 the menu pad's keys, a d-pad's arms
constexpr ImU32 FACE_LIT = IM_COL32(138, 34, 52, 255);  // #8a2234 pressed; both of a diagonal's
constexpr ImU32 WELL = IM_COL32(18, 4, 10, 255);        // #12040a a dark well: a field to type in, a letter's disc, a switch off
constexpr ImU32 BUTTON = IM_COL32(90, 22, 36, 255);     // #5a1624 a big button on a window (the PC's screens; Java's BUTTON)
constexpr ImU32 BUTTON_LIT = IM_COL32(132, 32, 58, 255);   // #84203a under the mouse, the main one

// ---- the picked row, as the game's cursor: lit crimson, bright (left) to deep (right), a gold glow round it
constexpr ImU32 BAR_HI = IM_COL32(158, 42, 60, 255);    // #9e2a3c
constexpr ImU32 BAR_MID = IM_COL32(122, 30, 48, 255);   // #7a1e30
constexpr ImU32 BAR_LO = IM_COL32(78, 18, 32, 255);     // #4e1220
constexpr ImU32 GLOW = IM_COL32(255, 214, 110, 255);    // #ffd66e the picked one's edge and mark, a held control's ring
constexpr ImU32 FOAM = IM_COL32(251, 230, 210, 255);    // #fbe6d2 a pressed row's wash (faint), a lit tile's edge
constexpr ImU32 SWITCH_ON = IM_COL32(168, 40, 60, 255);   // #a8283c a switch's slot when on (its stud lights GLOW)
constexpr ImU32 KNOB_OFF = IM_COL32(154, 128, 134, 255);  // #9a8086 its stud when off

// ---- letters (warm ivory)
constexpr ImU32 INK = IM_COL32(244, 234, 224, 255);     // #f4eae0 text (MH4U: cream)
constexpr ImU32 INK_LIT = IM_COL32(255, 250, 244, 255); // #fffaf4 on the picked row
constexpr ImU32 INK_DIM = IM_COL32(214, 184, 176, 255); // #d6b8b0 a second line, a value, a note
constexpr ImU32 INK_FAINT = IM_COL32(168, 138, 136, 255);  // #a88a88
constexpr ImU32 INK_OFF = IM_COL32(140, 112, 116, 255); // #8c7074 greyed: does nothing now
constexpr ImU32 SILHOUETTE = IM_COL32(94, 58, 64, 255); // #5e3a40 the weapon tree's "?" icons

// ---- what says something (as the MH4U's: they read the same on any colour; the coral a shade lighter on crimson)
constexpr ImU32 WARN = IM_COL32(255, 124, 92, 255);     // #ff7c5c a warning, an error (coral)
constexpr ImU32 WARN_SOFT = IM_COL32(255, 156, 126, 255);  // #ff9c7e
constexpr ImU32 GOOD = IM_COL32(132, 204, 96, 255);     // fine (the FPS counter)
constexpr ImU32 BAD = IM_COL32(236, 84, 64, 255);       // not fine
constexpr ImU32 ONLINE = IM_COL32(132, 206, 98, 255);   // online, in a room, done
constexpr ImU32 BADGE = IM_COL32(210, 40, 36, 255);     // #d22824 an unread count's disc (a gold ring round it)
}  // namespace pal
