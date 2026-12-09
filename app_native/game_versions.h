// The versions of the games this app runs (Game.java's Version; mhxn config/versions.json's keys and hashes). Each has
// its own code library, libmhxx_<key>.so with its .id (tools/build_game.py's code_library_id per version): the game
// folder holds it, android_main.cpp copies it to the app's files/ and compares its id with the one this build wants for
// that version (assets/code_library_ids.txt, "key id" lines, from the build's scripts/build_app.sh).
//
// The network rooms' game id (room_id): one of the app's own per version, so that XX 1.0 and 1.4 don't meet (their
// games don't play together) and neither meets Generations or another port's game. XX 1.4 with the community's Spanish
// patch has its own too (E4): the patch changes the session data the game sends and reads, so it doesn't meet the English
// 1.4 either (mhxn docs/research/xx-spanish-patch.md). A room's preferred game id is
// Azahar's: an emulator's room names the game's program id and never its version, so XX's program id is "XX, version
// not said" (net_rooms.cpp). XX's ids are its program id with the version in the variation byte (the program id's low
// byte, 00 for the game itself); Generations runs one version only, so its id is its program id, as an emulator's room.
#pragma once
#include <cstring>

struct GameVersion {
    const char* key;                // xx_jpn_v140, xx_jpn_v140_es, xx_jpn_v100, gen_usa_v100
    unsigned long long title;       // the game's program id
    bool update;                    // runs its update's code (XX 1.4: 0004000E00197100), else the game's own
    int title_version;              // the update CIA's (XX 1.4: 4224)
    const char* exheader_sci_sha1;  // the exheader's first 0x40 bytes
    const char* code_sha1;          // the decompressed code.bin
    const char* name;               // as the player reads it, and the rooms' preferred game
    unsigned long long room_id;     // the network rooms' game id
};

constexpr unsigned long long kXXProgram = 0x0004000000197100ull, kXXUpdate = 0x0004000E00197100ull,
                             kGenProgram = 0x0004000000187000ull;

inline constexpr GameVersion kGameVersions[] = {
    {"xx_jpn_v140", kXXProgram, true, 4224, "d446b72cfb2cc5aca945f82df06cbc146b1e7de7",
     "94819d0901a37d072825abd6128f29fc07088197", "Monster Hunter XX 1.4", 0x0004000000197114ull},
    // (XX 1.4 with the Spanish patch: the same update and exheader, its own code; Game.java's XX14ES)
    {"xx_jpn_v140_es", kXXProgram, true, 4224, "d446b72cfb2cc5aca945f82df06cbc146b1e7de7",
     "52d0abb147be4ec4661a429a27d7bc2302aee7b9", "Monster Hunter XX 1.4 (español)", 0x00040000001971E4ull},
    {"xx_jpn_v100", kXXProgram, false, 0, "316dd8a7f47d243c03aa8d423afaa78e9a56a9fe",
     "a88fbb044f78fcd3f9e274a7c2be57fca8f16d45", "Monster Hunter XX 1.0", 0x0004000000197110ull},
    {"gen_usa_v100", kGenProgram, false, 0, "e5f3bbf74711600ad6eaa1807a3919f4163294b1",
     "df25a41fe0d61c4cb4666285b25f0a2529fde3f8", "Monster Hunter Generations 1.0", kGenProgram},
};

inline const GameVersion* game_version_by_key(const char* key) {
    for (const GameVersion& v : kGameVersions)
        if (key != nullptr && std::strcmp(v.key, key) == 0) return &v;
    return nullptr;
}

inline const GameVersion* game_version_by_code(const char* sha1) {
    for (const GameVersion& v : kGameVersions)
        if (sha1 != nullptr && std::strcmp(v.code_sha1, sha1) == 0) return &v;
    return nullptr;
}

// (fix1208) Where a version's code's read-only data starts (its exheader's; mhxn config/versions.json's segments), 0 when
// not listed: a translation or a code mod never moves it, another edition of the game does (Game.Version.roAddress)
inline unsigned game_version_ro_address(const GameVersion* v) {
    if (v == nullptr) return 0;
    if (std::strcmp(v->key, "xx_jpn_v140") == 0 || std::strcmp(v->key, "xx_jpn_v140_es") == 0) return 0x00BF3000u;
    if (std::strcmp(v->key, "xx_jpn_v100") == 0) return 0x00BE6000u;
    if (std::strcmp(v->key, "gen_usa_v100") == 0) return 0x00C1F000u;
    return 0;
}

// The version whose room id this is (Generations': an emulator's Generations room too), else null
inline const GameVersion* game_version_by_room(unsigned long long room_id) {
    for (const GameVersion& v : kGameVersions)
        if (v.room_id == room_id) return &v;
    return nullptr;
}
