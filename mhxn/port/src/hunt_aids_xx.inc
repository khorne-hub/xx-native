// MHXX's and Generations' addresses and fields for the hunting aids (hunt_aids.cpp; docs/research/mhxx-aids.md): XX
// v1.4 (and its Spanish patch, v1.4's addresses), XX v1.0 and Generations USA v1.0. These games' own: plain numbers,
// never GameAddr (an .inc, as hunt_aids_mh3u.inc: tests/test_port_addresses.py is about MH4U's addresses).
#pragma once

#include <cstdint>

namespace Port::HuntAids::xx {

// ("By hit", the app's colour of each number) the hit steps of the hunters' own hits: the hit dispatch (XX v1.4
// 0x00a02c80, the MHGU port's 0x370968: the attack's +0x6d picks the step) runs one per hit, and each step works the hit
// out and hands its total to the part damage, uEnemy::addPartDamage(monster, part, total, ?) (XX v1.4 0x008bb2f4,
// MHGU's 0x29d6f8), once. At that call, by its return address: the raw part in a VFP register, the element's in
// another (callee-saved), and on the step's own frame (the hook's sp) the hit zone's factor (the zone / 100, as the
// step's zone function wrote it: 0x00a04e7c for a cut or an impact, which takes the better of the part's two) and the
// critical multiplier (the affinity roll 0x00a04158's out: 1.25 a critical hit, 0.75 a feeble one), and the place the
// hit landed (the step's r3 as its prologue pushed it). The attack is the step's r4 (+0x48 its elements, the MHGU
// port's bits; +0x3a 0x1d fixed damage). Other attackers (the Palicoes, monsters, the generic step) are not read: their
// drops come plain.
struct HitPath {
    std::uint32_t ret;           // the part damage's return address in the step
    std::int8_t raw, elem;       // s<n>: the raw part, the element's
    std::uint16_t zone, crit, place;  // the step's frame: f32 zone factor, f32 critical multiplier, vec3* the place
};

struct Table {
    const char* name;
    std::uint32_t senemy;         // sEnemy*: +0x14 ten slots, the quest's monsters, large and small (mhxx-bows.md)
    std::uint32_t splayer;        // sPlayer*: +0x14 the four hunters' units, by player number
    std::uint32_t sgame_control;  // sGameControl*: +0x28 this console's player number
    std::uint32_t scamera;        // sCamera* (sFestaCamera): 8 viewports, MH4U's layout (mhxx_wide.inc)
    std::uint32_t names;          // the monsters' ids and their names' rows, {u32 id, u32 row} each (the game's
    std::uint32_t name_count;     //   lookup: XX v1.4 0x0089e2ac, Generations 0x008a2d2c)
    std::uint32_t frame_counter;  // u32: the game's frame counter (port_map.txt's FRAME_COUNTER; the trace's fN)
    std::uint32_t language;       // u8 of sGameControl: the texts' language (1 eng .. 5 ita); 0: none (XX: its own)
        // ("By hit") the part damage (the hook point uEnemy::addPartDamage) and the two hit steps whose hits it reads
    std::uint32_t part_damage;
    HitPath weapon, shell;
    // a monster's fields
    std::uint32_t em_status;      // its status block* (the health, the mark)
    std::uint32_t em_id;          // u16: its id, em number | variant << 8 | small << 12 (the names' table's key)
    std::uint32_t em_small;       // u8: 0 a large monster (the Target Cam's own test), 1 a small one
    std::uint32_t em_part;        // u8: not 0 while it takes part in the quest (the MHGU port's map test, +0xb5f9)
    std::uint32_t em_state;       // u8: its state, 0xb and 0xe dead, 0xc with 0xff after it captured
    std::uint32_t em_no_mark;     // u32: bit 0x400, a monster the game never marks (its mark function's own test)
    std::uint32_t h_facing;       // (tests: hunt_test_near) u32 of the hunter: the way it faces (a u16 angle, toward
                                  //   (sin, cos)), and its copy at +0xc9c (mhxx_bows.inc's h_facing, h_facing_copy)
};

// XX v1.0 is v1.4's code (tools/version_map.py: config/shifts/xx10_from_xx14.txt): the same fields
// (By hit: XX v1.4's weapon step 0x00a0e0f0, its shell step 0x00a0f5cc, which the bow's arrows and the bowguns' shots
// take; XX v1.0's at version_map's addresses, the same frames)
constexpr Table XX14 = {"XX v1.4", 0x00d3a8e0, 0x00d3bca8, 0x00d3e400, 0x00d4bf1c, 0x00bf5480, 137, 0x00d4bd8c, 0,
                        0x008bb2f4, {0x00a0ed28, 16, 17, 0x38, 0x48, 0x98}, {0x00a0fdf0, 16, 20, 0x44, 0x50, 0xa0},
                        0x10a8, 0xa300, 0xa307, 0xa309, 0x6bf0, 0x1260, 0x1120};
constexpr Table XX10 = {"XX v1.0", 0x00d2caa0, 0x00d2e0f8, 0x00d30ab8, 0x00d3efa4, 0x00be8480, 137, 0x00d3edfc, 0,
                        0x008ae980, {0x00a023a4, 16, 17, 0x38, 0x48, 0x98}, {0x00a0346c, 16, 20, 0x44, 0x50, 0xa0},
                        0x10a8, 0xa300, 0xa307, 0xa309, 0x6bf0, 0x1260, 0x1120};
// Generations: its own code (its uEnemy is 0x480 bytes shorter), found the same way: the status block at +0xfac (the
// health setters, 0x008b6044), the id at +0x9e98 (the lookup 0x008e0790 is XX's 0x008de42c), the mark's test +0x1160
// (0x008af768); By hit: its dispatch 0x00a26274, the part damage 0x008bc2ec, the weapon step 0x00a30cf8 and the shell
// step 0x00a31ee0, with frames of their own
constexpr Table GEN = {"Generations v1.0", 0x00da2da8, 0x00da5588, 0x00da7f80, 0x00db7e18, 0x00c20818, 112, 0x00db7c0c,
                       0x96, 0x008bc2ec, {0x00a31734, 16, 19, 0x30, 0x3c, 0x90}, {0x00a32650, 17, 16, 0x34, 0x40, 0x90},
                       0xfac, 0x9e98, 0x9e9f, 0x9ea1, 0x6ac8, 0x1160, 0x1020};

constexpr std::uint32_t ENEMY_SLOTS = 0x14, ENEMY_SLOT_COUNT = 10;
constexpr std::uint32_t SPLAYER_UNITS = 0x14, GC_PLAYER = 0x28;
// The status block (MHGU's layout, MH4U's and MHGU's numbers): + 0x360 the health (s32) and + 0x364 its most (the
// setter XX v1.4 0x008d03e4 adds to it and clamps it to [0, most]; the damage step 0x008ba210 takes the hits' total
// off it), + 0x1c4 the mark's timer (f32): the game's mark (0x008ae194: a paintball, the Autotracker) sets 36000 unless
// em_no_mark, the monster's step takes the frame's time off it (0x008b1f78), and the maps show a large monster while it
// is above 0 (0x008f1f08)
constexpr std::uint32_t ST_HEALTH = 0x360, ST_MARK = 0x1c4;
constexpr std::uint32_t ST_PLACE = 0x40;  // vec3 of the status block: the monster's place, the game's own (its virtual
                                          //   for a monster's place reads it: XX +0x468 of the vtable, mhxx-camera.md)
constexpr std::uint32_t C_AREA = 0xcf4;       // u8 of a character (a monster, a hunter): the area of the map it is in
constexpr std::uint32_t H_FACING_COPY = 0xc9c;  // (tests) u32 of the hunter: the character's own copy of the facing
constexpr std::uint32_t C_PLACE = 0x40;       // vec3 of a character: its place (its feet)
constexpr std::uint32_t UNIT_CENTER = 0x170;  // vec3: the middle of the model's bounding sphere (+ 0x17c its radius),
                                              //   MH3U's: kept while the monster is drawn (0 in another area)
constexpr std::uint32_t NO_MARK_BIT = 0x400;
constexpr float PAINT_KEEP = 1200.0f;  // the timer kept on a monster (the MHGU port's: under the game's own 36000, so
constexpr float PAINT_LOW = 600.0f;
// (By hit) the attack's fields, the MHGU port's: + 0x48 the elements (0x10 fire, 0x20 water, 0x200 thunder, 0x40 ice,
// 0x80 dragon), + 0x3a its kind (0x1d fixed damage, the step's own test); a zone of 45 or more a weak point, under 25 a
// hard part (MHGU's numbers)
constexpr std::uint32_t AT_ELEMENTS = 0x48, AT_KIND = 0x3a;
constexpr std::uint8_t AT_KIND_FIXED = 0x1d;
constexpr int WEAK_ZONE = 45, HARD_ZONE = 25;    //   that turned off ours can be told from a paintball's)

}  // namespace Port::HuntAids::xx
