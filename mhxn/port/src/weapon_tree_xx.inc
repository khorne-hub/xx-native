// The weapon tree on MHXX (v1.4 and v1.0) and MH Generations (USA v1.0): included by weapon_tree.cpp, inside its
// anonymous namespace. Their own addresses, plain numbers (an .inc, as weapon_tree_mh3u.inc: tests/test_port_addresses.py
// is about MH4U's). docs/research/mhxx-tree.md has how each was found.
//
// The tables are the game's files, as the MHGU port reads its own (MHGU_PC runtime/weapon_tree_ui.cpp: the same engine,
// the same records): MHXX keeps them as files of its RomFS, table/... (the update's first: the community translations
// put their texts there), and the platform's reader (platform/weapon_names.cpp, SetXxFiles) hands them over. One set a
// class NN (00 the great sword .. 14 the charge blade, no 05), each a float version, a u32 count, then its records:
// - weaponNNBaseData.wNNd, a record a base (a weapon's line of levels; its id the record's index): +11 its rarity - 1,
//   +12 its price u32 (forging costs 3/2 of it, upgrading into it the price, a level L the price x L, from the level at
//   +16 on the price x (L + 9)), +17 the element (0 none, 1 fire, 2 water, 3 thunder, 4 dragon, 5 ice, 6 poison, 7
//   paralysis, 8 sleep, 9 blast; not the bowguns'), +18 the dual blades' second; its last 10 bytes five (level, base)
//   pairs: at that level it upgrades into that base's level 1. 32 bytes (the bowguns), 33 or 34 (a phial, shells, a
//   kinsect), always the same at the start and at the end.
// - weaponNNLevelData.wNNd, a record a (base, level): +4 base, +5 level; a melee weapon's sharpness row +6 (shown up to
//   150 + 25 x the byte +7), attack u16 +8, defense +10, affinity s8 +11, element value +12 (the dual blades' second
//   +14), slots its last byte; a bow's attack +6, defense +8, affinity +9, element +10, slots +12; a bowgun's attack +6,
//   defense +8, affinity +9, slots +10. As the game shows them (these games show the true values).
// - weaponCreateWNN.wcd (38 bytes): u16 kind (1 the ordinary row), u16 base, u16, eight (u16 item, u8 count, u8 flag)
//   from +6, the first five the materials (Generations' 36: u16 base, u16 kind, the materials from +4); weaponProcessWNN.wpd (32 bytes): u16 base, u16 level, four (u16 item, u8
//   count) from +4, a material category u16 and its value u16 at +16 (the Smithy's "Ore value 4").
// - weaponNNMsgData.wNNm: a u32 a base, its first text / 6 in weaponNNMsgData_<lang>.gmd, whose six texts a base are its
//   name and description, its final level's name and description, and two more. The items' names:
//   itemData_<lang>.gmd (two texts an item), the categories': itemCategoryTypeData_<lang>.gmd.
// - kireajiData.kad: the sharpness rows, seven u16 each, where each colour ends (red .. purple; Generations' six, no
//   purple).
// Generations' base records lack the byte XX added at +10 (ParseClass's `gen`), and it has four texts a base.
// Checked on XX v1.4's files against the Smithy's own screens (mhxx-tree.md): Petrified Blade forged for 1275z (850 x
// 3/2) with attack 60 at level 1, Iron Sword 1500z, Bone Cleaver 1650z.
//
// The game's state, read once a frame (no hook point): the Smithy is uUIBlackSmith, a unit made as its menu opens and
// gone when it closes, found on sUnit's lines (XX's units: +0x0c the flags, +0x14 the next one on the line); what it
// shows now is a cFestaEquip in it, the equipment box sEquipBox's cFestaEquips from +0x14. A cFestaEquip: +0x04 u16
// the kind (bits 0..4: 7 the great sword .. 21 the charge blade, the tables' class + 7), the level - 1 (bits 5..11) and a
// flag (bit 15), +0x06 u16 the base.
namespace xx_tree {

struct Addresses {
    u32 sunit;          // sUnit*: +0x614 the lines' count, a line's first unit at +0x20 + 0x18 * line
    u32 vt_smithy;      // uUIBlackSmith's vtable (XX: roVillage's, at its slot)
    u32 vt_equip;       // cFestaEquip's
    u32 equip_box;      // sEquipBox*
    u32 box_count;      // its first array's cFestaEquips (the hunter's box)
    u32 equip_size;     // a cFestaEquip's size
    u32 smithy_state;   // u8 of uUIBlackSmith: the step its menu is at
    u32 smithy_shown;   // cFestaEquip of uUIBlackSmith: the equipment it shows now
    u32 splayer;        // sPlayer*
    u32 worn;           // cFestaEquip of sPlayer: the weapon worn (0: not known)
    u32 game_control;   // sGameControl* (Generations: the texts' language at +0x96)
    u32 sui, sui_facility;  // sUI*, and where it keeps the facility's interface unit (0: not known; sUnit's lines)
    u32 equip_level;    // a cFestaEquip's u8 with its level - 1 (Generations'), 0: in the kind's bits 5..11 (XX's)
};
// (seen in the runner, mhxx-tree.md: the Smithy at [sUI] + 0xb4 (Generations' + 0xb8) and on sUnit's line 24, what it
// shows at +0x2068 (Generations' smaller class: +0x1244, its level a byte at +0x08), the weapon worn at sPlayer + 0x8c
// in the three)
constexpr Addresses kXx14 = {0x00d4bf74, 0x20c659e8, 0x00d18c28, 0x00d3b078, 2000, 0x2c, 0x04, 0x2068,
                             0x00d3bca8, 0x8c, 0x00d3e400, 0x00d3fd04, 0xb4, 0};
constexpr Addresses kXx10 = {0x00d3f004, 0x20c669e8, 0x00d0b58c, 0x00d2d390, 2000, 0x2c, 0x04, 0x2068,
                             0x00d2e0f8, 0x8c, 0x00d30ab8, 0x00d3288c, 0xb4, 0};
constexpr Addresses kGen = {0x00db7ea0, 0x00d45dc8, 0x00d8c998, 0x00da3cf0, 1400, 0x30, 0x04, 0x1244,
                            0x00da5588, 0x8c, 0x00da7f80, 0x00daa54c, 0xb8, 0x08};
// uUIBlackSmith's steps (+0x04, seen on XX v1.4): 1 its menu (Forge Weapons, Forge Armor, Upgrade Equipment,
// Decorations), 2 the classes, 3 Forge's list of a class (and its question), 7 Upgrade (the box's grid, sub-step 1),
// 8 closing. The menu and the classes keep the last weapon shown, so the tree is offered in 3 and 7 only (MHGU's too).
constexpr std::uint32_t kXxStates = 1u << 3 | 1u << 7;
constexpr u32 SUNIT_LINES = 0x614, LINE_FIRST = 0x20, LINE_SIZE = 0x18, UNIT_NEXT = 0x14;
constexpr u32 BOX_FIRST = 0x14;
constexpr u32 EQUIP_KIND = 0x04, EQUIP_BASE = 0x06;
constexpr u32 GEN_LANGUAGE = 0x96;  // s8 of sGameControl: 1 eng, 2 fre, 3 spa, 4 ger, 5 ita (hooks.cpp's)

const Addresses* A = nullptr;
int version = 0;  // (SetXx: 1 XX v1.4, 2 XX v1.0, 3 Generations)
bool spanish_patch = false;  // (SetXx: XX v1.4 with the community Spanish patch, SpanishPatchText)

constexpr int kTableClasses = 15;  // (00 .. 14, no 05)

// The tables' class (0 the great sword .. 14, no 5) as the port's equipment type (MH4U's 7 .. 20: weapon_tree.h), and
// back. The tables' 4 is the heavy bowgun and 6 the light one; MH4U's 11 the light one and 12 the heavy.
int TypeOf(int cls) {
    static constexpr int k[kTableClasses] = {7, 8, 9, 10, 12, -1, 11, 13, 14, 15, 16, 17, 18, 19, 20};
    return cls >= 0 && cls < kTableClasses ? k[cls] : -1;
}
int ClassOf(int type) {
    for (int c = 0; c < kTableClasses; ++c)
        if (TypeOf(c) == type) return c;
    return -1;
}

// ── the tables
struct Level {
    int attack = 0, affinity = 0, element_value = 0, element2_value = 0, slots = 0, defense = 0;
    int sharpness = -1, cut = 0;      // (melee) its sharpness row, shown up to `cut`
    weapon_tree::Recipe recipe;       // the upgrade to it (level 1: into the base, from the one before)
};
struct Base {
    bool real = false, forge = false;
    std::string name, final_name;
    int element = 0, element2 = 0;
    int rarity = 0, price = 0, change_level = 0;
    std::vector<std::pair<int, int>> kids;  // (level, base)
    std::vector<Level> levels;              // [level - 1]
    weapon_tree::Recipe create;             // forged from scratch
};
struct Tables {
    std::vector<std::vector<Base>> classes;     // by the tables' class (empty: none)
    std::vector<std::array<int, 7>> sharpness;  // kireajiData.kad
    int language = -1;
};

using Bytes = std::vector<std::uint8_t>;

u32 Le32(const Bytes& d, std::size_t at) {
    return at + 4 <= d.size() ? d[at] | d[at + 1] << 8 | d[at + 2] << 16 | static_cast<u32>(d[at + 3]) << 24 : 0;
}
int Le16(const std::uint8_t* p) {
    return p[0] | p[1] << 8;
}
// A table's records: count and size (the file's length less 8 over the count); false when it isn't one
bool Records(const Bytes& d, std::size_t* count, std::size_t* size) {
    if (d.size() < 8) return false;
    const std::size_t n = Le32(d, 4);
    if (n == 0 || n > 0x10000 || (d.size() - 8) % n != 0) return false;
    *count = n, *size = (d.size() - 8) / n;
    return true;
}
// A GMD's texts, in order (GMD\0, version 0x00010302: +0x14 the labels, +0x18 the texts, +0x1c the labels' bytes, +0x20
// the texts' bytes, +0x24 the name's length; the name and its NUL at +0x28, then the texts, UTF-8, each ended by a NUL).
// The texts start right after the name, or with labels after them (0x14 bytes a label, a table of 256 u32 buckets, the
// labels' names): the community translations change the texts and leave +0x20 as it was, so it is not used (checked
// on LbShop_EqMakeMsg_jpn, 206 labels, in XX v1.0 and both patches).
std::vector<std::string> GmdTexts(const Bytes& d) {
    std::vector<std::string> out;
    if (d.size() < 0x29 || std::memcmp(d.data(), "GMD", 4) != 0) return out;
    const u32 labels = Le32(d, 0x14), count = Le32(d, 0x18), label_bytes = Le32(d, 0x1c), bytes = Le32(d, 0x20),
              name = Le32(d, 0x24);
    if (count > 0x10000 || name > 256 || labels > 0x10000) return out;
    std::size_t p = 0x28 + name + 1;
    if (labels != 0) p += std::size_t{labels} * 0x14 + 0x400 + label_bytes;
    if (p >= d.size()) p = bytes <= d.size() ? d.size() - bytes : d.size();  // (another layout: the last +0x20 bytes)
    while (p < d.size() && out.size() < count) {
        std::size_t e = p;
        while (e < d.size() && d[e] != 0) ++e;
        out.emplace_back(reinterpret_cast<const char*>(d.data() + p), e - p);
        p = e + 1;
    }
    return out;
}
std::string Trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\r')) s.pop_back();
    return s;
}
// The community Spanish patch writes its accented letters as ASCII signs its font draws as them ("f#sil", "et~rea",
// "r=pido", "S|mbolo", "br^jula", "se`or", "&rbol", "$Qu~", "\Alto"): the app's font gets the letters themselves
void SpanishPatchText(std::string* s) {
    static constexpr struct {
        char sign;
        const char* letter;
    } kSigns[] = {// (UTF-8: o, e, a, i, u acute, n tilde, A acute, the opening question and exclamation marks)
                  {'#', "\xc3\xb3"}, {'~', "\xc3\xa9"}, {'=', "\xc3\xa1"}, {'|', "\xc3\xad"}, {'^', "\xc3\xba"},
                  {'`', "\xc3\xb1"}, {'&', "\xc3\x81"}, {'$', "\xc2\xbf"}, {'\\', "\xc2\xa1"}};
    std::string out;
    out.reserve(s->size() + 8);
    for (const char c : *s) {
        const auto* k = std::find_if(std::begin(kSigns), std::end(kSigns), [c](const auto& x) { return x.sign == c; });
        if (k != std::end(kSigns)) out += k->letter;
        else out += c;
    }
    *s = std::move(out);
}
void SpanishPatchTexts(std::vector<std::string>* texts) {
    for (std::string& s : *texts) SpanishPatchText(&s);
}

// the game's element numbers in weapon_tree::Element's (its 4 is dragon, its 5 ice)
int ElementXx(int e) {
    if (e == 4) return weapon_tree::kDragon;
    if (e == 5) return weapon_tree::kIce;
    return e >= 1 && e <= 9 ? e : weapon_tree::kElementNone;
}

// A recipe's `n` materials (u16 item, u8 count) from `at`, `step` bytes apart, named from the items' texts
void MaterialsXx(const std::uint8_t* r, int at, int n, int step, const std::vector<std::string>& items,
                 weapon_tree::Recipe* out) {
    for (int k = 0; k < n; ++k) {
        const int item = Le16(r + at + step * k), count = r[at + step * k + 2];
        if (item == 0 || count == 0) continue;
        weapon_tree::Material m;
        m.item = item, m.count = count;
        if (2 * static_cast<std::size_t>(item) < items.size()) m.name = Trim(items[2 * item]);
        out->items.push_back(m);
    }
}

// One class's tables (the files' bytes; any missing: an empty class)
// (`gen`: Generations' records, which lack the byte XX added at +10 of a base: its rarity at +10, price +11, the level of
// the price's change +15, elements +16 and +17; its create rows start with the base; four texts a base, not six)
std::vector<Base> ParseClass(int cls, const Bytes& bd, const Bytes& ld, const Bytes& cd, const Bytes& pd,
                             const Bytes& md, const std::vector<std::string>& names,
                             const std::vector<std::string>& items, const std::vector<std::string>& categories,
                             const char* value_word, bool gen) {
    std::vector<Base> bases;
    std::size_t nb, bs, nl, ls, nc = 0, cs = 0, np = 0, ps = 0, nm = 0, ms = 0;
    if (!Records(bd, &nb, &bs) || bs < (gen ? 31u : 32u) || nb > 256 || !Records(ld, &nl, &ls) || ls < 15) return bases;
    if (!Records(cd, &nc, &cs) || cs < (gen ? 24u : 26u)) nc = 0;
    if (!Records(pd, &np, &ps) || ps < 20) np = 0;
    if (!Records(md, &nm, &ms) || ms != 4) nm = 0;
    const bool bowgun = cls == 4 || cls == 6, bow = cls == 10;
    bases.resize(nb);
    for (std::size_t i = 0; i < nb; ++i) {
        const std::uint8_t* r = bd.data() + 8 + i * bs;
        const int g = gen ? 1 : 0;
        Base& b = bases[i];
        b.element = bowgun ? 0 : r[17 - g];
        b.element2 = cls == 11 ? r[18 - g] : 0;
        b.rarity = r[11 - g] + 1, b.price = static_cast<int>(Le32(bd, 8 + i * bs + 12 - g)), b.change_level = r[16 - g];
        for (int k = 0; k < 5; ++k) {
            const int lv = r[bs - 10 + 2 * k], kid = r[bs - 9 + 2 * k];
            if (kid > 0 && static_cast<std::size_t>(kid) < nb && lv > 0) b.kids.push_back({lv, kid});
        }
        const u32 m = i < nm ? Le32(md, 8 + 4 * i) : ~0u;
        const std::size_t per = gen ? 4 : 6;  // (texts a base)
        if (m < 0x4000 && per * m + 2 < names.size())
            b.name = Trim(names[per * m]), b.final_name = Trim(names[per * m + 2]);
    }
    for (std::size_t i = 0; i < nl; ++i) {
        const std::uint8_t* r = ld.data() + 8 + i * ls;
        const int base = r[4], lv = r[5];
        if (static_cast<std::size_t>(base) >= nb || lv < 1 || lv > 64) continue;
        Base& b = bases[base];
        if (static_cast<int>(b.levels.size()) < lv) b.levels.resize(lv);
        Level& l = b.levels[lv - 1];
        if (bowgun || bow) {
            l.attack = Le16(r + 6), l.defense = r[8], l.affinity = static_cast<s8>(r[9]);
            l.slots = r[bow ? 12 : 10], l.element_value = bow ? r[10] : 0;
        } else {
            l.attack = Le16(r + 8), l.affinity = static_cast<s8>(r[11]), l.element_value = r[12], l.slots = r[ls - 1];
            l.element2_value = cls == 11 && ls > 14 ? r[14] : 0;
            l.defense = r[10], l.sharpness = r[6], l.cut = 150 + 25 * r[7];
        }
        l.slots = std::min(l.slots, 3);
    }
    for (std::size_t i = 0; i < nc; ++i) {  // (the create rows: kind 1 the ordinary one)
        const std::uint8_t* r = cd.data() + 8 + i * cs;
        const std::size_t base = static_cast<std::size_t>(Le16(r + (gen ? 0 : 2)));
        if (base >= nb) continue;
        Base& b = bases[base];
        b.forge = true;
        if (Le16(r + (gen ? 2 : 0)) != 1 || !b.create.items.empty()) continue;
        MaterialsXx(r, gen ? 4 : 6, 5, 4, items, &b.create);
        b.create.zenny = b.price * 3 / 2;
    }
    for (std::size_t i = 0; i < np; ++i) {  // (the upgrade rows: to a base's level)
        const std::uint8_t* r = pd.data() + 8 + i * ps;
        const std::size_t base = static_cast<std::size_t>(Le16(r));
        const int lv = Le16(r + 2);
        if (base >= nb || lv < 1 || lv > static_cast<int>(bases[base].levels.size())) continue;
        Base& b = bases[base];
        weapon_tree::Recipe& rc = b.levels[lv - 1].recipe;
        MaterialsXx(r, 4, 4, 3, items, &rc);
        const int cat = Le16(r + 16), value = Le16(r + 18);
        if (cat > 0 && value > 0 && static_cast<std::size_t>(cat) < categories.size())
            rc.points = Trim(categories[cat]) + " (" + value_word + " " + std::to_string(value) + ")";
        rc.level = lv;
        rc.zenny = lv == 1 ? b.price : b.price * (b.change_level == 0 || lv < b.change_level ? lv : lv + 9);
    }
    for (std::size_t i = 1; i < nb; ++i) {
        Base& b = bases[i];
        b.real = !b.levels.empty() && !b.name.empty() && b.name != "(None)";
    }
    return bases;
}

std::mutex tables_mutex;
std::shared_ptr<const Tables> tables;  // (LoadXx's, under tables_mutex)

std::shared_ptr<const Tables> CurrentTables() {
    std::lock_guard lock(tables_mutex);
    return tables;
}

// ── the game's state (the emulation thread's)
u32 smithy_unit = 0;       // the Smithy's unit, as found last
u32 smithy_search_at = 0;  // (the frame its search last ran)

// A pointer to one of the game's objects: its heap or the linear heap, where these games keep their systems and units
// (xx_game.h's Guest::Heap)
bool Heap(u32 p) {
    return (p & 3) == 0 && ((p >= 0x08000000u && p < 0x10000000u) || (p >= 0x14000000u && p < 0x1c000000u) ||
                            (p >= 0x30000000u && p < 0x40000000u));
}

// The Smithy's unit, or 0 (its menu is not open): sUI's facility unit when it is the Smithy, else on sUnit's lines. Found
// once and followed while its class stays; when it is gone, looked for again every 8 frames (a few hundred units).
u32 FindSmithy(RCtx* ctx, u32 frame) {
    if (smithy_unit != 0 && rd32(ctx, smithy_unit) == A->vt_smithy) return smithy_unit;
    smithy_unit = 0;
    if (A->sui_facility != 0) {  // (sUI keeps the facility's unit: one read)
        const u32 ui = rd32(ctx, A->sui);
        const u32 unit = Heap(ui) ? rd32(ctx, ui + A->sui_facility) : 0;
        return Heap(unit) && rd32(ctx, unit) == A->vt_smithy ? (smithy_unit = unit) : 0;
    }
    if (frame - smithy_search_at < 8) return 0;
    smithy_search_at = frame;
    const u32 units = rd32(ctx, A->sunit);
    if (!Heap(units)) return 0;
    const u32 lines = std::min<u32>(rd32(ctx, units + SUNIT_LINES), 64);
    for (u32 line = 0; line < lines; ++line) {
        u32 u = rd32(ctx, units + LINE_FIRST + LINE_SIZE * line);
        for (int n = 0; Heap(u) && n < 4096; ++n, u = rd32(ctx, u + UNIT_NEXT)) {
            if (rd32(ctx, u) == A->vt_smithy) return smithy_unit = u;
        }
    }
    return 0;
}

// A cFestaEquip's weapon: its tables' class (0 .. 14, no 5), base and level; false for none or not a weapon
bool WeaponOf(RCtx* ctx, u32 eq, int* cls, int* base, int* level) {
    if (rd32(ctx, eq) != A->vt_equip) return false;
    const u32 kl = rd16(ctx, eq + EQUIP_KIND), kind = kl & 0x1f;
    const int b = static_cast<int>(rd16(ctx, eq + EQUIP_BASE));
    const int lv = static_cast<int>(A->equip_level != 0 ? rd8(ctx, eq + A->equip_level) : kl >> 5 & 0x7f) + 1;
    if (kind < 7 || kind > 21 || kind == 12 || b <= 0 || b > 255) return false;
    *cls = static_cast<int>(kind) - 7, *base = b, *level = lv;
    return true;
}

}  // namespace xx_tree
