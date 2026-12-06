package com.mh4u.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;

/**
 * The player's dump, read in place: a decrypted .3ds/.cci (NCSD), .cxi (NCCH) or .cia. The same rules as the
 * runtime's dump_source.cpp (mh4n native/src/services/fs), which serves the RomFS straight from these files: here
 * the small files the loader reads are written (exheader.bin, the decompressed code.bin, icon.bin) with source.txt.
 * Errors are messages a player can act on, in Spanish or English.
 */
final class Dump {
    // The games this app runs (mhxn config/versions.json): Monster Hunter XX (Japan) as 1.0 or with its 1.4 update, and
    // Monster Hunter Generations (USA) as 1.0. Nothing else is taken: no other region, no update of Generations.
    static final long XX_JPN = 0x0004000000197100L, XX_UPDATE = 0x0004000E00197100L, GEN_USA = 0x0004000000187000L;

    static final class Ncch {
        long base, programId, exefsOffset, exefsSize, romfsOffset, romfsSize, ciaTitleId;
        int exheaderSize, ciaVersion;
        boolean noCrypto, cia;
    }

    static final class Problem extends Exception {
        Problem(String m) { super(m); }
    }

    private final boolean es;

    Dump(boolean es) { this.es = es; }

    private String t(String spanish, String english) { return es ? spanish : english; }

    private static long le32(byte[] b, int o) {
        return (b[o] & 0xFFL) | (b[o + 1] & 0xFFL) << 8 | (b[o + 2] & 0xFFL) << 16 | (b[o + 3] & 0xFFL) << 24;
    }
    private static long le64(byte[] b, int o) { return le32(b, o) | le32(b, o + 4) << 32; }
    private static long be32(byte[] b, int o) {
        return (b[o] & 0xFFL) << 24 | (b[o + 1] & 0xFFL) << 16 | (b[o + 2] & 0xFFL) << 8 | (b[o + 3] & 0xFFL);
    }
    private static int be16(byte[] b, int o) { return (b[o] & 0xFF) << 8 | (b[o + 1] & 0xFF); }
    private static long be64(byte[] b, int o) { return be32(b, o) << 32 | be32(b, o + 4); }
    private static long align(long x, long a) { return (x + a - 1) / a * a; }
    private static boolean magic(byte[] b, int o, String m) {
        for (int i = 0; i < 4; i++) if (b[o + i] != m.charAt(i)) return false;
        return true;
    }

    private byte[] read(RandomAccessFile f, long at, int size) throws Problem {
        try {
            if (at < 0 || at + size > f.length()) throw new Problem(t("El archivo termina antes de tiempo (¿una copia cortada?).",
                                                                      "The file ends too early (a copy cut short?)."));
            byte[] b = new byte[size];
            f.seek(at);
            f.readFully(b);
            return b;
        } catch (IOException e) {
            throw new Problem(t("No se pudo leer el archivo.", "The file could not be read."));
        }
    }

    private Ncch ncchAt(RandomAccessFile f, long base) throws Problem {
        byte[] h = read(f, base, 0x200);
        if (!magic(h, 0x100, "NCCH")) throw new Problem(t("No es un archivo de juego.", "This is not a game file."));
        Ncch n = new Ncch();
        n.base = base;
        n.programId = le64(h, 0x118);
        n.exheaderSize = (int) le32(h, 0x180);
        long unit = 0x200L << (h[0x188 + 6] & 0xFF);
        n.exefsOffset = le32(h, 0x1A0) * unit;
        n.exefsSize = le32(h, 0x1A4) * unit;
        n.romfsOffset = le32(h, 0x1B0) * unit;
        n.romfsSize = le32(h, 0x1B4) * unit;
        n.noCrypto = (h[0x188 + 7] & 0x04) != 0;
        return n;
    }

    /** The game's NCCH: an NCSD's partition 0, a CIA's content 0, or an NCCH at 0. */
    Ncch find(RandomAccessFile f) throws Problem {
        byte[] head = read(f, 0, 0x200);
        if (magic(head, 0x100, "NCSD")) {
            if (le32(head, 0x124) == 0) throw new Problem(t("La partición del juego está vacía.", "The game's partition is empty."));
            return ncchAt(f, le32(head, 0x120) * 0x200L);
        }
        if (magic(head, 0x100, "NCCH")) return ncchAt(f, 0);
        if (le32(head, 0) == 0x2020) {
            long certOff = align(le32(head, 0), 64), tikOff = align(certOff + le32(head, 8), 64);
            long tmdOff = align(tikOff + le32(head, 12), 64);
            int tmdSize = (int) le32(head, 16);
            long contentOff = align(tmdOff + tmdSize, 64);
            byte[] tmd = read(f, tmdOff, tmdSize);
            int sig = (int) be32(tmd, 0), sigLen;
            switch (sig) {
                case 0x10000: case 0x10003: sigLen = 0x200 + 0x3C; break;
                case 0x10001: case 0x10004: sigLen = 0x100 + 0x3C; break;
                case 0x10002: case 0x10005: sigLen = 0x3C + 0x40; break;
                default: throw new Problem(t("Este .cia no es uno que la app conozca.", "This .cia is not one the app knows."));
            }
            int th = 4 + sigLen, chunks = th + 0xC4 + 0x24 * 64;
            long titleId = be64(tmd, th + 0x4C);
            int version = be16(tmd, th + 0x9C), count = be16(tmd, th + 0x9E);
            long pos = contentOff;
            for (int i = 0; i < count && chunks + i * 0x30 + 0x10 <= tmd.length; i++) {
                int c = chunks + i * 0x30;
                int index = be16(tmd, c + 4), type = be16(tmd, c + 6);
                long size = be64(tmd, c + 8);
                if (index == 0) {
                    if ((type & 1) != 0)
                        throw new Problem(t("El .cia está cifrado: tiene que ser una copia descifrada, la tuya.",
                                            "The .cia is encrypted: it has to be a decrypted copy of your own."));
                    Ncch n = ncchAt(f, pos);
                    n.cia = true;
                    n.ciaTitleId = titleId;
                    n.ciaVersion = version;
                    return n;
                }
                pos += size;
            }
            throw new Problem(t("El .cia no tiene contenido del juego.", "The .cia has no game content."));
        }
        throw new Problem(t("No es un archivo de juego (.3ds, .cci, .cxi o .cia).", "This is not a game file (.3ds, .cci, .cxi or .cia)."));
    }

    byte[] exefsFile(RandomAccessFile f, Ncch n, String name) throws Problem {
        if (n.exefsSize < 0x200) throw new Problem(t("El juego no tiene ExeFS.", "The game has no ExeFS."));
        byte[] h = read(f, n.base + n.exefsOffset, 0x200);
        for (int i = 0; i < 10; i++) {
            int o = i * 16;
            int len = 0;
            while (len < 8 && h[o + len] != 0) len++;
            String entry = new String(h, o, len, StandardCharsets.US_ASCII);
            long off = le32(h, o + 8), size = le32(h, o + 12);
            if (size != 0 && entry.equals(name)) {
                if (0x200 + off + size > n.exefsSize) throw new Problem(t("El ExeFS está dañado.", "The ExeFS is damaged."));
                return read(f, n.base + n.exefsOffset + 0x200 + off, (int) size);
            }
        }
        return null;
    }

    /** Backward LZ77, as the 3DS compresses its ExeFS .code (tools/blz.py). */
    static byte[] blz(byte[] data) throws IOException {
        int size = data.length;
        if (size < 8) throw new IOException("blz");
        long topBottom = le32(data, size - 8), originalBottom = le32(data, size - 4);
        // (a code stored whole with the exheader's "compressed" bit still on, as XX 1.4's Spanish patch has it: its last
        // words, the footer, are zeros, and the console's loader leaves such a code as it is)
        if (topBottom == 0 && originalBottom == 0) return data;
        int top = (int) (topBottom & 0xFFFFFF), bottom = (int) (topBottom >>> 24);
        if (bottom < 8 || bottom > 11 || top < bottom || top > size) throw new IOException("blz footer");
        int outSize = (int) (size + originalBottom);
        byte[] out = new byte[outSize];
        System.arraycopy(data, 0, out, 0, size);
        int src = size - bottom, dst = outSize, end = size - top;
        while (src > end) {
            int flags = data[--src] & 0xFF;
            for (int i = 0; i < 8; i++) {
                if ((flags & 0x80) == 0) {
                    if (src - end < 1 || dst - end < 1) throw new IOException("blz literal");
                    out[--dst] = data[--src];
                } else {
                    if (src - end < 2) throw new IOException("blz reference");
                    src -= 2;
                    int hi = data[src + 1] & 0xFF, lo = data[src] & 0xFF;
                    int length = (hi >> 4) + 3, disp = (((hi & 0x0F) << 8) | lo) + 3;
                    if (dst - end < length || dst + disp > outSize) throw new IOException("blz reference");
                    for (int k = 0; k < length; k++) {
                        --dst;
                        out[dst] = out[dst + disp];
                    }
                }
                flags = (flags << 1) & 0xFF;
                if (src <= end) break;
            }
        }
        return out;
    }

    /** A file's program id (its game's NCCH), or 0 when it is no 3DS game. */
    long program(File file) {
        try (RandomAccessFile f = new RandomAccessFile(file, "r")) {
            return find(f).programId;
        } catch (Exception ignored) {
        }
        return 0;
    }

    /**
     * The SHA-256 a file's ExeFS header holds for its .code (the code as stored, compressed or not), lower-case hex; ""
     * when there is none. Two small reads: Game.byStoredCode tells XX 1.4's patches apart by it.
     */
    String storedCodeSha256(File file) {
        try (RandomAccessFile f = new RandomAccessFile(file, "r")) {
            Ncch n = find(f);
            if (n.exefsSize < 0x200) return "";
            byte[] h = read(f, n.base + n.exefsOffset, 0x200);
            for (int i = 0; i < 10; i++) {
                int o = i * 16;
                if (h[o] == '.' && h[o + 1] == 'c' && h[o + 2] == 'o' && h[o + 3] == 'd' && h[o + 4] == 'e' && h[o + 5] == 0) {
                    StringBuilder s = new StringBuilder();
                    for (int k = 0; k < 32; k++) s.append(String.format(java.util.Locale.ROOT, "%02x", h[0xC0 + (9 - i) * 0x20 + k] & 0xFF));
                    return s.toString();
                }
            }
        } catch (Exception ignored) {
        }
        return "";
    }

    // (updates whose stored code no version lists, by path: their version from the code itself, worked out once)
    private static final java.util.Map<String, Game.Version> UPDATE_VERSIONS = new java.util.HashMap<>();

    /**
     * Which XX 1.4 an update is: the English patch's or the Spanish one's (Game.XX14, Game.XX14ES), which share the
     * update's id and title version. By its stored code's SHA-256 (storedCodeSha256: instant); an update whose stored
     * code no version lists (the same code stored another way) by its code's SHA-1, decompressed, once per file. XX 1.4
     * (the English patch's, as before there were two) when neither says.
     */
    Game.Version updateVersion(File update) {
        Game.Version v = Game.byStoredCode(storedCodeSha256(update));
        if (v != null) return v;
        String key = update.getAbsolutePath() + "|" + update.length() + "|" + update.lastModified();
        synchronized (UPDATE_VERSIONS) {
            if (UPDATE_VERSIONS.containsKey(key)) return UPDATE_VERSIONS.get(key);
        }
        v = Game.XX14;
        try (RandomAccessFile u = new RandomAccessFile(update, "r")) {
            Ncch patch = find(u);
            byte[] exheader = read(u, patch.base + 0x200, 0x800), code = exefsFile(u, patch, ".code");
            if (code != null) {
                if ((exheader[0x0D] & 1) != 0) code = blz(code);
                Game.Version byCode = Game.byCode(sha1(code));
                if (byCode != null && byCode.update) v = byCode;
            }
        } catch (Exception ignored) {
        }
        synchronized (UPDATE_VERSIONS) {
            UPDATE_VERSIONS.put(key, v);
        }
        return v;
    }

    /** What a file is, for the folder's list: the game (XX JPN, Generations USA), XX's update, or nothing of ours (null). */
    String describe(File file) {
        return kind(program(file));
    }

    static String kind(long id) {
        if (id == XX_JPN || id == GEN_USA) return "game";
        if (id == XX_UPDATE) return "update";
        return null;
    }

    private static String sha1(byte[] b) {
        try {
            byte[] d = java.security.MessageDigest.getInstance("SHA-1").digest(b);
            StringBuilder s = new StringBuilder();
            for (byte x : d) s.append(String.format(java.util.Locale.ROOT, "%02x", x & 0xFF));
            return s.toString();
        } catch (java.security.NoSuchAlgorithmException e) {
            return "";
        }
    }

    /**
     * The version a prepared code is (its SHA-1 against config/versions.json's), else the one its program ids say
     * (Game.versionOf): a code the project doesn't list (another translation of XX 1.4, a changed copy) still runs with
     * that version's library when the player made one; Verify game files tells them. A listed code of the same game and
     * kind as the ids say (XX 1.4's Spanish patch, which has the English one's ids) is that version.
     */
    private static Game.Version identify(byte[] exheader, byte[] code, long gid, long uid) {
        Game.Version byIds = Game.versionOf(gid, uid), byCode = Game.byCode(sha1(code));
        if (byCode != null && byCode == byIds) return byCode;
        if (byCode != null && byIds != null && byCode.game == byIds.game && byCode.update == byIds.update) return byCode;
        android.util.Log.w("MH3U", "game folder: code sha1 " + sha1(code) + ", exheader sci sha1 "
                + sha1(java.util.Arrays.copyOf(exheader, 0x40)) + ": no version listed for it, taken as "
                + (byIds != null ? byIds.key : "none"));
        return byIds;
    }

    /** The version the prepared folder runs (Game.prepared reads it): its key, beside info.txt. */
    private static void writeVersion(File folder, Game.Version v) throws IOException {
        if (v != null) write(new File(folder, Game.VERSION_FILE), (v.key + "\n").getBytes(StandardCharsets.UTF_8));
        else new File(folder, Game.VERSION_FILE).delete();
    }

    /** The game's name for a "not this game" message: both games' names. */
    private static String games() { return Game.XX.name + " / " + Game.GEN.name; }

    /**
     * The game folder from a game without an update (XX 1.0, Generations 1.0): the base game's exheader, code and icon,
     * and its RomFS read in place (source.txt).
     */
    Game.Version prepareBase(File base, File folder) throws Problem {
        try (RandomAccessFile g = new RandomAccessFile(base, "r")) {
            Ncch game = find(g);
            if (!game.noCrypto)
                throw new Problem(t("El juego está cifrado: tiene que ser una copia descifrada, la tuya.",
                                    "The game is encrypted: it has to be a decrypted copy of your own."));
            long gid = game.programId;
            if (!"game".equals(kind(gid)))
                throw new Problem(t("El juego no es " + games() + " (XX de Japón o Generations de América).",
                                    "The game is not " + games() + " (XX from Japan or Generations from the USA)."));
            if (game.exheaderSize == 0) throw new Problem(t("El juego no tiene exheader.", "The game has no exheader."));
            byte[] exheader = read(g, game.base + 0x200, 0x800);
            byte[] code = exefsFile(g, game, ".code");
            if (code == null) throw new Problem(t("El juego no tiene código.", "The game has no code."));
            if ((exheader[0x0D] & 1) != 0) {
                try {
                    code = blz(code);
                } catch (IOException e) {
                    throw new Problem(t("El código del juego está dañado.", "The game's code is damaged."));
                }
            }
            byte[] icon = exefsFile(g, game, "icon");
            folder.mkdirs();
            write(new File(folder, "exheader.bin"), exheader);
            write(new File(folder, "code.bin"), code);
            if (icon != null) write(new File(folder, "icon.bin"), icon);
            else new File(folder, "icon.bin").delete();
            new File(folder, "romfs.bin").delete();
            new File(folder, "update_romfs.bin").delete();
            write(new File(folder, "source.txt"), ("base=" + base.getAbsolutePath() + "\n").getBytes(StandardCharsets.UTF_8));
            Game.Version v = identify(exheader, code, gid, 0);
            write(new File(folder, "info.txt"), String.format("base game     : program %016X\ninput base  : %s, %d bytes\nversion     : %s\n",
                    gid, base.getAbsolutePath(), base.length(), v != null ? v.key : "?").getBytes(StandardCharsets.UTF_8));
            writeVersion(folder, v);
            return v;
        } catch (IOException e) {
            throw new Problem(t("No se pudieron leer los archivos del juego: ", "The game's files could not be read: ") + e.getMessage());
        }
    }

    /**
     * Writes the game folder from the game and, for XX 1.4, its update (null: the game alone, XX 1.0 or Generations);
     * a Problem says what to fix. The version it runs, as Game.Version (also in the folder's version.txt).
     */
    Game.Version prepare(File base, File update, File folder) throws Problem {
        if (update == null) return prepareBase(base, folder);
        try (RandomAccessFile g = new RandomAccessFile(base, "r"); RandomAccessFile u = new RandomAccessFile(update, "r")) {
            Ncch game = find(g), patch = find(u);
            if (!game.noCrypto || !patch.noCrypto)
                throw new Problem(t("El juego o su actualización están cifrados: tienen que ser copias descifradas, las tuyas.",
                                    "The game or its update is encrypted: they have to be decrypted copies of your own."));
            long gid = game.programId, uid = patch.programId;
            if (gid != XX_JPN)
                throw new Problem(gid == GEN_USA
                        ? t("Generations corre sin actualización (1.0): saca la actualización de la carpeta.",
                            "Generations runs without an update (1.0): take the update out of the folder.")
                        : t("El juego no es " + Game.XX.name + " (de Japón).", "The game is not " + Game.XX.name + " (from Japan)."));
            if (uid != XX_UPDATE)
                throw new Problem(t("El segundo archivo no es la actualización de " + Game.XX.name + ": tiene que ser el .cia de la 1.4.",
                                    "The second file is not " + Game.XX.name + "'s update: it has to be the 1.4 update's .cia."));
            if (patch.cia && patch.ciaVersion != Game.XX14.titleVersion)
                throw new Problem(t("La actualización no es la 1.4 (su versión es " + patch.ciaVersion + ", la 1.4 es la " + Game.XX14.titleVersion
                                    + "). El juego corre con la 1.4 o sin actualización (1.0): usa la 1.4 o sácala de la carpeta.",
                                    "The update is not 1.4 (its version is " + patch.ciaVersion + ", 1.4's is " + Game.XX14.titleVersion
                                    + "). The game runs with 1.4 or with no update (1.0): use 1.4 or take it out of the folder."));
            if (patch.exheaderSize == 0) throw new Problem(t("La actualización no tiene exheader.", "The update has no exheader."));
            byte[] exheader = read(u, patch.base + 0x200, 0x800);
            byte[] code = exefsFile(u, patch, ".code");
            if (code == null) throw new Problem(t("La actualización no tiene código.", "The update has no code."));
            if ((exheader[0x0D] & 1) != 0) {
                try {
                    code = blz(code);
                } catch (IOException e) {
                    throw new Problem(t("El código de la actualización está dañado.", "The update's code is damaged."));
                }
            }
            byte[] icon = exefsFile(u, patch, "icon");
            folder.mkdirs();
            write(new File(folder, "exheader.bin"), exheader);
            write(new File(folder, "code.bin"), code);
            if (icon != null) write(new File(folder, "icon.bin"), icon);
            else new File(folder, "icon.bin").delete();
            new File(folder, "romfs.bin").delete();
            new File(folder, "update_romfs.bin").delete();
            write(new File(folder, "source.txt"),
                  ("base=" + base.getAbsolutePath() + "\nupdate=" + update.getAbsolutePath() + "\n").getBytes(StandardCharsets.UTF_8));
            Game.Version v = identify(exheader, code, gid, uid);
            write(new File(folder, "info.txt"), String.format("base game     : program %016X\nupdate        : title %016X, version %d\n"
                    + "input base  : %s, %d bytes\ninput update: %s, %d bytes\nversion     : %s\n", gid, uid, patch.ciaVersion,
                    base.getAbsolutePath(), base.length(), update.getAbsolutePath(), update.length(),
                    v != null ? v.key : "?").getBytes(StandardCharsets.UTF_8));
            writeVersion(folder, v);
            return v;
        } catch (IOException e) {
            throw new Problem(t("No se pudieron leer los archivos del juego: ", "The game's files could not be read: ") + e.getMessage());
        }
    }

    /** A whole file under the name at every moment: the new one renamed over the old (deleted first only if that fails). */
    private static void write(File to, byte[] bytes) throws IOException {
        File tmp = new File(to.getParentFile(), to.getName() + ".tmp");
        try (FileOutputStream out = new FileOutputStream(tmp)) {
            out.write(bytes);
            out.getFD().sync();
        }
        if (tmp.length() != bytes.length) {
            tmp.delete();
            throw new IOException(to.getName() + ": short write");
        }
        if (tmp.renameTo(to)) return;
        if (!(to.delete() && tmp.renameTo(to))) {
            tmp.delete();
            throw new IOException(to.getName());
        }
    }
}
