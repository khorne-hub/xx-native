// The weapons' names for the weapon tree, from the game's RomFS (weapon_names.h).
#include "platform/weapon_names.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <thread>

#include "mh4n/log.h"
#include "mh4n/registry.h"
#include "mh4n/runtime.h"
#include "platform/monster_names.h"
#include "services/fs/game_romfs.h"
#include "hunt_aids.h"  // (HuntAids::IsMh3u: the game the library is)
#include "weapon_tree.h"

namespace mh4n::platform::weapon_names {

namespace {

constexpr const char* kLog = "Frontend";
// each class's message file, in equipment type order (7 ... 20)
constexpr const char* kFiles[] = {"LswordName", "SwordName", "HammerName", "LanceName", "LightName", "HeavyName",
                                  "Lsword2Name", "AxeName", "Lance2Name", "BowName", "WswordName", "Hammer2Name",
                                  "RodName", "GaxeName"};
constexpr int kFirstType = 7, kClasses = 14;
// the weapons' cells of the icon sheet's large icons, in weapon_tree_panel.h's WeaponClass order (the game's table at
// 0x00fb811b, by equipment type 7 ... 20: 55 57 59 61 63 65 56 67 62 66 58 60 68 69)
constexpr int kIconCells[kClasses] = {55, 56, 57, 58, 59, 60, 61, 62, 63, 65, 66, 67, 68, 69};
constexpr int kIconSide = 96;  // a cell as the app gets it (the sheet's 24 pixels, each made 4 x 4)
// MH3U's: the weapons' cells of its icon sheet, in the same order (-1: the two classes it doesn't have). The game's own
// table at 0x00392424 (MH3U's code), by its class 0 ... 12 (weapon_tree_mh3u.inc's): 72 71 75 74 78 77 76 73 79 82 83
// 80 81 (77: the class 5 it doesn't use); the function just before it, at 0x0039237c, turns a cell's number into its
// place on the sheet.
constexpr int kMh3uIconCells[kClasses] = {72, 73, 71, 80, 75, 81, 74, 82, 76, 78, 83, 79, -1, -1};

std::mutex g_mutex;
std::map<int, std::vector<std::vector<std::string>>> g_names;  // (a language read; empty while being read, or none)
std::map<int, std::vector<std::string>> g_items;               // (the items' names, by id)
std::map<int, std::vector<std::uint8_t>> g_icons;              // (the classes' icons, kIconSide a side, side by side)
std::map<int, bool> g_started;

std::string Trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\r')) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && s[i] == ' ') ++i;
    return s.substr(i);
}

// The weapons' icons of the game's icon sheet <language>\lyt\common\texture\cmn_icon_GSM_NOMIP (a TEX: +8 the
// levels in bits 0-5, the width in 6-18 and the height in 19-31, +12 the format in bits 8-15, 0x10 the console's IA4;
// one level, its texels the last width x height bytes): its large icons from y 208, 24 pixels a cell, ten a row, which
// the game tints by rarity. Each weapon's cell, made kIconSide a side with whole pixels, side by side, RGBA. MHXX's and
// Generations' sheet is the same (GUI\99_texture\cmn_icon_GSM_NOMIP: the same TEX, cells and table): `entry`.
bool ReadIconsAt(const fs::GameRomFsFile& arc, const std::string& entry, std::vector<std::uint8_t>* out) {
    std::vector<unsigned char> t;
    if (!monster_names::ArcFile(arc, entry, &t) || t.size() < 20 || std::memcmp(t.data(), "TEX", 4) != 0) return false;
    auto le32 = [&](std::size_t at) { return std::uint32_t{t[at]} | t[at + 1] << 8 | t[at + 2] << 16 | std::uint32_t{t[at + 3]} << 24; };
    const std::uint32_t b = le32(8), c = le32(12);
    const std::uint32_t w = (b >> 6) & 0x1fff, h = (b >> 19) & 0x1fff;
    if ((b & 0x3f) != 1 || ((c >> 8) & 0xff) != 0x10 || w != 256 || h != 512 || t.size() < 16 + std::size_t{w} * h) return false;
    // (IA4: a byte a texel, its intensity in the high four bits and its alpha in the low four; 8 x 8 tiles in rows, the
    // texels of a tile in Morton order)
    const unsigned char* texels = t.data() + t.size() - std::size_t{w} * h;
    auto texel = [&](std::uint32_t x, std::uint32_t y, std::uint8_t* out) {
        std::uint32_t m = 0;
        for (int bit = 0; bit < 3; ++bit) m |= ((x >> bit) & 1) << (2 * bit) | ((y >> bit) & 1) << (2 * bit + 1);
        const unsigned char v = texels[((y / 8) * (w / 8) + x / 8) * 64 + m];
        out[0] = out[1] = out[2] = static_cast<std::uint8_t>((v >> 4) * 17), out[3] = static_cast<std::uint8_t>((v & 15) * 17);
    };
    constexpr int cell = 24, top = 208, k = kIconSide / cell;
    out->assign(std::size_t{kIconSide} * kIconSide * kClasses * 4, 0);
    for (int j = 0; j < kClasses; ++j) {
        const int cx = kIconCells[j] % 10 * cell, cy = top + kIconCells[j] / 10 * cell;
        for (int y = 0; y < kIconSide; ++y)
            for (int x = 0; x < kIconSide; ++x)
                texel(cx + x / k, cy + y / k, &(*out)[(std::size_t(y) * kIconSide * kClasses + j * kIconSide + x) * 4]);
    }
    return true;
}
bool ReadIcons(const fs::GameRomFsFile& arc, const char* lang, std::vector<std::uint8_t>* out) {
    return ReadIconsAt(arc, std::string(lang) + "\\lyt\\common\\texture\\cmn_icon_GSM_NOMIP", out);
}

// MHXX and Generations (Port::WeaponTree::LoadXx, weapon_tree_xx.inc): a file of the game's tables, "table/<name>",
// where the game itself reads it: the entries "table\<name>" (the name without its extension) of its arcs, an arc of
// the update before the base game's. MHXX: arc/resident.arc (the tables, the items' names), arc/ui/equipMsgData.arc
// (the weapons' names), arc/village/common.arc (the categories', the Smithy's words), arc/facility/blacksmith.arc (the
// recipes); the community Spanish patch has its texts there only, the English one also as loose files of table/ (read
// last). Generations: loose files first, then the tables in loc/arc/resident.arc, the recipes in
// arc/village/blacksmith.arc, a language's texts in <lang>/arc/resident_<lang>.arc and <lang>/arc/village/
// common_<lang>.arc ("<lang>\table\<name>"). xx_language: Generations' language whose arcs are looked in; xx_gen: it is
// Generations.
const char* xx_language = "eng";
std::mutex g_xx_files;  // (1.2: xx_language and xx_gen, the item wheel's reader and PrepareXx's)
bool xx_gen = false;
bool ReadXxFile(const std::string& path, std::vector<std::uint8_t>* out) {
    std::string why;
    auto loose = [&]() {
        fs::GameRomFsFile f;
        if (!fs::OpenGameRomFsFile(path, &f, &why) || f.size == 0 || f.size > (16u << 20)) return false;
        out->resize(static_cast<std::size_t>(f.size));
        return f.Read(0, out->data(), out->size()) == out->size();
    };
    if (xx_gen && loose()) return true;
    const std::size_t slash = path.rfind('/'), dot = path.rfind('.');
    if (slash == std::string::npos || dot == std::string::npos || dot < slash) return false;
    const std::string name = "table\\" + path.substr(slash + 1, dot - slash - 1), lang = xx_language;
    using Arcs = std::vector<std::pair<std::string, std::string>>;
    const Arcs arcs = xx_gen ? Arcs{{"loc/arc/resident.arc", name},
                                    {"arc/village/blacksmith.arc", name},
                                    {lang + "/arc/resident_" + lang + ".arc", lang + "\\" + name},
                                    {lang + "/arc/village/common_" + lang + ".arc", lang + "\\" + name}}
                             : Arcs{{"arc/resident.arc", name},
                                    {"arc/ui/equipMsgData.arc", name},
                                    {"arc/village/common.arc", name},
                                    {"arc/facility/blacksmith.arc", name}};
    for (const auto& [arc_path, entry] : arcs) {
        fs::GameRomFsFile arc;
        if (fs::OpenGameRomFsFile(arc_path, &arc, &why) && monster_names::ArcFile(arc, entry, out)) return true;
    }
    return !xx_gen && loose();
}

// MH3U's weapons' icons, from its icon sheet GUI\Texture\common\td_icon_ID_<language> in arc/ID/ID_com_<language>.arc
// (a TEX with MH4U's header, its format 0x0c the console's ETC1A4: 512 x 512, one level, a byte a texel, the texels the
// last width x height bytes): its item and equipment icons from the top left, 22 pixels a cell, ten a row (cell n at
// n % 10 and n / 10 times 22, as the game's function at 0x0039237c places it), grey shapes the game tints by rarity
// (the same cells in every language). Each weapon's cell made four times as large (88 pixels) in the middle of a
// kIconSide one, side by side, RGBA, as ReadIcons gives MH4U's; the classes MH3U doesn't have stay clear.
bool ReadIconsMh3u(const fs::GameRomFsFile& arc, const char* lang, std::vector<std::uint8_t>* out) {
    std::vector<unsigned char> t;
    if (!monster_names::ArcFile(arc, std::string("GUI\\Texture\\common\\td_icon_ID_") + lang, &t) || t.size() < 20 ||
        std::memcmp(t.data(), "TEX", 4) != 0)
        return false;
    auto le32 = [&](std::size_t at) { return std::uint32_t{t[at]} | t[at + 1] << 8 | t[at + 2] << 16 | std::uint32_t{t[at + 3]} << 24; };
    const std::uint32_t b = le32(8), c = le32(12);
    const std::uint32_t w = (b >> 6) & 0x1fff, h = (b >> 19) & 0x1fff;
    if ((b & 0x3f) != 1 || ((c >> 8) & 0xff) != 0x0c || w != 512 || h != 512 || t.size() < 16 + std::size_t{w} * h) return false;
    // (ETC1A4: 8 x 8 tiles in rows, each four 4 x 4 blocks of 16 bytes, top left, top right, bottom left, bottom
    // right: the alpha, a 64-bit little-endian number of four bits a texel, then the colour, an ETC1 block as a 64-bit
    // little-endian number: bits 0-15 the low bit of each texel's modifier, 16-31 its sign, 32 the flip, 33 the
    // differential mode, 34-36 and 37-39 the two halves' tables, 40-63 their base colours. A block's texel (x, y) is
    // its number 4 x + y.) ETC1's modifiers, by table:
    static constexpr int kModifier[8][2] = {{2, 8},   {5, 17},  {9, 29},  {13, 42},
                                            {18, 60}, {24, 80}, {33, 106}, {47, 183}};
    const unsigned char* texels = t.data() + t.size() - std::size_t{w} * h;
    auto le64 = [](const unsigned char* p) {
        std::uint64_t v = 0;
        for (int i = 7; i >= 0; --i) v = v << 8 | p[i];
        return v;
    };
    auto texel = [&](std::uint32_t x, std::uint32_t y, std::uint8_t* px) {
        const unsigned char* block = texels + ((y / 8) * (w / 8) + x / 8) * 64 + (x / 4 % 2 + y / 4 % 2 * 2) * 16;
        const std::uint64_t alpha = le64(block), e = le64(block + 8);
        const std::uint32_t i = x % 4 * 4 + y % 4;
        // (the block's second half: its bottom two rows when flipped, else its right two columns)
        const bool second = (((e >> 32) & 1) != 0 ? y % 4 : x % 4) >= 2;
        int m = kModifier[(e >> (second ? 34 : 37)) & 7][(e >> i) & 1];
        if (((e >> (16 + i)) & 1) != 0) m = -m;
        for (int ch = 0; ch < 3; ++ch) {  // (red's base colours at bits 56-63, green's 48-55, blue's 40-47)
            const int at = 56 - 8 * ch;
            int base;
            if (((e >> 33) & 1) != 0) {  // (differential: five bits, the second half's those plus three signed ones)
                int v = static_cast<int>((e >> (at + 3)) & 31);
                if (second) {
                    const int d = static_cast<int>((e >> at) & 7);
                    v = (v + (d >= 4 ? d - 8 : d)) & 31;
                }
                base = v << 3 | v >> 2;
            } else {  // (four bits each half)
                base = static_cast<int>((e >> (second ? at : at + 4)) & 15) * 17;
            }
            px[ch] = static_cast<std::uint8_t>(std::clamp(base + m, 0, 255));
        }
        px[3] = static_cast<std::uint8_t>(((alpha >> (4 * i)) & 15) * 17);
    };
    constexpr int cell = 22, k = 4, margin = (kIconSide - cell * k) / 2;
    out->assign(std::size_t{kIconSide} * kIconSide * kClasses * 4, 0);
    for (int j = 0; j < kClasses; ++j) {
        if (kMh3uIconCells[j] < 0) continue;
        const int cx = kMh3uIconCells[j] % 10 * cell, cy = kMh3uIconCells[j] / 10 * cell;
        for (int y = 0; y < cell * k; ++y)
            for (int x = 0; x < cell * k; ++x)
                texel(cx + x / k, cy + y / k,
                      &(*out)[(std::size_t(margin + y) * kIconSide * kClasses + j * kIconSide + margin + x) * 4]);
    }
    return true;
}

// The items' names (the recipes' materials), one text an id: <language>\msg\itemName_<language>
bool ReadItems(const fs::GameRomFsFile& arc, const char* lang, std::vector<std::string>* out) {
    std::vector<unsigned char> lmd;
    if (!monster_names::ArcFile(arc, std::string(lang) + "\\msg\\itemName_" + lang, &lmd)) return false;
    if (!monster_names::LmdTexts(lmd, out)) return false;
    for (std::string& s : *out) s = Trim(s);
    return true;
}


namespace {

// ── (1.2) The item wheel's looks (Looks): the sheets, every large icon of them, each made twice its size with whole
// pixels (`texel` gives the sheet's pixel)
void SheetCells(int cell, int top, int columns, int rows, const std::function<void(int x, int y, std::uint8_t* px)>& texel,
                ItemLooks* out) {
    const int k = 2, side = cell * k;
    out->cell = side, out->columns = columns, out->rows = rows;
    out->rgba.assign(std::size_t(side) * columns * side * rows * 4, 0);
    const std::size_t stride = std::size_t(side) * columns;
    for (int j = 0; j < columns * rows; ++j) {
        const int sx = j % columns * cell, sy = top + j / columns * cell, dx = j % columns * side, dy = j / columns * side;
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) texel(sx + x / k, sy + y / k, &out->rgba[(std::size_t(dy + y) * stride + dx + x) * 4]);
    }
}

// MH4U's, MHXX's and Generations' sheet (cmn_icon_GSM_NOMIP, IA4, 256 x 512): its large icons from y 208, 24 pixels a cell,
// ten a row (ReadIconsAt's), the cell an item's icon number (a potion's bottle 22, a whetstone 42)
bool ReadSheetIa4(const fs::GameRomFsFile& arc, const std::string& entry, ItemLooks* out) {
    std::vector<unsigned char> t;
    if (!monster_names::ArcFile(arc, entry, &t) || t.size() < 20 || std::memcmp(t.data(), "TEX", 4) != 0) return false;
    auto le32 = [&](std::size_t at) { return std::uint32_t{t[at]} | t[at + 1] << 8 | t[at + 2] << 16 | std::uint32_t{t[at + 3]} << 24; };
    const std::uint32_t b = le32(8), c = le32(12);
    const std::uint32_t w = (b >> 6) & 0x1fff, h = (b >> 19) & 0x1fff;
    if ((b & 0x3f) != 1 || ((c >> 8) & 0xff) != 0x10 || w != 256 || h != 512 || t.size() < 16 + std::size_t{w} * h) return false;
    const unsigned char* texels = t.data() + t.size() - std::size_t{w} * h;
    SheetCells(24, 208, 10, (512 - 208) / 24, [&](int x, int y, std::uint8_t* px) {
        std::uint32_t m = 0;
        for (int bit = 0; bit < 3; ++bit) m |= ((x >> bit) & 1) << (2 * bit) | ((y >> bit) & 1) << (2 * bit + 1);
        const unsigned char v = texels[((y / 8) * (w / 8) + x / 8) * 64 + m];
        px[0] = px[1] = px[2] = static_cast<std::uint8_t>((v >> 4) * 17), px[3] = static_cast<std::uint8_t>((v & 15) * 17);
    }, out);
    return true;
}

// The items' table where it is a file (MHXX, Generations: table/itemData.itm, as MHGU's: a float, a u32 count, then a
// record an item, its id the index: +0x10 its icon's cell, +0x11 its colour)
void ReadItemTable(const std::vector<std::uint8_t>& d, ItemLooks* out) {
    if (d.size() < 8) return;
    const std::uint32_t n = d[4] | d[5] << 8 | d[6] << 16 | std::uint32_t{d[7]} << 24;
    if (n == 0 || n > 0x4000 || (d.size() - 8) % n != 0 || (d.size() - 8) / n < 0x12) return;
    const std::size_t size = (d.size() - 8) / n;
    out->icon.resize(n), out->colour.resize(n);
    for (std::size_t i = 0; i < n; ++i) out->icon[i] = d[8 + i * size + 0x10], out->colour[i] = d[8 + i * size + 0x11];
}

// MH3U: the items' names (arc/ID/ID_com_<lang>.arc, GUI\font\Item00_<lang>, one text an id) and its icon sheet in the
// same file (td_icon_ID_<lang>, ETC1A4 512 x 512: ReadIconsMh3u's), 22 pixels a cell, ten a row from the top left
void ReadLooksMh3u(int language, ItemLooks* out, const char** what, std::string* why) {
    const char* lang = monster_names::Folder(language);
    fs::GameRomFsFile com;
    std::vector<unsigned char> gmd, t;
    if (!lang || !fs::OpenGameRomFsFile(std::string("arc/ID/ID_com_") + lang + ".arc", &com, why)) return;
    if (monster_names::ArcFile(com, std::string("GUI\\font\\Item00_") + lang, &gmd) && monster_names::GmdTexts(gmd, &out->names))
        for (std::string& n : out->names) n = Trim(n);
    if (!monster_names::ArcFile(com, std::string("GUI\\Texture\\common\\td_icon_ID_") + lang, &t) || t.size() < 20 ||
        std::memcmp(t.data(), "TEX", 4) != 0)
        return;
    auto le32 = [&](std::size_t at) { return std::uint32_t{t[at]} | t[at + 1] << 8 | t[at + 2] << 16 | std::uint32_t{t[at + 3]} << 24; };
    const std::uint32_t b = le32(8), c = le32(12);
    const std::uint32_t w = (b >> 6) & 0x1fff, h = (b >> 19) & 0x1fff;
    if ((b & 0x3f) != 1 || ((c >> 8) & 0xff) != 0x0c || w != 512 || h != 512 || t.size() < 16 + std::size_t{w} * h) return;
    static constexpr int kModifier[8][2] = {{2, 8},   {5, 17},  {9, 29},  {13, 42},
                                            {18, 60}, {24, 80}, {33, 106}, {47, 183}};
    const unsigned char* texels = t.data() + t.size() - std::size_t{w} * h;
    auto le64 = [](const unsigned char* p) {
        std::uint64_t v = 0;
        for (int i = 7; i >= 0; --i) v = v << 8 | p[i];
        return v;
    };
    SheetCells(22, 0, 10, 512 / 22, [&](int x, int y, std::uint8_t* px) {  // (ReadIconsMh3u's texel)
        const unsigned char* block = texels + ((y / 8) * (w / 8) + x / 8) * 64 + (x / 4 % 2 + y / 4 % 2 * 2) * 16;
        const std::uint64_t alpha = le64(block), e = le64(block + 8);
        const std::uint32_t i = x % 4 * 4 + y % 4;
        const bool second = (((e >> 32) & 1) != 0 ? y % 4 : x % 4) >= 2;
        int m = kModifier[(e >> (second ? 34 : 37)) & 7][(e >> i) & 1];
        if (((e >> (16 + i)) & 1) != 0) m = -m;
        for (int ch = 0; ch < 3; ++ch) {
            const int at = 56 - 8 * ch;
            int base;
            if (((e >> 33) & 1) != 0) {
                int v = static_cast<int>((e >> (at + 3)) & 31);
                if (second) {
                    const int d = static_cast<int>((e >> at) & 7);
                    v = (v + (d >= 4 ? d - 8 : d)) & 31;
                }
                base = v << 3 | v >> 2;
            } else {
                base = static_cast<int>((e >> (second ? at : at + 4)) & 15) * 17;
            }
            px[ch] = static_cast<std::uint8_t>(std::clamp(base + m, 0, 255));
        }
        px[3] = static_cast<std::uint8_t>(((alpha >> (4 * i)) & 15) * 17);
    }, out);
    *what = "the game's sheet";
}

}  // namespace

// MH3U: each class's names in arc/ID/msg/ID_weaponmsg_<lang>.arc, GUI\font\<file>_<lang> (GMD files), in equipment
// type order (the port's 7 ... 20, MH4U's: weapon_tree.h); none for the two classes MH3U doesn't have
constexpr const char* kMh3uFiles[kClasses] = {"Lsword", "Sword", "Hammer", "Lance", "Lbg", "Hbg", "Lsword2",
                                              "Axe", "Gunlance", "Bow", "WSword", "Pipe", nullptr, nullptr};

bool ReadMh3u(const char* lang, std::vector<std::vector<std::string>>* names, std::vector<std::string>* items,
              std::string* why) {
    const std::string arc_path = std::string("arc/ID/msg/ID_weaponmsg_") + lang + ".arc";
    fs::GameRomFsFile arc;
    if (!fs::OpenGameRomFsFile(arc_path, &arc, why)) return false;
    names->assign(kClasses, {});
    for (int c = 0; c < kClasses; ++c) {
        if (kMh3uFiles[c] == nullptr) continue;
        const std::string file = std::string("GUI\\font\\") + kMh3uFiles[c] + "_" + lang;
        std::vector<unsigned char> gmd;
        if (!monster_names::ArcFile(arc, file, &gmd)) return *why = arc_path + " has no " + file, false;
        if (!monster_names::GmdTexts(gmd, &(*names)[c])) return *why = file + " can't be read", false;
        for (std::string& n : (*names)[c]) n = Trim(n);
    }
    // the items (the recipes' materials): arc/ID/ID_com_<lang>.arc, GUI\font\Item00_<lang>, one text an id
    fs::GameRomFsFile com;
    std::string ignored;
    std::vector<unsigned char> gmd;
    items->clear();
    if (fs::OpenGameRomFsFile(std::string("arc/ID/ID_com_") + lang + ".arc", &com, &ignored) &&
        monster_names::ArcFile(com, std::string("GUI\\font\\Item00_") + lang, &gmd) && monster_names::GmdTexts(gmd, items)) {
        for (std::string& n : *items) n = Trim(n);
    } else {
        items->clear();
    }
    *why = arc_path + " of the game's RomFS";
    return true;
}

bool Read(int language, std::vector<std::vector<std::string>>* names, std::string* why) {
    const char* lang = monster_names::Folder(language);
    if (!lang) return *why = "no texts in that language", false;
    if (Port::HuntAids::IsMh3u()) {
        std::vector<std::string> items;
        return ReadMh3u(lang, names, &items, why);
    }
    const std::string arc_path = std::string(lang) + "/data/core_common.arc";
    fs::GameRomFsFile arc;
    if (!fs::OpenGameRomFsFile(arc_path, &arc, why)) return false;
    const char* where = arc.update ? "the update's RomFS" : "the game's RomFS";
    names->assign(kClasses, {});
    for (int c = 0; c < kClasses; ++c) {
        const std::string file = std::string(lang) + "\\msg\\" + kFiles[c] + "_" + lang;
        std::vector<unsigned char> lmd;
        if (!monster_names::ArcFile(arc, file, &lmd)) return *why = arc_path + " of " + where + " has no " + file, false;
        if (!monster_names::LmdTexts(lmd, &(*names)[c])) return *why = file + " of " + where + " can't be read", false;
        for (std::string& s : (*names)[c]) s = Trim(s);
    }
    *why = arc_path + " of " + where;
    return true;
}

// MHXX and Generations: the tables (weapon_tree_xx.inc reads them through ReadXxFile) and the icon sheet, on a thread of
// their own; asked again by the weapon tree while they are missing (one at a time)
void PrepareXx(int language) {
    static std::atomic<bool> loading{false};
    if (loading.exchange(true)) return;
    std::thread([language]() {
        static const char* const kLang[6] = {"eng", "eng", "fre", "spa", "ger", "ita"};
        const bool gen = language >= 1;  // (MHXX's are 0: its own texts)
        std::lock_guard xx_lock(g_xx_files);
        xx_language = kLang[language >= 1 && language <= 5 ? language : 0], xx_gen = gen;
        if (Port::WeaponTree::LoadXx(&ReadXxFile, language)) {
            std::vector<std::uint8_t> icons;
            fs::GameRomFsFile arc;
            std::string why;
            const std::string lang = xx_language;
            const bool ok = gen ? fs::OpenGameRomFsFile(lang + "/arc/resident_" + lang + ".arc", &arc, &why) &&
                                      ReadIconsAt(arc, lang + "\\GUI\\99_texture\\cmn_icon_GSM_NOMIP", &icons)
                                : fs::OpenGameRomFsFile("arc/resident.arc", &arc, &why) &&
                                      ReadIconsAt(arc, "GUI\\99_texture\\cmn_icon_GSM_NOMIP", &icons);
            MH4N_LOG(Info, kLog, "weapon tree: {}", ok ? "the game's icons" : "no icons of the game's (drawn ones)");
            std::lock_guard lock(g_mutex);
            g_icons[language] = ok ? std::move(icons) : std::vector<std::uint8_t>{};
        }
        loading = false;
    }).detach();
}

void Prepare(int language) {
    if (Port::WeaponTree::IsXx()) return PrepareXx(language);
    if (!monster_names::Folder(language)) return;
    {
        std::lock_guard lock(g_mutex);
        if (g_started[language]) return;
        g_started[language] = true;
    }
    std::thread([language]() {
        std::vector<std::vector<std::string>> names;
        std::vector<std::string> items;
        std::vector<std::uint8_t> icons;
        std::string why;
        const auto t0 = std::chrono::steady_clock::now();
        const bool mh3u = Port::HuntAids::IsMh3u();
        const bool ok = mh3u ? ReadMh3u(monster_names::Folder(language), &names, &items, &why) : Read(language, &names, &why);
        if (ok && !mh3u) {  // (the recipes' items and the classes' icons, from the same file)
            const char* lang = monster_names::Folder(language);
            fs::GameRomFsFile arc;
            std::string why2;
            if (fs::OpenGameRomFsFile(std::string(lang) + "/data/core_common.arc", &arc, &why2)) {
                if (!ReadItems(arc, lang, &items)) items.clear();
                if (!ReadIcons(arc, lang, &icons)) icons.clear();
            }
        } else if (ok) {  // (MH3U's icons: its icon sheet, in the file of its items' names)
            const char* lang = monster_names::Folder(language);
            fs::GameRomFsFile com;
            std::string why2;
            if (!fs::OpenGameRomFsFile(std::string("arc/ID/ID_com_") + lang + ".arc", &com, &why2) ||
                !ReadIconsMh3u(com, lang, &icons))
                icons.clear();
        }
        if (!ok && why == "no game runs") {  // (too early: again on a later call)
            std::lock_guard lock(g_mutex);
            g_started.erase(language);
            return;
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (ok) {
            std::size_t count = 0;
            for (const auto& c : names) count += c.size();
            MH4N_LOG(Info, kLog, "weapon names: {} in {}, from {} ({:.1f} ms): {} ... {}; {} items, {}", count,
                     monster_names::Folder(language), why, ms, names[0].size() > 1 ? names[0][1] : std::string(),
                     names.back().empty() ? std::string() : names.back().back(), items.size(),
                     icons.empty() ? "no icons (drawn ones)" : "the game's icons");
        } else {
            MH4N_LOG(Warning, kLog, "weapon names: none in {} ({})", monster_names::Folder(language), why);
        }
        std::lock_guard lock(g_mutex);
        g_names[language] = std::move(names);
        g_items[language] = std::move(items);
        g_icons[language] = std::move(icons);
    }).detach();
}

std::string Item(int language, int id) {
    std::lock_guard lock(g_mutex);
    const auto it = g_items.find(language);
    if (it == g_items.end() || id <= 0 || id >= static_cast<int>(it->second.size())) return {};
    return it->second[id];
}

bool Icons(int language, std::vector<std::uint8_t>* rgba, int* cell) {
    std::lock_guard lock(g_mutex);
    const auto it = g_icons.find(language);
    if (it == g_icons.end() || it->second.empty()) return false;
    *rgba = it->second;
    *cell = kIconSide;
    return true;
}

std::string Name(int language, int type, int id) {
    std::lock_guard lock(g_mutex);
    const auto it = g_names.find(language);
    const int c = type - kFirstType;
    if (it == g_names.end() || c < 0 || c >= static_cast<int>(it->second.size())) return {};
    const auto& list = it->second[c];
    if (id <= 0 || id >= static_cast<int>(list.size())) return {};
    return list[id];
}

// ── (1.2) The item wheel's looks (Looks)
std::map<int, std::shared_ptr<const ItemLooks>> g_looks;  // (g_mutex; a language being read: in g_looks_started only)
std::map<int, bool> g_looks_started;

void ReadLooks(int language) {
    auto looks = std::make_shared<ItemLooks>();
    std::string why;
    const char* what = "none";
    if (Port::WeaponTree::IsXx()) {
        static const char* const kLang[6] = {"eng", "eng", "fre", "spa", "ger", "ita"};
        const bool gen = language >= 1;
        std::lock_guard xx_lock(g_xx_files);  // (ReadXxFile's language: one reader at a time)
        xx_language = kLang[language >= 1 && language <= 5 ? language : 0], xx_gen = gen;
        looks->names = Port::WeaponTree::XxItemNames(&ReadXxFile, language);
        std::vector<std::uint8_t> table;
        if (ReadXxFile("table/itemData.itm", &table)) ReadItemTable(table, looks.get());
        fs::GameRomFsFile arc;
        const std::string lang = xx_language;
        if (gen ? fs::OpenGameRomFsFile(lang + "/arc/resident_" + lang + ".arc", &arc, &why) &&
                      ReadSheetIa4(arc, lang + "\\GUI\\99_texture\\cmn_icon_GSM_NOMIP", looks.get())
                : fs::OpenGameRomFsFile("arc/resident.arc", &arc, &why) &&
                      ReadSheetIa4(arc, "GUI\\99_texture\\cmn_icon_GSM_NOMIP", looks.get()))
            what = "the game's sheet";
    } else if (!Port::HuntAids::IsMh3u()) {
        const char* lang = monster_names::Folder(language);
        fs::GameRomFsFile arc;
        if (lang && fs::OpenGameRomFsFile(std::string(lang) + "/data/core_common.arc", &arc, &why)) {
            if (!ReadItems(arc, lang, &looks->names)) looks->names.clear();
            if (ReadSheetIa4(arc, std::string(lang) + "\\lyt\\common\\texture\\cmn_icon_GSM_NOMIP", looks.get())) what = "the game's sheet";
        }
    } else {
        ReadLooksMh3u(language, looks.get(), &what, &why);
    }
    if (why == "no game runs") {  // (too early: again on a later call)
        std::lock_guard lock(g_mutex);
        g_looks_started.erase(language);
        return;
    }
    MH4N_LOG(Info, kLog, "item wheel: language {}: {} names, {} in the items' table, icons: {}{}", language, looks->names.size(),
             looks->icon.size(), what, why.empty() ? "" : " (" + why + ")");
    std::lock_guard lock(g_mutex);
    g_looks[language] = std::move(looks);
}

}  // namespace

std::shared_ptr<const ItemLooks> Looks(int language) {
    {
        std::lock_guard lock(g_mutex);
        if (const auto it = g_looks.find(language); it != g_looks.end()) return it->second;
        if (g_looks_started[language]) return nullptr;
        g_looks_started[language] = true;
    }
    std::thread([language]() { ReadLooks(language); }).detach();
    return nullptr;
}

namespace {

// Phase `started`: the weapon tree (port/src/weapon_tree.cpp) takes its names from here; it asks for a language's when
// the Smithy first opens.
void StartedStep(Runtime&) {
    Port::WeaponTree::SetNames(&Name, &Prepare, &Item, &Icons);
}

MH4N_REGISTER(BootStep, "platform.weapon_names", BootStep{Phase::Started, StartedStep});

}  // namespace

}  // namespace mh4n::platform::weapon_names
