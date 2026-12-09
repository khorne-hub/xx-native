package com.mh4u.port;

import android.content.Context;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;

/**
 * The games this app runs, in one place: Monster Hunter XX (Japan, program 0004000000197100: the base game v1.0 or its
 * v1.4 update) and Monster Hunter Generations (USA v1.0, program 0004000000187000). One of them is the current one: the
 * program id of the game folder's exheader.bin (an update's counts as its game's), else XX. {@link MhxxApp} picks it
 * before any screen opens, so the fields below hold the current game's values for the code that reads them.
 *
 * Their save is not MH3U's (a save archive of the title): it is the game's extra data, extdata/00000000/<EXT_ID>/user/
 * system and system_backup (XX 4726152 bytes, Generations 4000815), the hunters inside it.
 */
final class Game {
    private Game() {}

    static final class Profile {
        final String key, title, name, shortName, titleLow, extId;
        final int systemSize;
        Profile(String key, String title, String name, String shortName, int systemSize) {
            this.key = key; this.title = title; this.name = name; this.shortName = shortName;
            this.titleLow = title.substring(8).toLowerCase(java.util.Locale.ROOT);
            this.extId = String.format(java.util.Locale.ROOT, "%08X", Long.parseLong(title.substring(8), 16) >>> 8);
            this.systemSize = systemSize;
        }
    }

    static final Profile XX = new Profile("xx", "0004000000197100", "Monster Hunter XX", "MHXX", 4726152);
    static final Profile GEN = new Profile("gen", "0004000000187000", "Monster Hunter Generations", "MHGen", 4000815);
    static final Profile[] ALL = {XX, GEN};

    /** The program ids' low words this app runs (the high word is 0x00040000 for the game, 0x0004000E for an update). */
    static final long[] UNIQUE_IDS = {0x00197100L, 0x00187000L};
    /** Neither needs an update: XX runs as v1.0 or v1.4, Generations as v1.0. */
    static final boolean NEEDS_UPDATE = false;

    /**
     * The versions this app runs, each with its own code library (mhxn config/versions.json's keys, tools/build_game.py's
     * code_library_id per version): libmhxx_<key>.so and its .id in the game folder, copied to files/ by the app's
     * native side (android_main.cpp), and the id scripts/build_app.sh puts in the APK (assets/code_library_ids.txt).
     */
    static final class Version {
        final String key, label;
        final Profile game;
        final boolean update;     // runs the update's code (0004000E...: XX 1.4), else the game's own
        final int titleVersion;   // the update CIA's (XX 1.4: 4224)
        final String exheaderSciSha1, codeSha1;  // the exheader's first 0x40 bytes; the decompressed code.bin
        // An update's .code as its ExeFS stores it (compressed or not): the SHA-256 the ExeFS header holds for it, so the
        // folder screen tells XX 1.4's patches apart (the same update id and title version) without reading the code
        // (Dump.updateVersion). Null for a game's own code.
        final String storedCodeSha256;
        Version(String key, Profile game, String label, boolean update, int titleVersion, String exheaderSciSha1, String codeSha1,
                String storedCodeSha256) {
            this.key = key; this.game = game; this.label = label; this.update = update; this.titleVersion = titleVersion;
            this.exheaderSciSha1 = exheaderSciSha1; this.codeSha1 = codeSha1; this.storedCodeSha256 = storedCodeSha256;
        }
        String library() { return "libmhxx_" + key + ".so"; }
        String idFile() { return "libmhxx_" + key + ".id"; }
        /** "Monster Hunter XX 1.4", for the player's messages. */
        String title() { return game.name + " " + label; }
        /**
         * (fix1208) Where its code's read-only data starts (the exheader's, mhxn config/versions.json's segments): a
         * translation or a code mod never moves it, another edition of the game does (Dump.editionProblem).
         */
        long roAddress() {
            switch (key) {
                case "xx_jpn_v140": case "xx_jpn_v140_es": return 0x00BF3000L;
                case "xx_jpn_v100": return 0x00BE6000L;
                case "gen_usa_v100": return 0x00C1F000L;
                default: return 0;
            }
        }
    }

    static final Version XX14 = new Version("xx_jpn_v140", XX, "1.4", true, 4224,
            "d446b72cfb2cc5aca945f82df06cbc146b1e7de7", "94819d0901a37d072825abd6128f29fc07088197",
            "251399daef52a2a23bf77375a94ac4e6746bacb9b6d67e1b0654c82f57964f93");
    /** XX 1.4 with the community's Spanish patch: the same update id and title version as the English one, its own code. */
    static final Version XX14ES = new Version("xx_jpn_v140_es", XX, "1.4 (español)", true, 4224,
            "d446b72cfb2cc5aca945f82df06cbc146b1e7de7", "52d0abb147be4ec4661a429a27d7bc2302aee7b9",
            "6d940c423d30877ce974ab3cc4c7f97310c7f0090bd3e864cde0af47cc4c7eb2");
    static final Version XX10 = new Version("xx_jpn_v100", XX, "1.0", false, 0,
            "316dd8a7f47d243c03aa8d423afaa78e9a56a9fe", "a88fbb044f78fcd3f9e274a7c2be57fca8f16d45", null);
    static final Version GEN10 = new Version("gen_usa_v100", GEN, "1.0", false, 0,
            "e5f3bbf74711600ad6eaa1807a3919f4163294b1", "df25a41fe0d61c4cb4666285b25f0a2529fde3f8", null);
    static final Version[] VERSIONS = {XX14, XX14ES, XX10, GEN10};
    /** The prepared game folder's version (Dump.prepare writes it as version.txt beside exheader.bin). */
    static final String VERSION_FILE = "version.txt";

    static Version byKey(String key) {
        for (Version v : VERSIONS) if (v.key.equals(key)) return v;
        return null;
    }

    static Version byCode(String sha1) {
        for (Version v : VERSIONS) if (v.codeSha1.equals(sha1)) return v;
        return null;
    }

    /** The update version whose stored .code this is (its ExeFS header's SHA-256), else null. */
    static Version byStoredCode(String sha256) {
        for (Version v : VERSIONS) if (v.update && sha256 != null && sha256.equals(v.storedCodeSha256)) return v;
        return null;
    }

    /**
     * Which version a folder's files run, by their program ids (0 when missing): Generations runs as 1.0 (an update of it
     * is left out), XX as 1.4 with its update beside it and as 1.0 without. Null when the game is none of these.
     * `xxUpdate`: which XX 1.4 the update is (Dump.updateVersion: the English patch's or the Spanish one's, which share
     * the update's id), null when not looked at: then the English one's.
     */
    static Version versionOf(long gameId, long updateId, Version xxUpdate) {
        Profile p = (gameId >>> 32) == 0x00040000L ? byUnique(gameId) : null;
        if (p == GEN) return GEN10;
        if (p != XX) return null;
        boolean hasUpdate = (updateId >>> 32) == 0x0004000EL && (updateId & 0xFFFFFFFFL) == (gameId & 0xFFFFFFFFL);
        if (!hasUpdate) return XX10;
        return xxUpdate != null && xxUpdate.update && xxUpdate.game == XX ? xxUpdate : XX14;
    }

    static Version versionOf(long gameId, long updateId) {
        return versionOf(gameId, updateId, null);
    }

    /** The prepared game folder's version (files/game: version.txt, else its exheader and source.txt); null when none. */
    static Version prepared(File gameDir) {
        try {
            String key = new String(java.nio.file.Files.readAllBytes(new File(gameDir, VERSION_FILE).toPath()),
                    java.nio.charset.StandardCharsets.UTF_8).trim();
            Version v = byKey(key);
            if (v != null) return v;
        } catch (IOException ignored) {
        }
        Profile p = programOf(new File(gameDir, "exheader.bin"));
        if (p == GEN) return GEN10;
        if (p != XX) return null;
        try {
            String source = new String(java.nio.file.Files.readAllBytes(new File(gameDir, "source.txt").toPath()),
                    java.nio.charset.StandardCharsets.UTF_8);
            return source.contains("update=") ? XX14 : XX10;
        } catch (IOException e) {
            return XX10;
        }
    }

    static Profile current = XX;
    static String TITLE = XX.title, NAME = XX.name, SHORT = XX.shortName, TITLE_LOW = XX.titleLow, EXT_ID = XX.extId;
    /** The save's files in extdata/<EXT_ID>/user. */
    static final String[] SAVE_FILES = {"system", "system_backup"};
    static int SYSTEM_SIZE = XX.systemSize;

    /** The game a save's system file is of, by its size (each game's is always the same), or null. */
    static Profile bySystemSize(long size) {
        for (Profile p : ALL) if (p.systemSize == size) return p;
        return null;
    }

    /**
     * The hunters in a system file: its bytes 4 to 6 are the three slots' "in use" flags (0 or 1; the slots' offsets follow
     * at 0x10, the same in both games: 0 before a hunter is made, 1 after, in the runner's saves). 0 when they say
     * anything else or the file can't be read: the count is then left out.
     */
    static int hunters(File system) {
        byte[] h = new byte[8];
        try (FileInputStream in = new FileInputStream(system)) {
            int n = 0;
            for (int k; n < h.length && (k = in.read(h, n, h.length - n)) > 0; ) n += k;
            if (n < h.length) return 0;
        } catch (IOException e) {
            return 0;
        }
        int hunters = 0;
        for (int i = 4; i < 7; i++) {
            if (h[i] == 1) hunters++;
            else if (h[i] != 0) return 0;
        }
        return hunters;
    }

    static void use(Profile p) {
        current = p;
        TITLE = p.title; NAME = p.name; SHORT = p.shortName; TITLE_LOW = p.titleLow; EXT_ID = p.extId;
        SYSTEM_SIZE = p.systemSize;
    }

    static Profile byUnique(long programId) {
        long unique = programId & 0xFFFFFFFFL;
        for (Profile p : ALL) if (Long.parseLong(p.title.substring(8), 16) == unique) return p;
        return null;
    }

    /** The game folder's game (files/game/exheader.bin's program id), else XX. */
    static void select(Context c) {
        Profile p = programOf(new File(c.getFilesDir(), "game/exheader.bin"));
        use(p != null ? p : XX);
    }

    /** An exheader.bin's game (its program id at 0x200), or null. */
    static Profile programOf(File exheader) {
        try (FileInputStream in = new FileInputStream(exheader)) {
            byte[] e = new byte[0x208];
            int n = 0;
            for (int k; n < e.length && (k = in.read(e, n, e.length - n)) > 0; ) n += k;
            if (n == e.length) {
                long id = 0;
                for (int i = 7; i >= 0; i--) id = (id << 8) | (e[0x200 + i] & 0xff);
                return byUnique(id);
            }
        } catch (IOException ignored) {
        }
        return null;
    }

    /** A backup tool's folder name for it (Checkpoint "0x01971 ..."), lower case. */
    static boolean backupFolder(String lower) {
        return backupFolder(current, lower);
    }

    static boolean backupFolder(Profile p, String lower) {
        String hex = "0x0" + p.titleLow.substring(2, 6);
        return lower.startsWith(hex) || lower.contains(p.name.toLowerCase(java.util.Locale.ROOT));
    }

    /**
     * The game a folder's name says (lower case): its extra data's id (00001971, 00001870), a backup tool's folder for it
     * (Checkpoint "0x01971 ...", JKSM's by the game's name) or its title; null when it says none.
     */
    static Profile named(String lower) {
        for (Profile p : ALL)
            if (lower.equals(p.extId.toLowerCase(java.util.Locale.ROOT)) || lower.equals(p.titleLow) || backupFolder(p, lower)) return p;
        return null;
    }

    static boolean ours(long programId) {
        return byUnique(programId) != null;
    }
}
