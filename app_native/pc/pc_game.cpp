// MHXX for PC: the games' files (pc_game.h). What a file of the game folder is (one of these games, XX's update, another
// game), which version a folder runs, and the game's small files in the home's game/ that the runtime loads
// (exheader.bin, code.bin decompressed, icon.bin, and source.txt, through which it reads the RomFS in place from the
// player's own files): from the game and its update for XX 1.4 (the update's exheader and code, as the runtime's PrepareGameFolder for MH4U), from the
// game alone for XX 1.0 and Generations (the Android app's Dump.prepareBase), with version.txt naming the version.
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "common/utf8.h"
#include "pc_app.h"
#include "pc_game.h"
#include "services/cfg/sha256.h"
#include "services/fs/dump_source.h"
#include "services/fs/positioned_file.h"

namespace fs = std::filesystem;

namespace {

// XX 1.4's patches share the update's id and title version: the update's .code as its ExeFS stores it tells them apart
// (its SHA-256, Game.java's storedCodeSha256)
struct StoredCode {
    const char* key;
    const char* sha256;
};
constexpr StoredCode kStoredCodes[] = {
    {"xx_jpn_v140", "251399daef52a2a23bf77375a94ac4e6746bacb9b6d67e1b0654c82f57964f93"},
    {"xx_jpn_v140_es", "6d940c423d30877ce974ab3cc4c7f97310c7f0090bd3e864cde0af47cc4c7eb2"},
};

std::string Hex(const unsigned char* p, size_t n) {
    static const char digits[] = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) s += digits[p[i] >> 4], s += digits[p[i] & 15];
    return s;
}

// Which XX 1.4 an update is (Dump.updateVersion): by its stored code; the English patch's when it isn't listed
const GameVersion* UpdateVersion(const std::string& update) {
    std::string e;
    auto file = mh4n::fs::PositionedFile::Open(update, &e);
    mh4n::fs::dump::Ncch n;
    std::vector<unsigned char> code;
    if (file && mh4n::fs::dump::FindNcch(*file, &n, &e) && mh4n::fs::dump::ReadExeFsFile(*file, n, ".code", &code, &e)) {
        const auto h = mh4n::cfg::Sha256(code.data(), code.size());
        const std::string hex = Hex(h.data(), h.size());
        for (const StoredCode& s : kStoredCodes)
            if (hex == s.sha256) return game_version_by_key(s.key);
        std::fprintf(stderr, "[app] the update's stored code (SHA-256 %s) is no listed patch's: taken as XX 1.4\n", hex.c_str());
    }
    return game_version_by_key("xx_jpn_v140");
}

}  // namespace

std::string pc_game_library(const GameVersion* version) {
    return version != nullptr ? std::string("mhxx_") + version->key + ".dll" : std::string(PC_GAME_LIBRARY);
}

std::string pc_game_library_id(const GameVersion* version) {
    return version != nullptr ? std::string("mhxx_") + version->key + ".id" : std::string(PC_GAME_LIBRARY_ID);
}

const char* pc_game_wanted_id(const GameVersion* version) {
    // ("key=id key=id ...", pc.cmake's MHXX_PC_CODE_IDS)
    static const std::vector<std::pair<std::string, std::string>> ids = [] {
        std::vector<std::pair<std::string, std::string>> out;
        const std::string all = MHXX_PC_CODE_IDS;
        size_t at = 0;
        while (at < all.size()) {
            size_t end = all.find(' ', at);
            if (end == std::string::npos) end = all.size();
            const std::string pair = all.substr(at, end - at);
            if (const size_t eq = pair.find('='); eq != std::string::npos) out.emplace_back(pair.substr(0, eq), pair.substr(eq + 1));
            at = end + 1;
        }
        return out;
    }();
    if (version == nullptr) return "";
    for (const auto& [key, id] : ids)
        if (key == version->key) return id.c_str();
    return "";
}

const GameVersion* pc_game_library_version(const std::string& file_name) {
    std::string n = file_name;
    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const GameVersion& v : kGameVersions)
        if (n == pc_game_library(&v)) return &v;
    return nullptr;
}

std::string pc_game_describe(const std::string& path, unsigned long long* program) {
    std::string error;
    auto file = mh4n::fs::PositionedFile::Open(path, &error);
    if (!file) return "";
    mh4n::fs::dump::Ncch n;
    if (!mh4n::fs::dump::FindNcch(*file, &n, &error)) return "";
    if (program) *program = n.program_id;
    const unsigned long long low = n.program_id & 0xFFFFFFFFull, high = n.program_id >> 32;
    if (!pc_game_title(low)) return high == 0x00040000ull ? "other" : "";
    if (high == 0x00040000ull) return "game";
    if (high == 0x0004000Eull && n.program_id == kXXUpdate) return "update";  // (Generations runs without one)
    return "";
}

const GameVersion* pc_game_version_of(const std::string& base, const std::string& update) {
    unsigned long long game = 0, upd = 0;
    if (base.empty() || pc_game_describe(base, &game) != "game") return nullptr;
    if (game == kGenProgram) return game_version_by_key("gen_usa_v100");
    if (game != kXXProgram) return nullptr;
    if (update.empty() || pc_game_describe(update, &upd) != "update") return game_version_by_key("xx_jpn_v100");
    return UpdateVersion(update);
}

std::string pc_game_edition_problem(const std::string& base, const GameVersion* version, bool es) {
    const unsigned want = game_version_ro_address(version);
    if (version == nullptr || version->update || want == 0 || base.empty()) return "";
    std::string e;
    auto file = mh4n::fs::PositionedFile::Open(base, &e);
    mh4n::fs::dump::Ncch n;
    if (!file || !mh4n::fs::dump::FindNcch(*file, &n, &e) || !n.no_crypto || n.exheader_size == 0) return "";
    unsigned char sci[0x40];
    bool failed = false;
    if (file->ReadAt(n.base + 0x200, sci, sizeof sci, &failed) != sizeof sci) return "";
    auto le32 = [&](int o) { return unsigned(sci[o]) | unsigned(sci[o + 1]) << 8 | unsigned(sci[o + 2]) << 16 | unsigned(sci[o + 3]) << 24; };
    const unsigned ro = le32(0x20), text = le32(0x18);
    if (ro == want) return "";
    std::fprintf(stderr, "[app] game folder: %s's code is another edition's: text 0x%X bytes, read-only data at 0x%08X (%s's at "
                 "0x%08X)\n", base.c_str(), text, ro, version->key, want);
    const bool xx = version->title == kXXProgram;
    const std::string name = xx ? "Monster Hunter XX" : "Monster Hunter Generations";
    char detail[48];
    std::snprintf(detail, sizeof detail, " (0x%X, 0x%08X)", text, ro);
    if (es)
        return "Este " + name + " no es la 1.0 que corre el port: su código es de otra edición (por ejemplo, una tirada posterior "
               "que ya trae una actualización adentro), y con la librería de la 1.0 se cerraría al empezar." +
               std::string(xx ? " Pon la actualización 1.4 (.cia) al lado del juego: con ella se juega la 1.4."
                              : " El port corre Monster Hunter Generations 1.0 de América tal como vino, sin actualizaciones.") + detail;
    return "This " + name + " isn't the 1.0 the port runs: its code is another edition's (a later print with an update already "
           "inside it, for example), and with 1.0's library it would close as it starts." +
           std::string(xx ? " Put the 1.4 update (.cia) beside the game: with it, the game runs as 1.4."
                          : " The port runs Monster Hunter Generations 1.0 from the USA as it came, without updates.") + detail;
}

std::string pc_game_prepare(const std::string& base, const std::string& update, const std::string& folder) {
    std::string e;
    const GameVersion* version = pc_game_version_of(base, update);
    const bool with_update = version != nullptr && version->update;  // (XX 1.4: the update's code; else the game's own)
    auto file = mh4n::fs::PositionedFile::Open(base, &e);
    if (!file) return e;
    mh4n::fs::dump::Ncch game, patch;
    if (!mh4n::fs::dump::FindNcch(*file, &game, &e)) return "the game: " + e;
    if (!game.no_crypto) return "the game is encrypted: it has to be a decrypted copy of your own";
    if ((game.program_id >> 32) != 0x00040000ull || !pc_game_title(game.program_id & 0xFFFFFFFFull)) {
        char id[40];
        std::snprintf(id, sizeof id, "%016llX", static_cast<unsigned long long>(game.program_id));
        return std::string("the game is not " PC_GAME_TITLE " (title ") + id + ")";
    }
    std::shared_ptr<mh4n::fs::PositionedFile> update_file;
    if (with_update) {
        update_file = mh4n::fs::PositionedFile::Open(update, &e);
        if (!update_file) return e;
        if (!mh4n::fs::dump::FindNcch(*update_file, &patch, &e)) return "the update: " + e;
        if (!patch.no_crypto) return "the update is encrypted: it has to be a decrypted copy of your own";
    }
    const mh4n::fs::PositionedFile& src = with_update ? *update_file : *file;
    const mh4n::fs::dump::Ncch& ncch = with_update ? patch : game;
    const char* what = with_update ? "the update" : "the game";
    if (ncch.exheader_size == 0) return std::string(what) + " has no exheader";
    std::vector<unsigned char> exheader(0x800), code, icon;
    bool failed = false;
    if (src.ReadAt(ncch.base + 0x200, exheader.data(), exheader.size(), &failed) != exheader.size())
        return std::string(what) + (failed ? " could not be read" : " ends too early (a copy cut short?)");
    if (!mh4n::fs::dump::ReadExeFsFile(src, ncch, ".code", &code, &e)) return std::string(what) + ": " + e;
    if ((exheader[0x0D] & 1) && !mh4n::fs::dump::BlzDecompress(code, &e)) return std::string(what) + ": " + e;
    bool has_icon = mh4n::fs::dump::ReadExeFsFile(src, ncch, "icon", &icon, &e);
    if (!has_icon && with_update) has_icon = mh4n::fs::dump::ReadExeFsFile(*file, game, "icon", &icon, &e);

    std::error_code ec;
    const fs::path dir = mh4n::utf8::PathFromUtf8(folder);
    fs::create_directories(dir, ec);
    auto write = [&](const char* name, const std::vector<unsigned char>& bytes) {
        std::ofstream o(dir / name, std::ios::binary | std::ios::trunc);
        o.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        return static_cast<bool>(o);
    };
    const std::string key = version != nullptr ? std::string(version->key) + "\n" : std::string();
    if (!write("exheader.bin", exheader) || !write("code.bin", code) || (has_icon && !write("icon.bin", icon)) ||
        !write("version.txt", std::vector<unsigned char>(key.begin(), key.end())))
        return "the game's files could not be written in " + folder;
    if (!has_icon) fs::remove(dir / "icon.bin", ec);
    fs::remove(dir / "romfs.bin", ec);
    fs::remove(dir / "update_romfs.bin", ec);
    {
        std::ofstream s(dir / "source.txt", std::ios::trunc);
        s << "base=" << base << "\n";
        if (with_update) s << "update=" << update << "\n";
    }
    {
        char text[1024];
        if (with_update)
            std::snprintf(text, sizeof text, "base game     : program %016llX\nupdate        : title %016llX, title version %u\n"
                          "version       : %s\ninput base  : %s, 0x%llX bytes\ninput update: %s, 0x%llX bytes\n",
                          static_cast<unsigned long long>(game.program_id), static_cast<unsigned long long>(patch.program_id),
                          static_cast<unsigned>(patch.cia_title_version), version->key, base.c_str(),
                          static_cast<unsigned long long>(file->Size()), update.c_str(),
                          static_cast<unsigned long long>(update_file->Size()));
        else
            std::snprintf(text, sizeof text, "base game     : program %016llX (no update)\nversion       : %s\n"
                          "icon source   : %s\ninput base  : %s, 0x%llX bytes\n",
                          static_cast<unsigned long long>(game.program_id), version != nullptr ? version->key : "unknown",
                          has_icon ? "game" : "none", base.c_str(), static_cast<unsigned long long>(file->Size()));
        std::ofstream i(dir / "info.txt", std::ios::trunc);
        i << text;
    }
    return "";
}
